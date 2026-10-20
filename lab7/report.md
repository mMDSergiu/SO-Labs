# Lab 7: Three Small Programs: Processes, Redirection, a Pipe

Sergiu Cătănoi, FAF-242

## Purpose of the work

To answer by experiment the three questions of the lecture: how a process is born (fork + exec + wait), where printf writes (file descriptors and redirection), and how `ls | wc -l` works (pipe + dup). I compiled and ran three short C programs on Linux, changed one line at a time and watched what happened.

## Before you start

```
mkdir -p ~/os-lab7 && cd ~/os-lab7
gcc --version | head -1
```

*Figure 0.1 – gcc version and the source files*

## Part 1. fork + exec + wait

`run.c` does what the shell does for `ls -l`: fork copies the process, the child becomes ls with execlp, and the parent waits for it with waitpid:

```
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

/* the three steps of the shell for the command:   ls -l   */
int main(void)
{
    printf("parent: my PID is %d\n", getpid());
    fflush(stdout);

    pid_t pid = fork();                          /* step 1: copy myself */
    if (pid < 0) { perror("fork"); return 1; }

    if (pid == 0) {                              /* only the child runs this */
        printf("child:  my PID is %d, my parent is %d\n", getpid(), getppid());
        fflush(stdout);
        execlp("ls", "ls", "-l", (char *)NULL);  /* step 2: become ls */
        perror("exec");                          /* runs only if exec failed */
        exit(127);
    }

    int status;
    waitpid(pid, &status, 0);                    /* step 3: wait for the child */
    printf("parent: child %d ended with status %d\n", pid, WEXITSTATUS(status));
    return 0;
}
```

*Figure 1.1 – run.c*

```
gcc -Wall -Wextra -o run run.c && ./run
```

*Figure 1.2 – run with ls -l in the child*

Then I replaced the execlp line with `execlp("date", "date", (char *)NULL);`:

*Figure 1.3 – The child becomes date*

And then with `execlp("nosuchprog", "nosuchprog", (char *)NULL);`:

*Figure 1.4 – exec of a program that does not exist*

### Observe

**1. The line perror("exec") is in the child, right after execlp. Why is it printed only with nosuchprog?**

A successful exec never returns: the kernel replaces the whole program of the child process (code, data, stack) with ls or date, so the lines after execlp do not exist any more in that process. exec returns only when it fails; with nosuchprog it returned -1 with errno ENOENT, so the child continued to `perror` (`exec: No such file or directory`) and `exit(127)`.

**2. Which number does the child print as "my parent", and whose PID is it?**

The child printed `my parent is 37034`, which is exactly the PID that the parent printed in its first line (`parent: my PID is 37034`): `getppid()` in the child returns the PID of the process that called fork, the `./run` process. Its own PID was the next one, 37035.

**3. What status does the parent see with ls, and what status with nosuchprog?**

With ls (and date) the parent prints `ended with status 0`, the exit code of ls. With nosuchprog it prints `status 127`, the value of our own `exit(127)` after the failed exec (the same 127 that bash uses for "command not found"). `WEXITSTATUS` extracts that number from the status filled in by waitpid.

## Part 2. A zombie, on purpose

`zombie.c` is the original run.c (with ls) plus one line, `sleep(20);`, just before waitpid:

```
gcc -Wall -Wextra -o zombie zombie.c
./zombie > /dev/null &
sleep 2; ps -o pid,ppid,stat,cmd
```

*Figure 2.1 – The child ls is a zombie while the parent sleeps*

After 20 seconds I ran `ps -o pid,ppid,stat,cmd` again:

*Figure 2.2 – After the parent's waitpid the zombie is gone*

### Observe

**1. Which letter does ls have in the STAT column, and what does it mean?**

`Z`, and the command is shown as `[ls] <defunct>`. Z means zombie: ls has already finished, its memory is freed, but its entry in the process table (PID and exit status) is kept until the parent collects the status with wait. The parent `./zombie` has `S` (sleeping in `sleep(20)`).

**2. After 20 seconds, is the [ls] <defunct> line still there? Which line of zombie.c made it disappear?**

No, it is gone (and `./zombie` itself has finished: bash printed `Done`). The line `waitpid(pid, &status, 0);` removed it: waitpid reads the child's exit status, and only then the kernel deletes the child's entry from the process table (the child is "reaped").

## Part 3. Redirection: ls -l > out.txt

```
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>

/* does the same as the shell command:   ls -l > out.txt   */
int main(void)
{
    pid_t pid = fork();
    if (pid == 0) {
        close(1);                                /* descriptor 1 is now free */
        int fd = open("out.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) { perror("open"); exit(1); }
        fprintf(stderr, "open gave descriptor %d\n", fd);
        execlp("ls", "ls", "-l", (char *)NULL);  /* ls writes to 1, as always */
        perror("exec");
        exit(127);
    }
    waitpid(pid, NULL, 0);
    printf("done: the listing is in out.txt\n");
    return 0;
}
```

```
gcc -Wall -Wextra -o redirect redirect.c && ./redirect
head -3 out.txt
```

*Figure 3.1 – redirect.c output and the first lines of out.txt*

### Observe

**1. Which number did open give, and why exactly that one?**

