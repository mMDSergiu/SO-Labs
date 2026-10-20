# Lab 5: The File System with Your Own Hands

Sergiu Cătănoi, FAF-242

## Purpose of the work

To check on a real Linux system everything from the lecture about file systems: the directory tree and the file types, inodes and the names that point to them, hard and symbolic links, permissions (including the special bits), and the disks and kernel information underneath. No programming, only commands, careful observation and short explanations.

## Before you start

I worked as my normal user, not as root, because root ignores most permission checks:

```
whoami
mkdir -p ~/os-lab5 && cd ~/os-lab5
```

*Figure 0.1 – Working as a normal user*

## Part 1. The tree and the file types

```
ls /
ls -ld /etc /etc/passwd /bin /dev/null /tmp
ls -l /dev | head
file /usr/bin/ls /etc/passwd /bin
du -sh /var/log 2>/dev/null ; du -sh /usr 2>/dev/null
```

*Figure 1.1 – The root directory and the types of five paths*

*Figure 1.2 – Device files in /dev*

*Figure 1.3 – file and du*

### Observe

**(1) For each path in the second line, write its type from the first letter of ls -l.**

`/etc` — `d`, directory; `/etc/passwd` — `-`, regular file; `/bin` — `l`, symbolic link; `/dev/null` — `c`, character device; `/tmp` — `d`, directory (with the sticky bit, `drwxrwxrwt`).

**(2) What is /bin on your system: a directory or a link, and to where?**

A symbolic link: `/bin -> usr/bin` (size 7, the length of "usr/bin"). `file /bin` says `symbolic link to usr/bin`. Ubuntu merged /bin, /sbin and /lib into /usr. Interesting: on Ubuntu 26.04 even `/usr/bin/ls` is a link, to `../lib/cargo/bin/coreutils/ls`, because the core utilities are now the Rust implementation.

**(3) Find one character device and one block device in /dev.**

Character devices: `/dev/null` (`c`, major 1, minor 3), `/dev/tty0`, `/dev/console`. Block devices: `/dev/sda` (`b`, major 8, minor 0, the whole disk) and `/dev/sda1` (8, 1, the first partition). A character device is read as a stream of bytes, a block device in fixed-size blocks with random access.

**(4) Which is bigger, /var/log or /usr, and by roughly how much?**

/usr is much bigger: 5.0 GB against 86 MB for /var/log, about 60 times bigger (≈ 4.9 GB more). /usr holds all the installed programs and libraries; /var/log only the log files.

## Part 2. Inodes and links

```
echo hello > notes.txt
stat notes.txt
ls -li notes.txt
```

*Figure 2.1 – stat and ls -li of a new file*

```
ln notes.txt hard.txt
ls -li notes.txt hard.txt
rm notes.txt
cat hard.txt ; ls -li hard.txt
```

*Figure 2.2 – A hard link survives removing the original name*

```
ln -s hard.txt soft.txt
ls -li hard.txt soft.txt
cat soft.txt
rm hard.txt
cat soft.txt ; ls -l soft.txt
```

*Figure 2.3 – A symbolic link breaks when its target is removed*

Prediction for the directories: a new directory has 2 links; after creating two subdirectories it has 4. The result matched:

```
mkdir d ; ls -ld d
mkdir d/x d/y ; ls -ld d
```

*Figure 2.4 – Link count of a directory*

```
echo x > one.txt ; ls -l one.txt ; du -h one.txt
truncate -s 1G big.img ; ls -lh big.img ; du -h big.img
rm big.img
```

*Figure 2.5 – Size is not space*

### Observe

**(1) Which number in stat is the inode, and which tells how many names the file has?**

`Inode: 2360457` is the inode number (the same number is the first column of `ls -li`). `Links: 1` is the link count: how many directory entries (names) point to this inode.

**(2) After rm notes.txt, why could you still read hard.txt? What does rm really remove?**

`ln` did not copy anything: `hard.txt` and `notes.txt` were two names of the same inode 2360457 (link count 2). `rm` only removes a name: it deletes the directory entry and decreases the link count (system call `unlink`). The inode and the data are freed only when the count reaches 0 and no process has the file open. After `rm notes.txt` the count was 1, so the data was still there under the name hard.txt.

**(3) Why did cat soft.txt fail at the end, although soft.txt still exists? How big is soft.txt and why?**

