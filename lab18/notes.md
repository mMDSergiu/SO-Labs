# Lab 18: Build a User-Level Thread Switch

Sergiu Cătănoi, FAF-242

## Purpose of the work

To build a tiny thread library entirely in user space, in xv6: create threads, each with its own stack, and switch between them by saving and restoring registers, exactly like the kernel's `swtch`, but in my own code and with no kernel changes.

## Before you start

I worked in `~/xv6-riscv` (the tree from Labs 10 and 13, it builds and boots). The changes are committed in the xv6 tree and are in `uthread.patch`; the two new files `uthread.c` and `uthread_switch.S` are also in this folder.

## Part 1. The switch

### 1.1 user/uthread.c

I filled the three TODO places of the skeleton:

- `struct context`: the 14 callee-saved registers ra, sp, s0..s11, each `uint64` (in this order, so that ra is at offset 0, sp at 8, s0 at 16, ..., s11 at 104, the same offsets used in the assembly);
- `thread_create`: `ra` = the thread function and `sp` = the top of the thread's own stack (stacks grow down);
- `thread_schedule`: mark the next thread RUNNING, remember the old one, make the next one current and call `thread_switch(&old->ctx, &next_thread->ctx)`.

thread_b and thread_c are copies of thread_a (b waits for a and c to start, c waits for a and b).

```
#include "kernel/types.h"
#include "user/user.h"

/* Possible states of a thread: */
#define FREE        0x0
#define RUNNING     0x1
#define RUNNABLE    0x2

#define STACK_SIZE  8192
#define MAX_THREAD  4

/* the registers a thread must keep across a switch (callee-saved) */
struct context {
  uint64 ra;
  uint64 sp;
  uint64 s0;
  uint64 s1;
  uint64 s2;
  uint64 s3;
  uint64 s4;
  uint64 s5;
  uint64 s6;
  uint64 s7;
  uint64 s8;
  uint64 s9;
  uint64 s10;
  uint64 s11;
};

struct thread {
  struct context ctx;                                      /* saved registers */
  char       stack[STACK_SIZE] __attribute__((aligned(16))); /* the thread's own stack */
  int        state;                                        /* FREE, RUNNING, RUNNABLE */
};
struct thread all_thread[MAX_THREAD];
struct thread *current_thread;
extern void thread_switch(struct context *old, struct context *new);

void
thread_init(void)
{
  /* main() is thread 0: it will run first */
  current_thread = &all_thread[0];
  current_thread->state = RUNNING;
}

void
thread_schedule(void)
{
  struct thread *t, *next_thread;

  /* find another runnable thread, round robin */
  next_thread = 0;
  t = current_thread + 1;
  for(int i = 0; i < MAX_THREAD; i++){
    if(t >= all_thread + MAX_THREAD)
      t = all_thread;
    if(t->state == RUNNABLE) {
      next_thread = t;
      break;
    }
    t = t + 1;
  }

  if (next_thread == 0) {
    printf("thread_schedule: no runnable threads\n");
    exit(-1);
  }

  if (current_thread != next_thread) {         /* switch threads? */
    next_thread->state = RUNNING;
    struct thread *old = current_thread;
    current_thread = next_thread;
    thread_switch(&old->ctx, &next_thread->ctx);
  }
}

void
thread_create(void (*func)())
{
  struct thread *t;

  for (t = all_thread; t < all_thread + MAX_THREAD; t++) {
    if (t->state == FREE) break;
  }
  t->state = RUNNABLE;
  t->ctx.ra = (uint64)func;                    /* the first switch "returns" into func */
  t->ctx.sp = (uint64)(t->stack + STACK_SIZE); /* stacks grow down: start at the top */
}

void
thread_yield(void)
{
  current_thread->state = RUNNABLE;
  thread_schedule();
}

volatile int a_started, b_started, c_started;
volatile int a_n, b_n, c_n;

void
thread_a(void)
{
  int i;
  printf("thread_a started\n");
  a_started = 1;
  while(b_started == 0 || c_started == 0)
    thread_yield();

  for (i = 0; i < 100; i++) {
    printf("thread_a %d\n", i);
    a_n += 1;
    thread_yield();
  }
  printf("thread_a: exit after %d\n", a_n);

  current_thread->state = FREE;
  thread_schedule();
}

/* thread_b and thread_c: the same as thread_a with a -> b (resp. c),
   b waits for a and c to start, c waits for a and b (see uthread.c) */

int
main(int argc, char *argv[])
{
  a_started = b_started = c_started = 0;
  a_n = b_n = c_n = 0;
  thread_init();
  thread_create(thread_a);
  thread_create(thread_b);
  thread_create(thread_c);
  current_thread->state = FREE;   /* main is done: only a, b, c remain */
  thread_schedule();
  exit(0);
}
```

