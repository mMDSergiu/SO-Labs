# Lab 1: The OS as a Resource Manager

Sergiu Cătănoi, FAF-242

## Purpose of the work

To see the operating system at work as the manager that stands between programs and hardware. On the provided Ubuntu virtual machine I watched the four core jobs of the OS (managing files, processes, memory and devices) directly from the terminal and wrote down what each command shows about them.

## Working environment

All the work was done in a VirtualBox VM (Ubuntu 26.04.1 LTS, kernel 7.0.0-34-generic, 2 vCPUs, about 3.3 GiB of RAM). I created a working folder `~/os-lab1` and checked who I am to the OS, which kernel is running and how long it has been up.

```
mkdir -p ~/os-lab1 && cd ~/os-lab1
whoami
uname -a
uptime
```

*Figure 1.1 – Identity, kernel version and uptime*

`whoami` printed `vboxuser`, `uname -a` showed a 64-bit Linux 7.0 kernel (`x86_64`) and `uptime` showed the machine had been running for 26 minutes with one logged-in user.

## Part 1. Files and directories (file management)

First I navigated the tree: `pwd` showed my working directory, `ls -la /` the root of the whole tree and `ls -la ~` my home directory.

```
pwd
ls -la /
ls -la ~
cd /etc && ls | head
```

*Figure 1.2 – The root of the file tree (ls -la /)*

*Figure 1.3 – My home directory and the first entries of /etc*

Then I created a file, copied it, renamed the copy, listed the directory and removed the copy:

```
cd ~/os-lab1
mkdir demo && cd demo
echo "hello operating systems" > note.txt
cp note.txt copy.txt
mv copy.txt renamed.txt
ls -l
rm renamed.txt
```

*Figure 1.4 – Creating, copying, renaming and removing files*

Finally I looked at permissions and changed them with `chmod`:

```
ls -l note.txt
chmod 600 note.txt
ls -l note.txt
chmod 644 note.txt
```

*Figure 1.5 – Permissions of note.txt before and after chmod 600 / 644*

### Observe

**(1) Who owns the files you just created, and which group?**

They are owned by user `vboxuser` and group `vboxuser` (`ls -l` shows `vboxuser vboxuser`). The OS gives a new file the UID and the primary GID of the process that created it, and `id` confirms that I am uid=1000(vboxuser), gid=1000(vboxuser).

**(2) What do the ten characters at the start of `ls -l` mean for note.txt after chmod 600?**

After `chmod 600` the string is `-rw-------`. The first character `-` is the file type (a regular file; `d` would be a directory, `l` a link). The next nine are three groups of rwx: owner `rw-` (read and write), group `---` (nothing), others `---` (nothing). So only I can read or change the file. 600 is octal: 6 = 4 (r) + 2 (w) for the owner, 0 for group and others.

**(3) Name two directories directly under / and say what they hold.**

`/etc` holds the system-wide configuration files (for example `/etc/passwd`, network and service configuration). `/home` holds the personal directories of the users (here `/home/vboxuser`). Two more interesting ones: `/proc` and `/sys` have size 0 because they are not on disk at all, the kernel generates them in memory.

## Part 2. Processes (process management)

```
ps aux | head
ps aux | wc -l
ps -p 1 -o pid,user,comm,args
top
```

*Figure 2.1 – The first processes and the total number of processes*

*Figure 2.2 – The live view of top*

Then I started a background `sleep`, found it with `jobs` and `ps`, and killed it with its PID:

```
sleep 300 &
jobs
ps -ef | grep sleep
kill 13752
jobs
```

*Figure 2.3 – Starting, finding and stopping a background process*

Finally I looked at the same kind of process through the /proc pseudo-file system:

```
sleep 300 &
PID=$!
ls /proc/$PID/
cat /proc/$PID/status | head -20
kill $PID
```

*Figure 2.4 – The /proc directory and status of a sleeping process*

### Observe

**(1) What is the PID of process number 1, and what is it?**

PID 1 is `systemd` (`/usr/lib/systemd/systemd`), started by the kernel as the very first user-space process. It is the init system: it starts all the other services, and it adopts orphan processes whose parent has died.

