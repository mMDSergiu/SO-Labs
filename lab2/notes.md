# Lab 2: Meet the OS You Will Build

Sergiu Cătănoi, FAF-242

## Purpose of the work

To build the xv6 teaching operating system from source, boot it in the QEMU emulator, use it as a small Unix, read part of its source code (the user programs and the kernel side of the system calls), and write and run my first program inside it: `sleep`.

## Before you start

The VM did not have the tools yet, so I installed the toolchain listed in the lab (git, build-essential, gdb-multiarch, gcc-riscv64-linux-gnu, binutils-riscv64-linux-gnu) and QEMU for RISC-V (`qemu-system-riscv`, version 10.2.1), then cloned xv6:

```
sudo apt update && sudo apt install -y git build-essential gdb-multiarch qemu-system-riscv \
    gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu
git clone https://github.com/mit-pdos/xv6-riscv ~/xv6-riscv
cd ~/xv6-riscv
ls
```

*Figure 1.1 – The xv6 source tree*

## Part 1. Build it and boot it

```
make qemu
```

`make` compiles every kernel file with the RISC-V cross-compiler (`riscv64-linux-gnu-gcc`), links the kernel, compiles the user programs, and then `mkfs` packs them into a disk image `fs.img`. After that QEMU starts the emulated RISC-V machine with the kernel and the disk.

*Figure 1.2 – End of the build and the xv6 boot messages*

The kernel printed `xv6 kernel is booting`, the other two harts (CPU cores) started, `init` started the shell and I got the `$` prompt. To leave QEMU I used Ctrl-A, then X.

## Part 2. Use xv6 as the Unix it is

```
$ ls
$ cat README
$ echo hello xv6
$ ls | grep c
$ wc README
```

*Figure 2.1 – ls in xv6: name, type, inode number and size*

*Figure 2.2 – cat README in xv6*

*Figure 2.3 – echo, a pipe into grep, and wc in xv6*

### Observe

**(1) List three programs xv6 ships with.**

`ls`, `cat`, `echo`, `grep`, `wc`, `mkdir`, `rm`, `ln`, `kill`, `sh` (the shell itself) and the test programs `usertests` and `forktest`. They are all files in the root directory of the xv6 disk.

**(2) You just used a pipe ( | ) inside xv6. Which two OS features must exist for a pipe to work?**

First, **processes**: the shell must be able to create two processes (`fork`) and load a program into each one (`exec`), so that `ls` and `grep` run at the same time. Second, **inter-process communication**: the kernel must provide a pipe (`pipe` system call), a buffer with a write end and a read end, and file descriptors (`dup`, `close`) so that the output of `ls` becomes the input of `grep`.

**(3) In one sentence: how does the xv6 shell compare to the Linux shell from Lab 1?**

It looks the same and supports the basics (running programs, `|`, `<`, `>`, `;`, `&`), but it is much smaller: no history, no Tab completion, no variables, no wildcards and no colours.

## Part 3. Read the source

```
sed -n "1,40p" user/ls.c
sed -n "1,30p" user/cat.c
cat user/user.h
grep -n "sys_read\|sys_write" kernel/sysfile.c | head
```

*Figure 3.1 – The beginning of user/ls.c*

*Figure 3.2 – The beginning of user/cat.c*

*Figure 3.3 – user/user.h: the system calls available to programs*

*Figure 3.4 – sys_read and sys_write in kernel/sysfile.c*

### Observe

**(1) Which system calls does user/cat.c use, and what does each one ask the kernel to do?**

`open(path, O_RDONLY)` asks the kernel to open a file and return a file descriptor; `read(fd, buf, n)` asks it to copy up to n bytes from the file into the buffer; `write(1, buf, n)` asks it to copy n bytes to file descriptor 1 (the console); `close(fd)` releases the descriptor; `exit(status)` ends the process. `fprintf(2, ...)` is a library function, but it also ends with `write` on descriptor 2.

**(2) In which kernel file, and on which line, is sys_read implemented?**

In `kernel/sysfile.c`, line 69 (`sys_read(void)`, with the return type `uint64` on line 68). It reads the arguments with `argaddr` and `argint`, finds the open file with `argfd`, and calls `fileread`. `sys_write` is right after it, on line 83.

**(3) In one sentence: what is the difference between the code in kernel/ and the code in user/?**

The code in `kernel/` is the operating system itself and runs in the privileged (supervisor) mode with access to all the hardware, while the code in `user/` is ordinary programs that run in user mode and can only get something done by asking the kernel through system calls.

## Part 4. Write your first xv6 program

I created `user/sleep.c` exactly as given in the lab and added `$U/_sleep\` to UPROGS in the Makefile (with a TAB at the beginning and the backslash at the end):

*Figure 4.1 – The first version of user/sleep.c and the new UPROGS line*

The build failed:

*Figure 4.2 – Build error: implicit declaration of function 'sleep'*

The compiler did not know a function called `sleep`. Because xv6 is built with `-Werror`, the warning became an error. I looked in `user/user.h` and found that the system call is now called `pause`: the xv6 authors renamed `sleep()` to `pause()` in August 2025, and the tree I cloned is newer than that.

*Figure 4.3 – user/user.h declares pause, not sleep*

So I changed the call to `pause(atoi(argv[1]))`. The final program:

```
#include "kernel/types.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  if(argc != 2){
    fprintf(2, "usage: sleep <ticks>\n");
    exit(1);
  }
  pause(atoi(argv[1]));   // was sleep() before Aug 2025
  exit(0);
}
```

The program checks that it got exactly one argument (otherwise it prints the usage message on file descriptor 2 and exits with status 1), converts the argument to a number with `atoi`, and calls the system call, which suspends the process for that many clock ticks (one tick is about 0.1 s in xv6).

*Figure 4.4 – Successful build with user/_sleep and the boot*

```
$ sleep 10
$ sleep
usage: sleep <ticks>
```

*Figure 4.5 – sleep running in xv6, with and without an argument*

`sleep 10` paused for about one second and then returned to the prompt, `sleep` without an argument printed the usage message, and `ls sleep` shows the new program on the xv6 disk (inode 23).

## Conclusions

I built a whole operating system from source in less than a minute and booted it on an emulated RISC-V machine. Using xv6 showed that a working Unix needs surprisingly little: processes, files and pipes. Reading `cat.c` and `sysfile.c` showed both sides of a system call: the user program calls `read()`, and the kernel function `sys_read` does the real work. Writing `sleep` also taught me something practical: the lab text used `sleep()`, but the current xv6 renamed the call to `pause()`, and the build error plus `user/user.h` were enough to find and fix the problem.