### 1.2 user/uthread_switch.S

```
	.text

	/*
	 * void thread_switch(struct context *old, struct context *new);
	 * Save the callee-saved registers of the current thread in *old (a0),
	 * load the ones of the next thread from *new (a1), then ret:
	 * ret jumps to the ra just loaded, so we continue in the other thread.
	 * Same shape as swtch in kernel/swtch.S.
	 */

	.globl thread_switch
thread_switch:
	sd ra, 0(a0)
	sd sp, 8(a0)
	sd s0, 16(a0)
	sd s1, 24(a0)
	sd s2, 32(a0)
	sd s3, 40(a0)
	sd s4, 48(a0)
	sd s5, 56(a0)
	sd s6, 64(a0)
	sd s7, 72(a0)
	sd s8, 80(a0)
	sd s9, 88(a0)
	sd s10, 96(a0)
	sd s11, 104(a0)

	ld ra, 0(a1)
	ld sp, 8(a1)
	ld s0, 16(a1)
	ld s1, 24(a1)
	ld s2, 32(a1)
	ld s3, 40(a1)
	ld s4, 48(a1)
	ld s5, 56(a1)
	ld s6, 64(a1)
	ld s7, 72(a1)
	ld s8, 80(a1)
	ld s9, 88(a1)
	ld s10, 96(a1)
	ld s11, 104(a1)

	ret	/* return to ra */
```

### 1.3 Makefile

`$U/_uthread\` in UPROGS and, at the end of the file, a rule that links the C file together with the assembly file:

```
$U/_uthread: $U/uthread.o $U/uthread_switch.o $(ULIB) $U/user.ld
	$(LD) $(LDFLAGS) -T $U/user.ld -o $U/_uthread $U/uthread.o $U/uthread_switch.o $(ULIB)
	$(OBJDUMP) -S $U/_uthread > $U/uthread.asm
```

It builds with no warnings (xv6 compiles user programs with `-Wall -Werror`).

## Part 2. Run it

*Figure 2.1 – uthread: the three threads start and take turns*

*Figure 2.2 – The end: each thread counted to 99 and exits*

The output is exactly the one on the sheet: a, b and c start, then c, a, b take turns from 0 to 99 (300 lines), each prints `exit after 100`, and when no thread is left the scheduler prints `thread_schedule: no runnable threads` and exits.

### Observe

**What exactly does thread_switch save and load? Why is ra the register that makes execution continue in the other thread?**

It saves the 14 callee-saved registers of the current thread — ra (return address), sp (stack pointer) and s0..s11 — into the old thread's `struct context` (pointer in a0), and loads the same 14 registers of the next thread from its context (pointer in a1). Only these are needed: thread_switch is called like a normal function, so the caller already assumes that the temporary registers (t0–t6, a0–a7) are destroyed, while ra, sp and s0–s11 must look unchanged when the call "returns". The program counter itself is never saved: `ret` simply jumps to the address in ra. After the loads, ra is the next thread's ra — the place right after the thread_switch call where that thread stopped last time (or, for a new thread, the start of its function, set in thread_create) — and sp is its own stack, so `ret` continues the other thread instead of returning to the caller.

## Conclusions

A thread is just a stack and a set of saved registers. Switching threads is a function call that saves ra, sp and s0–s11 of one thread and loads those of another, then returns — into the other thread, because ra and sp now belong to it. A new thread is created by preparing a context whose ra is the thread function and whose sp is the top of its own stack. All of this runs in user space, with no help from the kernel, which is the same idea the xv6 kernel uses in swtch to switch between processes; the difference is that these threads switch only when they call thread_yield (cooperative), never on a timer.
