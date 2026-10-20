# Lab 8: The Same Calls, Inside Your Own OS

Sergiu Cătănoi, FAF-242

## Purpose of the work

To run inside xv6 the same fork + exec + wait program as in Lab 7 and see that the system calls are the same on the small OS I build, and then to make two processes talk to each other through two pipes (pingpong). As an optional task, a chain of processes connected by pipes prints the prime numbers.

## Before you start

I used my `~/xv6-riscv` tree and added three lines to UPROGS: `$U/_run\`, `$U/_pingpong\` and `$U/_primes\` (each starts with a TAB and nothing follows the backslash).

*Figure 0.1 – The UPROGS list with the new programs*

## Part 1. run, inside xv6

```
#include "kernel/types.h"
#include "user/user.h"

// the three steps of the shell, inside xv6:  echo hello from the child
int
main(int argc, char *argv[])
{
  printf("parent: my pid is %d\n", getpid());

  int pid = fork();                     // step 1: copy myself
  if(pid < 0){
    printf("fork failed\n");
    exit(1);
  }

  if(pid == 0){                         // only the child runs this
    printf("child: my pid is %d\n", getpid());
    char *args[] = { "echo", "hello", "from", "the", "child", 0 };
    exec("echo", args);                 // step 2: become echo
    printf("exec failed\n");            // runs only if exec failed
    exit(1);
  }

  int status;
  wait(&status);                        // step 3: wait for the child
  printf("parent: child %d ended with status %d\n", pid, status);
  exit(0);
}
```

*Figure 1.1 – user/run.c*

```
make qemu
$ run
```

*Figure 1.2 – run in xv6: the child becomes echo*

Then I changed the child to run ls (`char *args[] = { "ls", 0 };` and `exec("ls", args);`). The child printed the whole directory listing (the first lines scrolled off the screen) and the parent again reported status 0:

*Figure 1.3 – The child changed to exec ls*

*Figure 1.4 – run with ls in the child (end of the output)*

Finally I exec'd a program that does not exist, `exec("nosuchprog", args);`:

*Figure 1.5 – The child changed to exec nosuchprog*

*Figure 1.6 – exec failed, status 1*

After the experiments I restored the echo version, which is the one I submit.

*Figure 1.7 – The exit lines in the xv6 run.c and in the Linux run.c from Lab 7*

### Observe

**1. Write the three calls that run.c uses in xv6 and the three calls run.c used on Linux in Lab 7. What is the same?**

xv6: `fork()`, `exec("echo", args)`, `wait(&status)`. Linux: `fork()`, `execlp("ls", "ls", "-l", NULL)`, `waitpid(pid, &status, 0)`. The idea and the order are the same: fork returns 0 in the child and the child's PID in the parent, exec replaces the program of the child and returns only on error, and the parent waits for the child and gets its exit status. The differences are only in the library: execlp takes the arguments as a list and searches PATH, xv6 exec takes an argv array and the exact path; waitpid waits for a specific child, xv6 wait for any child.

**2. Who prints "hello from the child": the code of run, or echo?**

echo. The child of run printed `child: my pid is 4` and then called exec; from that moment the process with PID 4 runs the code of `/echo`, which prints its arguments `hello from the child`. There is no printf with this text in run.c.

**3. Why is the status 1 here and 127 on Linux?**

The status is simply the number the child passes to `exit` after the failed exec. In the xv6 run.c the line after exec is `exit(1);`, in the Linux run.c it was `exit(127);`. The kernel only transports the value to the parent's wait. (On Linux the parent also needs `WEXITSTATUS` to extract it from the status word; xv6's wait stores the exit value directly.)

## Part 2. pingpong

I completed the four TODO lines with `read(fd, &b, 1)` and `write(fd, &b, 1)`. The child reads one byte from p2c, prints "received ping" and writes the byte back into c2p; the parent writes a byte into p2c, reads it back from c2p, prints "received pong" and waits for the child. I also check the result of read, so that a broken pipe gives an error message instead of a wrong "received" line.

```
#include "kernel/types.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  int p2c[2], c2p[2];     // parent-to-child, child-to-parent
  char b;

  pipe(p2c);
  pipe(c2p);

  if(fork() == 0){
    close(p2c[1]); close(c2p[0]);       // the ends the child does not use
    if(read(p2c[0], &b, 1) != 1){       // read 1 byte from p2c[0] into b
      fprintf(2, "child: read failed\n");
      exit(1);
    }
    printf("%d: received ping\n", getpid());
    write(c2p[1], &b, 1);               // write the byte b into c2p[1]
    exit(0);
  }

  close(p2c[0]); close(c2p[1]);         // the ends the parent does not use
  b = 'x';
  write(p2c[1], &b, 1);                 // write 1 byte into p2c[1]
  if(read(c2p[0], &b, 1) != 1){         // read 1 byte from c2p[0] into b
    fprintf(2, "parent: read failed\n");
    exit(1);
  }
  printf("%d: received pong\n", getpid());
  wait(0);
  exit(0);
}
```

*Figure 2.1 – user/pingpong.c*

```
$ pingpong
4: received ping
3: received pong
```

*Figure 2.2 – pingpong in xv6, run three times*

Every time, "ping" comes first and it comes from the child (the bigger PID), then "pong" from the parent.

### Observe

**1. Why do you need TWO pipes, and not one for both directions?**

A pipe is one-way: bytes written into the write end come out of the read end, and the kernel does not remember who wrote them. With a single pipe, the parent, after writing the ping, would call read on the same pipe and could read back its own byte before the child takes it, and the child would wait forever. With two pipes each direction has its own channel: p2c only parent → child, c2p only child → parent.

**2. Nothing in your code says "wait until the child has replied". Which call makes the parent wait?**

`read(c2p[0], &b, 1)` in the parent. read on an empty pipe blocks (the kernel puts the process to sleep) until some data arrives or all the write ends are closed. So the parent sleeps until the child has written the byte back, and "received pong" can only be printed after "received ping". (The child's read on p2c blocks in the same way until the parent writes.)

## Optional: primes

`primes.c` builds the pipeline sieve: the first process writes 2..35 into a pipe; each stage reads its first number p, which is a prime, prints `prime p`, creates a pipe and a child for the next stage and forwards only the numbers that p does not divide. Each process closes all the pipe ends it does not use (otherwise the next stage never sees end-of-file and xv6 runs out of descriptors) and waits for its child, so the main program ends only after the whole chain has finished.

```
#include "kernel/types.h"
#include "user/user.h"

