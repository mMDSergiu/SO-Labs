# Lab 9: Watching System Calls with strace

Sergiu Cătănoi, FAF-242

## Purpose of the work

To watch the door between a program and the kernel. With `strace` I looked at the system calls of a real command (`ls -l`), wrote a small program that uses `open`, `write`, `read` and `close` directly and saw them in the strace output, and counted the calls of `cat` with `strace -c`.

## Before you start

strace was already installed in my VM (Ubuntu 26.04). I worked in a new folder:

```
mkdir -p ~/os-lab9 && cd ~/os-lab9
```

## Part 1. See the calls of a real command

```
strace -f -e trace=openat,read,write,close ls -l
```

*Figure 1.1 – The end of the strace output of ls -l*

First come many `openat`/`read`/`close` calls: the loader opens the libraries, ls opens the directory and the time-zone files. At the very end there is one `write(1, "total 24\n-rw-r--r-- ...", 188)` that prints the whole listing at once.

To count roughly how many calls one `ls -l` makes, I counted the lines (strace writes to stderr, the listing went to /dev/null) and also ran `strace -c`:

*Figure 1.2 – Counting the calls of ls -l*

87 lines, one of them is `+++ exited with 0 +++`, so about **86 calls of these four kinds**, and **268 system calls in total** (all kinds) for a single `ls -l`.

### Observe

**Which system call does ls use to print to the screen? To which descriptor does it write?**

`write`, on descriptor **1** (standard output): `write(1, "total 24\n...", 188) = 188`. ls collects the whole listing in a buffer and prints it with one write.

## Part 2. A program that calls the kernel directly

```
/* syscalls.c - open, write, read and close, using only system calls.
 * Build: gcc -Wall -Wextra -o syscalls syscalls.c
 * Run:   ./syscalls
 * See the calls: strace ./syscalls
 */
#include <fcntl.h>   /* open */
#include <unistd.h>  /* write, read, close */
#include <string.h>  /* strlen */
#include <stdio.h>   /* printf */

int main(void) {
    const char *msg = "hello, kernel\n";

    /* open() is a system call: ask the kernel for a file, get back a descriptor */
    int fd = open("note.txt", O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (fd < 0) { perror("open"); return 1; }
    printf("open returned descriptor %d\n", fd);

    /* write() is a system call: hand the bytes to the kernel */
    ssize_t n = write(fd, msg, strlen(msg));
    printf("write sent %zd bytes\n", n);
    close(fd);

    /* read it back, through the kernel again */
    fd = open("note.txt", O_RDONLY);
    char buf[64];
    n = read(fd, buf, sizeof(buf) - 1);
    buf[n] = '\0';
    printf("read got %zd bytes: %s", n, buf);
    close(fd);
    return 0;
}
```

```
gcc -Wall -Wextra -o syscalls syscalls.c
./syscalls
```

*Figure 2.1 – syscalls compiles with no warnings and prints the expected output*

```
strace -e trace=openat,write,read,close ./syscalls
```

*Figure 2.2 – The calls of syscalls.c seen by strace*

After the setup lines of the loader (ld.so.cache, libc.so.6) my own calls appear exactly as in the C code: `openat(AT_FDCWD, "note.txt", O_WRONLY|O_CREAT|O_TRUNC, 0644) = 3`, `write(3, "hello, kernel\n", 14) = 14`, `close(3)`, `openat(... O_RDONLY) = 3`, `read(3, "hello, kernel\n", 63) = 14`, `close(3)`. My `open()` became `openat()` (glibc implements open with openat). Between them there are also `write(1, ...)` calls: those are my printf lines, which in the end are also write system calls on descriptor 1.

### Observe

**The descriptor returned by the first openat is 3, not 0, 1 or 2. Why are those three already taken?**

Every process starts with three open descriptors that it inherits from the shell: 0 = standard input, 1 = standard output, 2 = standard error (all three point to the terminal). The kernel always gives the lowest free number, and 0, 1, 2 are in use, so the first file I open gets 3. After `close(3)` the number is free again, so the second open also returns 3.

## Part 3. Count one kind of call

```
strace -c cat syscalls.c > /dev/null
```

*Figure 3.1 – The summary table of strace -c for cat*

The table says **14 read calls** (135 system calls in total). On Ubuntu 26.04 `cat` is the new Rust version (uutils, `/usr/lib/cargo/bin/coreutils/cat`), and when I looked closer these 14 reads are the loader and libraries; the file itself is moved with `splice` (the kernel copies it from the file to the output without passing through the program). To see the classic behaviour I also traced GNU cat, which is still installed as `gnucat`:

*Figure 3.2 – How the file itself is read: splice in the new cat, read in GNU cat*

Both do the same thing: one call that returns the 1042 bytes of the file, then one more call that returns **0**, which means end of file. With a bigger file (`/usr/share/dict/words`, about 985 KB) GNU cat needs 6 reads: one for the libc header, four with 262144-byte chunks and the last one that returns 0.

### Observe

**From the summary, how many read calls did cat make? Explain in one sentence why reading a file needs more than one read.**

14 read calls in the summary (for this small file only one of them, plus the final 0, really concern the file; the rest are the loader). Reading a file needs more than one read because one read returns at most the size of the buffer, and the program only learns that the file has ended when read returns 0, so even a file that fits in the buffer costs at least two calls.

## Conclusions

strace shows that everything a program does with files and the screen goes through a handful of system calls: openat gives a descriptor, read and write move bytes, close frees the descriptor. My syscalls.c and the big commands use exactly the same calls; printf is also just a write on descriptor 1. New descriptors start at 3 because 0, 1 and 2 are already open, and a read loop ends only when read returns 0. Even `ls -l` needs about 270 system calls, most of them to start the program and load libraries.
