# Lab 10: Add Your Own System Call: trace

Sergiu Cătănoi, FAF-242

## Purpose of the work

To change the xv6 kernel for the first time: add a new system call, `trace(mask)`, that makes a process (and its children) print every system call whose bit is set in the mask, with its return value. This is what strace did for me on Linux in Lab 9, built by hand, following the number 23 from the user program down to the kernel function.

## Before you start

I used my `~/xv6-riscv` tree from the previous labs (it boots with `make CPUS=1 qemu`). In this tree number 22 is already `sync` and the kernel print function is `printk`, so trace gets number **23** and prints with printk. All changes are committed in the xv6 tree and are also in `trace.patch` in this folder (apply it with `git apply trace.patch` in `~/xv6-riscv`).

## Part 1. The number and the user side

Five small edits:

```
kernel/syscall.h:   #define SYS_trace  23
user/user.h:        int trace(int);
user/usys.pl:       entry("trace");
Makefile (UPROGS):  	$U/_trace\
user/trace.c:       the new program (below)
```

`usys.pl` generates `user/usys.S`, where `trace` becomes the stub `li a7, SYS_trace; ecall; ret`.

```
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  if (argc < 3) {
    fprintf(2, "usage: trace mask command [args...]\n");
    exit(1);
  }
  if (trace(atoi(argv[1])) < 0) {
    fprintf(2, "trace: failed\n");
    exit(1);
  }
  exec(argv[2], argv + 2);
  fprintf(2, "trace: exec %s failed\n", argv[2]);
  exit(1);
}
```

trace sets the mask on itself and then becomes the command with exec; the mask stays, because exec keeps the same process.

### Check 1

*Figure 1.1 – Check 1: the kernel receives call 23 but does not know it yet*

`3 trace: unknown sys call 23` — the program ran `ecall` with a7 = 23 and the kernel got it. Since there is no handler yet, the call returns -1 and trace prints `trace: failed`.

## Part 2. The kernel side

```
kernel/proc.h      in struct proc, after name:   int trace_mask;
kernel/sysproc.c   the handler sys_trace (below)
kernel/syscall.c   extern uint64 sys_trace(void);  and  [SYS_trace] = sys_trace,
kernel/syscall.c   the table syscallnames[] above syscall() and the print after the call
kernel/proc.c      in kfork():  np->trace_mask = p->trace_mask;
```

```
uint64
sys_trace(void)
{
  int mask;
  argint(0, &mask);
  myproc()->trace_mask = mask;
  return 0;
}
```

```
// names of the system calls, for trace
static char *syscallnames[] = {
  [SYS_fork] "fork",   [SYS_exit] "exit",     [SYS_wait] "wait",
  [SYS_pipe] "pipe",   [SYS_read] "read",     [SYS_kill] "kill",
  [SYS_exec] "exec",   [SYS_fstat] "fstat",   [SYS_chdir] "chdir",
  [SYS_dup] "dup",     [SYS_getpid] "getpid", [SYS_sbrk] "sbrk",
  [SYS_pause] "pause", [SYS_uptime] "uptime", [SYS_open] "open",
  [SYS_write] "write", [SYS_mknod] "mknod",   [SYS_unlink] "unlink",
  [SYS_link] "link",   [SYS_mkdir] "mkdir",   [SYS_close] "close",
  [SYS_sync] "sync",   [SYS_trace] "trace",
};
...
    p->trapframe->a0 = syscalls[num]();
    if ((p->trace_mask >> num) & 1)
      printk("%d: syscall %s -> %ld\n",
             p->pid, syscallnames[num], p->trapframe->a0);
```

The print is placed after the call, so the return value is already in a0. In this tree fork is called `kfork()` in `kernel/proc.c`; the line that copies the mask goes right after `safestrcpy(np->name, ...)`.

### Check 2

*Figure 2.1 – Check 2: trace 32 grep hello README*

Exactly the numbers from the sheet: 1023 + 965 + 453 = 2441 bytes (the size of README) read in three pieces, then 0 for the end of the file.

## Part 3. Play with the mask

The mask is read in binary: bit N on = print call number N (32 = 2^5, and 5 is SYS_read).

*Figure 3.1 – All the calls (2147483647) and the start of forkforkfork with mask 2*

*Figure 3.2 – The end of forkforkfork: the process table is full, fork returns -1*

*Figure 3.3 – Only write (65536), and the mask for open + close*

### Observe

**1. In trace 32 grep hello README why do you see only read, and not open or close?**

Because the mask is 32 = 2^5, only bit 5 is on, and 5 is SYS_read. The kernel prints a call only if `(trace_mask >> num) & 1` is 1; for open (15) and close (21) that bit is 0, so they run but are not printed.

**2. In forkforkfork, three different pids print lines. Which line of code from Part 2 makes that possible?**

`np->trace_mask = p->trace_mask;` in `kfork()` (kernel/proc.c). Every child copies the mask of its parent, so the children and grandchildren created by the test also have bit 1 (fork) on and print their own fork calls with their own pid.

**3. In trace 65536 echo hi the trace line is printed between "hi" and the new line. Why?**

Mask 65536 = 2^16 traces only write (16). echo calls write once per word and once for the newline: `write(1, "hi", 2)` and then `write(1, "\n", 1)`. The kernel prints the trace line after each call returns, so the order on the console is: `hi`, then `3: syscall write -> 2`, then the newline from the second write, then `3: syscall write -> 1`. That is why the first trace line is glued to "hi".

**4. Which mask traces both open (15) and close (21), and nothing else?**

2^15 + 2^21 = 32768 + 2097152 = **2129920**. I checked it: `trace 2129920 grep hello README` prints only `syscall open -> 3` and `syscall close -> 0` (Figure 3.3).

## Conclusions

A system call in xv6 is just a number: the user stub puts it in a7 and runs ecall, and the kernel uses it as an index in the `syscalls[]` table. Adding trace needed the number, the user declaration and stub, the handler that reads its argument with argint and stores the mask in struct proc, and two lines in syscall() that print after the call. Copying the mask in fork makes the tracing follow the children, and exec keeps it because the process stays the same. The mask is a set of bits, one per system call number.