`open gave descriptor 1`. open always returns the **smallest free** descriptor number. 0 (stdin) and 2 (stderr) were still open, and 1 had just been closed, so 1 was the smallest free one.

**2. ls was not changed at all. Why does its listing not appear on the screen?**

ls simply writes to descriptor 1, as always; it does not know where 1 goes. exec keeps the open descriptors, and in this child descriptor 1 is now the file out.txt, so the listing went into the file. That is all the shell does for `>`. (out.txt itself appears in the listing with size 0, because ls listed it while its own output was being written into it.)

**3. To redirect the errors instead (like 2> err.txt), which descriptor would you close before open?**

Descriptor 2: `close(2)` and then `open("err.txt", ...)` returns 2, so everything ls writes to stderr goes to err.txt (then the `fprintf(stderr, ...)` line of the program would also go into the file).

## Part 4. A pipe: ls /etc | wc -l

```
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

/* does the same as the shell command:   ls /etc | wc -l   */
int main(void)
{
    int p[2];
    if (pipe(p) < 0) { perror("pipe"); return 1; }

    if (fork() == 0) {                           /* ls: its 1 becomes p[1] */
        close(1);
        dup(p[1]);                               /* smallest free number: 1 */
        close(p[0]);
        close(p[1]);
        execlp("ls", "ls", "/etc", (char *)NULL);
        perror("exec ls");
        exit(127);
    }

    if (fork() == 0) {                           /* wc: its 0 becomes p[0] */
        close(0);
        dup(p[0]);                               /* smallest free number: 0 */
        close(p[0]);
        close(p[1]);
        execlp("wc", "wc", "-l", (char *)NULL);
        perror("exec wc");
        exit(127);
    }

    close(p[0]);                                 /* the parent uses neither end */
    close(p[1]);
    wait(NULL);
    wait(NULL);
    return 0;
}
```

```
gcc -Wall -Wextra -o pipeline pipeline.c && ./pipeline
ls /etc | wc -l
```

*Figure 4.1 – pipeline and the real shell give the same number*

Then I commented out the parent's `close(p[1]);` (saved as pipeline_broken.c). The program did not end and I had to stop it with Ctrl-C:

*Figure 4.2 – With the write end still open in the parent, the program hangs*

To see which process was stuck, I started the broken version in the background and looked at ps:

*Figure 4.3 – Only wc is still alive, waiting*

### Observe

**1. Did ./pipeline and ls /etc | wc -l give the same number?**

Yes, both printed 236.

**2. After the change, which of the two children never ends, ls or wc?**

wc. ps shows `./pipeline_broken` (S) and `wc -l` (S); ls is not there any more, it wrote its output and exited (and was reaped by the first `wait`). The parent is stuck in the second `wait` for wc.

**3. Why, in one sentence: what is wc waiting for?**

wc keeps reading until end-of-file, and a pipe gives end-of-file only when **every** write end is closed; the parent still holds `p[1]` open (and never writes to it), so wc waits forever.

## Optional: three stages

`pipeline3.c` does `ls /usr/bin | grep x | wc -l` with two pipes and three children. Each child dups the ends it needs and then closes all four pipe ends, and so does the parent (otherwise grep or wc would wait forever, as in Part 4).

```
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

/* does the same as the shell command:   ls /usr/bin | grep x | wc -l   */

static void close_all(int a[2], int b[2])
{
    close(a[0]); close(a[1]);
    close(b[0]); close(b[1]);
}

int main(void)
{
    int p1[2], p2[2];                            /* ls -> grep, grep -> wc */
    if (pipe(p1) < 0 || pipe(p2) < 0) { perror("pipe"); return 1; }

    if (fork() == 0) {                           /* ls: its 1 becomes p1[1] */
        close(1);
        dup(p1[1]);
        close_all(p1, p2);
        execlp("ls", "ls", "/usr/bin", (char *)NULL);
        perror("exec ls");
        exit(127);
    }

    if (fork() == 0) {                           /* grep: 0 from p1, 1 into p2 */
        close(0);
        dup(p1[0]);
        close(1);
        dup(p2[1]);
        close_all(p1, p2);
        execlp("grep", "grep", "x", (char *)NULL);
        perror("exec grep");
        exit(127);
    }

    if (fork() == 0) {                           /* wc: its 0 becomes p2[0] */
        close(0);
        dup(p2[0]);
        close_all(p1, p2);
        execlp("wc", "wc", "-l", (char *)NULL);
        perror("exec wc");
        exit(127);
    }

    close_all(p1, p2);                           /* the parent uses no end */
    wait(NULL);
    wait(NULL);
    wait(NULL);
    return 0;
}
```

*Figure 5.1 – pipeline3 and the shell give the same number*

Both print 250.

## Conclusions

The shell builds every command from a few system calls. `fork` copies the process, `exec` replaces the program in the copy and returns only on error, and `wait`/`waitpid` collects the exit status; a child that is not waited for stays a zombie (Z). File descriptors are inherited across exec and open/dup take the smallest free number, so redirection is just "close 1, then open", and a pipe is "close 1, dup the write end" in one child and "close 0, dup the read end" in the other. The broken pipeline showed why every unused pipe end must be closed: a reader gets end-of-file only when all the writers are closed.