A symbolic link has its own inode (2360458) and only stores a path. When `cat` opens it, the kernel follows the path `hard.txt`, which no longer exists, so the result is `No such file or directory` (a dangling link). soft.txt has size 8 bytes, which is exactly the length of the text "hard.txt" it contains.

**(4) A new directory has 2 links, and 4 after you create two subdirectories. Explain where each link comes from.**

The 2 links of a new directory are its name `d` in the parent directory and the entry `.` inside d itself. Each subdirectory has an entry `..` that points back to d, so `x/..` and `y/..` add one link each: 2 + 2 = 4. `ls -lia d` shows that `.` has the same inode number as d.

**(5) Why does a 2-byte file use 4.0K, and a 1 GB file use 0?**

The file system allocates space in whole blocks of 4 KiB, so even 2 bytes take one full block (`stat` shows 8 blocks of 512 bytes = 4 KiB). The 1 GB file made with `truncate` is a **sparse** file: only its size was set in the inode, no data was written, so no blocks are allocated (0 blocks); reading it returns zeros. `ls` shows the size, `du` shows the space actually used.

## Part 3. Permissions

```
echo secret > s.txt
chmod 600 s.txt ; ls -l s.txt
chmod 000 s.txt ; cat s.txt
chmod u+r s.txt ; cat s.txt
```

*Figure 3.1 – Permissions of a file I own*

```
umask ; touch new.txt ; mkdir newdir ; ls -ld new.txt newdir
```

*Figure 3.2 – umask and the default permissions*

Predictions for the box experiment: with only `r` I expected `ls box` to work and `cat box/f` to fail; with only `x` the opposite. Both predictions were right:

```
mkdir box ; echo hi > box/f
chmod u=r,go= box  ; ls box ; cat box/f     # read only
chmod u=x,go= box  ; ls box ; cat box/f     # execute only
chmod 755 box
```

*Figure 3.3 – Read and execute permission on a directory*

```
ls -l /usr/bin/passwd ; ls -ld /tmp
cat /etc/shadow
ls -l /etc/shadow
```

*Figure 3.4 – setuid, sticky bit and other people's files*

### Observe

**(1) Write 600, 644, 755 and 700 as rwx strings, and give one real use for each.**

600 = `rw-------`: private files, for example the SSH private key `~/.ssh/id_ed25519`. 644 = `rw-r--r--`: ordinary files that everybody may read, like `/etc/passwd` or a web page. 755 = `rwxr-xr-x`: programs and public directories, like `/usr/bin` or `box` at the end. 700 = `rwx------`: private directories or scripts, like `~/.ssh`.

**(2) With chmod 000 you own the file but cannot read it. Why does ownership not help?**

The kernel checks only one class: if I am the owner, it uses the owner bits, and they are `---`, so `cat` gets `Permission denied`. It does not fall back to the group or others. Ownership gives me something else: the right to change the permissions, which is why `chmod u+r` worked and then `cat` did too.

**(3) What is your umask, and how does it explain the permissions of new.txt and newdir?**

The umask is `0002`: it removes write permission for others from every new file. Programs create files with 666 and directories with 777, and the umask is subtracted: 666 − 002 = 664 (`-rw-rw-r--` for new.txt), 777 − 002 = 775 (`drwxrwxr-x` for newdir).

**(4) Explain the box experiment: what does r allow on a directory, and what does x allow?**

A directory is a table of names → inodes. `r` allows reading that table: `ls box` printed `f`, but `cat box/f` was denied because going *through* the directory to the file needs `x`. `x` allows searching (traversing) the directory to reach a name you already know: `cat box/f` printed `hi`, but `ls box` failed with `cannot open directory`, because listing needs `r`.

**(5) What do the s in /usr/bin/passwd and the t in /tmp mean, and why does passwd need the s?**

`s` in the owner's x position (`-rwsr-xr-x root`) is the **setuid** bit: the program runs with the privileges of the file's owner, root, not of the user who started it. passwd needs it because it must write the new password hash into `/etc/shadow`, which belongs to root and is not even readable for me (`-rw-r----- root shadow`, `cat` → Permission denied). `t` on /tmp (`drwxrwxrwt`) is the **sticky** bit: everyone can create files in /tmp, but only the owner of a file (or root) can delete or rename it.

## Part 4. Disks and the kernel as files