**(2) Roughly how many processes were running on your idle VM?**

`ps aux | wc -l` printed 219, which is about 218 processes (one line is the header); `top` reported 217 tasks. Most of them are kernel threads in square brackets such as `[kthreadd]` and `[kworker/...]`, the rest are the desktop, services and my shell.

**(3) From /proc/<pid>/status, what does the "State:" line say for your sleeping process?**

`State: S (sleeping)`. The process is waiting for its timer and is not using the CPU; the scheduler only wakes it up when the 300 seconds are over. `top` showed `R` (running) only for itself.

## Part 3. Memory (memory management)

```
free -h
cat /proc/meminfo | head -6
swapon --show
```

*Figure 3.1 – Total, used and free memory*

```
sleep 300 & PID=$!
grep VmRSS /proc/$PID/status
kill $PID
```

*Figure 3.2 – Resident memory of a sleep process*

### Observe

**(1) How much total RAM does the VM have, and how much is free?**

`free -h` shows 3.3 GiB total (MemTotal 3 461 104 kB), about 414 MiB completely free and 2.1 GiB available. The difference is the 2.0 GiB of buff/cache: Linux uses spare RAM to cache files, and gives it back when a program needs it, so "available" is the useful number, not "free".

**(2) What is swap, and how much is configured?**

Swap is space on the disk where the kernel can move memory pages that are not used often, so that the RAM can be used for something else. On this VM swap is 0B: `swapon --show` prints nothing, so no swap is configured and everything has to fit in RAM.

**(3) How much resident memory (VmRSS) does a bare `sleep` process use, and does that surprise you?**

VmRSS was 7892 kB, almost 8 MB, which surprised me for a program that does nothing. I checked and on Ubuntu 26.04 `/usr/bin/sleep` is a link to the Rust coreutils multi-call binary (one 11 MB program that contains all the coreutils), so a big part of that file is mapped. Also, RSS counts the shared libraries, which are shared with other processes and are not really "owned" by sleep.

## Part 4. Devices and storage (I/O management)

```
df -h
lsblk
du -sh ~/os-lab1
ls -l /dev | head
mount | head -5
findmnt /
```

*Figure 4.1 – Mounted file systems and block devices*

*Figure 4.2 – Size of my folder, device files and mounts*

### Observe

**(1) Which device is your root filesystem "/" mounted on?**

On `/dev/sda2`, the second partition of the virtual disk `sda` (54.6 GB). The file system type is ext4 (`findmnt /` and `mount` both show `/dev/sda2 on / type ext4`). The first partition, `sda1`, is the 1 GB EFI partition mounted at `/boot/efi`.

**(2) Give one entry from /dev and say what real thing it stands for.**

`/dev/sda` is a block device (`b` in `ls -l`, major 8, minor 0) that stands for the whole virtual hard disk. Another one: `/dev/null` is a character device (major 1, minor 3) that throws away everything written to it.

**(3) In one sentence: what does "everything is a file" mean?**

Disks, terminals, the kernel's process information (/proc) and even "nothing" (/dev/null) are all presented as names in the same file tree, so the same calls (open, read, write, close) and the same tools (ls, cat) work on all of them.

## Finished early: system calls of ls

```
strace -c ls
```

*Figure 5.1 – Summary of the system calls made by ls*

`strace -c ls` showed that just listing a small directory took 137 system calls, among them `openat`, `read`, `mmap`, `fstat`, `getdents64` (read the directory entries) and one `write` (to print the result). This shows that every program has to ask the kernel for anything it does with files or memory.

## Conclusions

In this lab I saw the operating system as a resource manager. It manages **files** by turning the disk into a tree with owners and permissions (`ls -l`, `chmod`). It manages **processes** by creating, scheduling and killing them (`ps`, `top`, `kill`, `/proc/<pid>/status`). It manages **memory** by dividing the RAM between processes and using the rest as cache (`free -h`, `VmRSS`). It manages **devices** by hiding them behind special files and mounted file systems (`lsblk`, `df -h`, `/dev`). The most surprising things for me were that `sleep` uses almost 8 MB of RAM on this system and that even `ls` makes more than a hundred system calls.