// One stage of the sieve: the first number read from left is a prime;
// pass on only the numbers it does not divide, to a new child stage.
void
stage(int left) __attribute__((noreturn));

void
stage(int left)
{
  int p, n;

  if(read(left, &p, sizeof(p)) != sizeof(p)){   // nothing left: end of the chain
    close(left);
    exit(0);
  }
  printf("prime %d\n", p);

  int right[2];
  pipe(right);
  if(fork() == 0){
    close(right[1]);
    close(left);
    stage(right[0]);
  }
  close(right[0]);
  while(read(left, &n, sizeof(n)) == sizeof(n))
    if(n % p != 0)
      write(right[1], &n, sizeof(n));
  close(left);
  close(right[1]);                    // lets the next stage see end of file
  wait(0);
  exit(0);
}

int
main(int argc, char *argv[])
{
  int p[2];

  pipe(p);
  if(fork() == 0){
    close(p[1]);
    stage(p[0]);
  }
  close(p[0]);
  for(int i = 2; i <= 35; i++)
    write(p[1], &i, sizeof(i));
  close(p[1]);
  wait(0);
  exit(0);
}
```

*Figure 3.1 – primes in xv6*

It prints the 11 primes from 2 to 31.

## Conclusions

The same three steps — fork, exec, wait — create and run a program on Linux and on xv6; the kernel I compiled myself offers the same model with fewer conveniences (no PATH search, no execlp, wait for any child). The exit status is just the number the child gives to exit. With pipes, two processes can communicate, and synchronisation comes for free from the blocking read: the parent cannot print "pong" before the child has answered. Using one pipe per direction and closing every unused end are the two rules that make pingpong and the primes chain work.