```
lsblk
df -h
mount | grep " / "
grep -c processor /proc/cpuinfo
head -3 /proc/meminfo
head -5 /proc/self/status
ls -l /proc/self/fd
```

*Figure 4.1 – The disk, its partitions and the root file system*

*Figure 4.2 – CPU, memory and the process itself seen through /proc*

### Observe

**(1) Draw your disk: disk name, partitions, which one is mounted at / and with what file system type.**

One virtual disk `sda` with two partitions; the root file system is on `sda2` and its type is **ext4** (`/dev/sda2 on / type ext4 (rw,relatime)`). There is also `sr0`, the virtual CD-ROM drive (the `loop` devices of the snaps are hidden with `-e7`).

```
sda  (54.6 GB, virtual disk)
├── sda1   1.0 GB   vfat   mounted at /boot/efi   (EFI system partition)
└── sda2  53.6 GB   ext4   mounted at /           (root file system)
```

**(2) How full is your root file system?**

15% used: 7.4 GB used of 53 GB, 43 GB available.

**(3) How many CPU cores and how much RAM does your laptop have, according to /proc?**

The VM has 2 processors (`grep -c processor /proc/cpuinfo` → 2) and `MemTotal: 3461104 kB`, about 3.3 GiB (4 GB were given to the VM; the kernel reserves part of it).

**(4) /proc/self/status showed the name of a program. Which one, and why that one?**

`Name: head`. `/proc/self` is a link that always points to the directory of the process that opens it, and the process that read the file was `head` itself. In the same way `ls -l /proc/self/fd` showed the descriptors of `ls`: 0, 1, 2 on the terminal `/dev/pts/1` and 3 for the directory it was reading.

## Stretch

```
gzip -c /etc/passwd > notes.txt ; file notes.txt ; xxd notes.txt | head -1
```

*Figure 5.1 – Magic numbers: file looks at the content, not at the name*

(a) Although the name ends in .txt, `file` says `gzip compressed data`. It reads the first bytes: `1f 8b` is the gzip magic number (then `08` = deflate). A real text file (`one.txt`) starts with printable characters (`78 0a` = "x\n").

```
find / -xdev -perm -4000 -type f 2>/dev/null
```

*Figure 5.2 – setuid programs on the system*

(b) 16 setuid programs. Besides the usual `passwd`, `su`, `sudo`, `mount`, `umount`, `chsh`, `chfn`, `gpasswd`, `pkexec`, `fusermount3` there are some less common ones: two versions of su and sudo (`/usr/lib/cargo/bin/sudo` is the new Rust sudo-rs, `/usr/bin/sudo.ws` the classic one), `pppd`, `ntfs-3g`, `ssh-keysign` and `dbus-daemon-launch-helper`.

```
head -c 50M /dev/zero > bigfile
exec 3< bigfile ; rm bigfile ; ls -l /proc/$$/fd
exec 3<&-
```

*Figure 5.3 – Deleting a file that is still open*

(c) After `rm`, descriptor 3 of my shell still points to `/home/vboxuser/os-lab5/bigfile (deleted)` and `df` still shows 7.5 G used: the name is gone, but the inode is still in use. Only after closing it (`exec 3<&-`) the space was really freed (7.4 G). This is the rule from Part 2: data is freed when the link count is 0 **and** nobody has the file open.

```
truncate -s 64M disk.img ; mkfs.ext4 -q disk.img
sudo mount -o loop disk.img /mnt
df -h /mnt ; df -i /mnt
sudo umount /mnt ; rm disk.img
```

*Figure 5.4 – A 64 MB ext4 file system in a file*

(d) mkfs created **16384 inodes** for the 64 MB image (one inode per 4 KiB of space); 12 are already used by the root directory, lost+found and the reserved inodes. The number of inodes is fixed when the file system is created: you can run out of inodes even with free space.

## Conclusions

A file is an inode (type, permissions, owner, size, block addresses, link count), and a name is only a directory entry that points to it. That explains hard links, why `rm` is really unlink, why an open deleted file still takes space, and why a directory's link count is 2 + the number of subdirectories. A symbolic link is a separate small file that stores a path and can break. Permissions are checked for exactly one class (owner, group or others); on a directory `r` means listing and `x` means passing through; setuid and the sticky bit solve the passwd and /tmp problems. Finally `/dev` and `/proc` show that disks, devices and even the running processes are presented as files.
