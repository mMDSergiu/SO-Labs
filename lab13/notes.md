# Lab 13: Semaphores in Your Own Kernel

Sergiu Cătănoi, FAF-242

## Purpose of the work

In Labs 11 and 12 I used semaphores from the C library; here I built them inside the xv6 kernel as three new system calls: `sem_init(id, value)`, `sem_down(id)` and `sem_up(id)` (numbers 24, 25, 26). A semaphore is only a number, a spinlock that protects it, and the kernel's sleep and wakeup: a process that waits really sleeps and uses no CPU.

## Before you start

I used my `~/xv6-riscv` tree with trace from Lab 10 (so 23 is trace and the new calls are 24, 25, 26). The changes of this lab are committed in the xv6 tree and are in `semaphores.patch` (it applies on top of Lab 10's `trace.patch`). The new files `sem.c`, `semtest.c` and `mix.c` are also in this folder.

## Part 1. The numbers and the user side

```
kernel/syscall.h:   #define SYS_sem_init 24
                    #define SYS_sem_down 25
                    #define SYS_sem_up   26
user/user.h:        int sem_init(int, int);   // id, start value
                    int sem_down(int);        // take one, or sleep
                    int sem_up(int);          // give one back
user/usys.pl:       entry("sem_init");  entry("sem_down");  entry("sem_up");
Makefile (UPROGS):  	$U/_semtest\
                    	$U/_mix\
```

The test program, user/semtest.c:

```
// semtest.c: two tests for the kernel semaphores (Lab 13).
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  // Test 1: order. Semaphore 0 starts at 0, so the child must wait.
  sem_init(0, 0);
  if (fork() == 0) {
    sem_down(0);
    printf("child: I ran after the parent\n");
    exit(0);
  }
  pause(10);
  printf("parent: done, I let the child go\n");
  sem_up(0);
  wait(0);

  // Test 2: ping-pong. Semaphore 1 = ping's turn, semaphore 2 = pong's turn.
  sem_init(1, 1);
  sem_init(2, 0);
  if (fork() == 0) {
    for (int i = 1; i <= 3; i++) {
      sem_down(2);
      printf("   pong %d\n", i);
      sem_up(1);
    }
    exit(0);
  }
  for (int i = 1; i <= 3; i++) {
    sem_down(1);
    printf("ping %d\n", i);
    sem_up(2);
  }
  wait(0);
  printf("semtest: OK\n");
  exit(0);
}
```

and user/mix.c (used in Part 3):

```
// mix.c: two processes print five lines each, one letter per write().
//   mix        no lock: the letters of the two processes can mix
//   mix lock   semaphore 3 used as a lock: every line stays whole
#include "kernel/types.h"
#include "user/user.h"

void
lines(char *s, int uselock)
{
  for (int k = 0; k < 5; k++) {
    if (uselock)
      sem_down(3);
    for (char *p = s; *p; p++)
      write(1, p, 1);
    if (uselock)
      sem_up(3);
  }
}

int
main(int argc, char *argv[])
{
  int uselock = (argc > 1);
  sem_init(3, 1);
  if (fork() == 0) {
    lines("bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n", uselock);
    exit(0);
  }
  lines("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\n", uselock);
  wait(0);
  exit(0);
}
```

### Check 1

*Figure 1.1 – Check 1: unknown sys call 24 and 25, and the child runs BEFORE the parent*

The kernel receives 24, 25 and 26 but has no handlers, so every call fails and nothing waits: the child prints first, and ping/pong are mixed with error lines. The final `semtest: OK` only means the program reached its end.

## Part 2. The kernel side

kernel/sem.c (a new file):

```
// sem.c: counting semaphores inside the xv6 kernel (Lab 13).
// A small table of NSEM semaphores, shared by every process.
// Each one is a number plus a spinlock that protects the number.

#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "spinlock.h"
#include "proc.h"

#define NSEM 8

struct sem {
  struct spinlock lock;   // a zeroed spinlock is a free spinlock
  int value;              // how many may still pass
};

static struct sem sems[NSEM];

// sem_init(id, value): give semaphore id its start value.
uint64
sys_sem_init(void)
{
  int id, value;
  argint(0, &id);
  argint(1, &value);
  if (id < 0 || id >= NSEM || value < 0)
    return -1;
  acquire(&sems[id].lock);
  sems[id].value = value;
  release(&sems[id].lock);
  return 0;
}

// sem_down(id): take one unit; if there is none, sleep until there is.
uint64
sys_sem_down(void)
{
  int id;
  argint(0, &id);
  if (id < 0 || id >= NSEM)
    return -1;
  struct sem *s = &sems[id];

  acquire(&s->lock);
  while (s->value == 0) {
    sleep_prepare(s);         // I will sleep on the address of s
    release(&s->lock);        // never sleep holding a spinlock
    sleep();                  // returns at once if sem_up came in between
    acquire(&s->lock);
    if (killed(myproc())) {   // kill must still work on a waiting process
      release(&s->lock);
      return -1;
    }
  }
  s->value--;
  release(&s->lock);
  return 0;
}

// sem_up(id): give one unit back and wake whoever sleeps on s.
uint64
sys_sem_up(void)
{
  int id;
  argint(0, &id);
  if (id < 0 || id >= NSEM)
    return -1;
  struct sem *s = &sems[id];

  acquire(&s->lock);
  s->value++;
  wakeup(s);
  release(&s->lock);
  return 0;
}
```

Then `$K/sem.o \` in OBJS of the Makefile, and in kernel/syscall.c the three `extern uint64 sys_sem_...(void);` lines and the three table entries `[SYS_sem_init] = sys_sem_init,` etc. Because I have trace from Lab 10, I also added the three names to `syscallnames[]`, otherwise trace would read past the end of that table for numbers 24–26.

### Check 2

*Figure 2.1 – Check 2: semtest*

The parent waits 10 ticks before it lets the child go, and still the child prints second: it was asleep in sem_down. Ping and pong alternate strictly, three times each, then `semtest: OK`.

## Part 3. A semaphore as a lock: mix

My VM has 2 CPUs and in my tree xv6 boots reliably with `make CPUS=1 qemu` (with 3 it hangs), so for this part I booted it with `make CPUS=2 qemu`: then the two processes of mix really run at the same time. (With one CPU the letters did not mix in my runs, because one line of 31 writes fits easily in one time slice.)

*Figure 3.1 – mix without the lock, two runs: the letters are mixed*

*Figure 3.2 – mix lock: every line stays whole*

With the lock the two processes can still take turns line by line (here 3 lines of A, 5 of b, then 2 of A), but no line is ever cut: every line is 30 equal letters.

### Observe

**1. Without the lock, why do the letters mix? (How many system calls does one line cost?)**

One line costs 31 system calls: one `write(1, p, 1)` per character (30 letters + the newline). Between any two of these writes the other process, running on the other CPU, can do its own writes to the same console, so the characters of the two lines interleave. Nothing makes the 31 writes of one line a single unit.

**2. With the lock every line is whole. Which two lines of mix.c make one line a critical section?**

`sem_down(3);` before the `for` loop that writes the characters and `sem_up(3);` after it (semaphore 3 starts at 1, so it is a lock). Only one process at a time can be between them, so a whole line is written before the other process may start its line.

**3. In sem_down the test is "while (s->value == 0)", not "if". Why can a process wake up and still find 0?**

`wakeup(s)` wakes all the processes sleeping on s, but sem_up added only 1. The first one to get the spinlock takes the unit (value back to 0); the others wake up too and must find 0 and go back to sleep. Also a process that was not sleeping at all can call sem_down and take the unit between the wakeup and the moment the sleeper gets the lock. With `if`, these processes would decrement 0 to -1 and pass without permission.

**4. sem_down calls release(&s->lock) BEFORE sleep(). What would go wrong if it slept holding the spinlock?**

The only way to wake it is sem_up, and sem_up must first `acquire(&s->lock)`. If the sleeper kept the spinlock, sem_up would spin forever waiting for it while the sleeper waits for sem_up: a deadlock (and the CPU spinning in acquire has interrupts off, so that CPU is frozen). xv6 does not allow a process to give up the CPU while holding a spinlock at all (sched panics). sleep_prepare before release makes this safe: if sem_up comes between release and sleep, the channel is already cleared and sleep() returns at once, so no wakeup is lost.

## Conclusions

A kernel semaphore is small: an integer, a spinlock that protects it, and the sleep/wakeup mechanism on the address of the semaphore. sem_down sleeps in a `while` loop and never sleeps holding the spinlock; sem_up increments and wakes the sleepers. With these three system calls xv6 processes can force an order (the child waits for the parent), take turns (ping/pong with two semaphores) and protect a critical section (mix lock keeps every line whole), and the waiting processes really sleep instead of spinning.
