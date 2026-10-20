# Lab 6: Inside the xv6 File System

Sergiu Cătănoi, FAF-242

## Purpose of the work

To see in xv6 the same file-system ideas as in ext4 (inodes, directories as tables of entries, hard links, fixed limits), to write my own `mystat` program on top of the `stat()` call, to measure the limits written in `kernel/fs.h`, and to write `find`, which walks the directory tree recursively.

## Before you start

I used my `~/xv6-riscv` tree from the previous labs (toolchain and QEMU already checked). Each new program is a file `user/NAME.c` plus a line `$U/_NAME\` in UPROGS; I added `$U/_mystat\` and `$U/_find\`. To start from a clean disk image I used `make clean ; make qemu`.

## Part 1. Read what xv6 shows you

```
$ ls
$ mkdir a
$ ls a
```

*Figure 1.1 – ls in the root directory of xv6*

*Figure 1.2 – A new directory a and its content*

*Figure 1.3 – kernel/stat.h and the directory entry in kernel/fs.h*

### Observe

**(1) What do types 1, 2 and 3 mean (kernel/stat.h)?**

`T_DIR 1` — directory, `T_FILE 2` — regular file, `T_DEVICE 3` — device. In the listing `.`, `..` and `a` have type 1, the programs and README type 2, and `console` type 3.

**(2) Which inode number does the root directory have, and why are . and .. the same there?**

Inode 1 (`ROOTINO`). Normally `..` points to the parent directory, but the root has no parent, so when `mkfs` builds the disk it makes `..` of the root point to the root itself. That is why both lines show `1 1 1024` (type 1, inode 1, size 1024).

**(3) An empty directory a has size 32. How big is one entry, and which two entries does a contain?**

`struct dirent` is a `ushort inum` (2 bytes) plus `char name[DIRSIZ]` with DIRSIZ = 14, so one entry is 16 bytes. 32 / 16 = 2 entries: `.` (inode 28, a itself) and `..` (inode 1, the root), exactly what `ls a` printed.

## Part 2. Write mystat

I completed `typename()` with a switch on the three type constants, and the loop in `main()`: if `stat()` fails, the error goes to file descriptor 2 and the loop continues with the next argument.

```
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

char *
typename(int t)
{
  switch (t) {
  case T_DIR:
    return "directory";
  case T_FILE:
    return "file";
  case T_DEVICE:
    return "device";
  }
  return "?";
}

int
main(int argc, char *argv[])
{
  struct stat st;

  for (int i = 1; i < argc; i++) {
    if (stat(argv[i], &st) < 0) {
      fprintf(2, "mystat: cannot stat %s\n", argv[i]);
      continue;
    }
    printf("%s: %s, inode %d, links %d, size %d bytes\n", argv[i],
           typename(st.type), st.ino, st.nlink, (int)st.size);
  }
  exit(0);
}
```

*Figure 2.1 – user/mystat.c*

```
$ mystat README . console
$ ln README r2
$ mystat README r2
$ rm README
$ mystat r2
$ cat r2 | wc
```

*Figure 2.2 – mystat and hard links in xv6*

### Observe

**(1) Paste the outputs after ln and after rm. What changed and what did not?**

After `ln README r2`: `README: file, inode 2, links 2, size 2441 bytes` and `r2: file, inode 2, links 2, size 2441 bytes`. After `rm README`: `r2: file, inode 2, links 1, size 2441 bytes`. Only the link count changed (2 → 1) and one name disappeared. The inode number, the type, the size and the data did not change: `cat r2 | wc` still gives `48 336 2441`, the same as README. (The root `.` shows links 2 here, because the directory `a` created in Part 1 has a `..` entry that points to the root; a new directory itself has links 1 — xv6 does not count `.` to avoid a cycle.)

**(2) Find the line in kernel/sysfile.c (sys_unlink) that decrements the link count. When are the data blocks freed?**

Line 244 of `kernel/sysfile.c`: `ip->nlink--;` followed by `iupdate(ip)` and `iunlockput(ip)`. `sys_unlink` only clears the directory entry and decrements the count; it does not free anything. The blocks are freed in `iput()` in `kernel/fs.c`: line 357 checks `ip->ref == 1 && ip->valid && ip->nlink == 0`, and then line 365 calls `itrunc(ip)`, which frees the data blocks. So the data is freed only when the last name is removed **and** the last open reference is closed.

**(3) xv6 has no symbolic links and no permissions. Look at struct dinode in kernel/fs.h: which fields does an xv6 inode have?**

`short type` (file type, 0 = free), `short major` and `short minor` (device numbers, only for T_DEVICE), `short nlink` (number of links), `uint size` (size in bytes) and `uint addrs[NDIRECT+1]` (12 direct block addresses + 1 indirect block). There is no owner, no permission bits and no timestamps, unlike ext4.

*Figure 2.3 – Where sys_unlink decrements nlink and where iput frees the blocks*

*Figure 2.4 – struct dinode in kernel/fs.h*

## Part 3. Measure the limits

```
grep -n "define BSIZE\|define NDIRECT\|define NINDIRECT\|define DIRSIZ" kernel/fs.h
make clean ; make fs.img 2>&1 | grep nmeta
```

*Figure 3.1 – The constants in fs.h and the disk layout printed by mkfs*

```
$ mkdir averyveryverylongname
$ ls
```

*Figure 3.2 – A directory name longer than DIRSIZ*

### Observe

**(1) What does ls show for averyveryverylongname, and which constant explains it?**

It shows `averyveryveryl`: only the first 14 characters. `DIRSIZ = 14` is the size of the name field in a directory entry, so longer names are cut when the entry is written.

**(2) Compute the largest file xv6 can hold.**

BSIZE = 1024 bytes. Direct blocks: NDIRECT = 12. One indirect block holds block numbers of 4 bytes: NINDIRECT = 1024 / 4 = 256. MAXFILE = 12 + 256 = 268 blocks, so the largest file is 268 × 1024 = **274 432 bytes = 268 KiB**.

**(3) From the nmeta line: how many blocks does the whole disk have, and how many for the log, the inodes, and the data?**

`nmeta 47 (boot, super, log blocks 31, inode blocks 13, bitmap blocks 1) blocks 1953 total 2000`. The disk has 2000 blocks of 1 KiB: 47 metadata blocks (1 boot block, 1 superblock, 31 log blocks, 13 inode blocks, 1 bitmap block) and 1953 data blocks.

## Part 4. Write find

I started from `user/ls.c`. `find(path, name)` opens the path and `fstat`s it; if the last component of the path (after the last `/`) equals the searched name, it prints the path. If it is a directory, it reads the `struct dirent` entries one by one, skips free slots (`inum == 0`) and `.` / `..`, builds the full path in a buffer and calls itself recursively. Every directory is closed before returning, because a process can have only 16 open files. I also added the stretch option `-n`, which prints the inode number next to each path.

```
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"
#include "kernel/fcntl.h"

int show_inum; // set by the optional -n argument

// Return a pointer to the last component of path.
char *
lastname(char *path)
{
  char *p;

  for (p = path + strlen(path); p >= path && *p != '/'; p--)
    ;
  return p + 1;
}

void
find(char *path, char *name)
{
  char buf[512], *p;
  int fd;
  struct dirent de;
  struct stat st;

  if ((fd = open(path, O_RDONLY)) < 0) {
    fprintf(2, "find: cannot open %s\n", path);
    return;
  }

  if (fstat(fd, &st) < 0) {
    fprintf(2, "find: cannot stat %s\n", path);
    close(fd);
    return;
  }

  if (strcmp(lastname(path), name) == 0) {
    if (show_inum)
      printf("%s %d\n", path, st.ino);
    else
      printf("%s\n", path);
  }

  if (st.type != T_DIR) {
    close(fd);
    return;
  }

  if (strlen(path) + 1 + DIRSIZ + 1 > sizeof buf) {
    fprintf(2, "find: path too long\n");
    close(fd);
    return;
  }
  strcpy(buf, path);
  p = buf + strlen(buf);
  *p++ = '/';
  while (read(fd, &de, sizeof(de)) == sizeof(de)) {
    if (de.inum == 0)
      continue;
    memmove(p, de.name, DIRSIZ);
    p[DIRSIZ] = 0;
    // never walk back up the tree
    if (strcmp(p, ".") == 0 || strcmp(p, "..") == 0)
      continue;
    find(buf, name);
  }
  close(fd); // only 16 open files per process
}

int
main(int argc, char *argv[])
{
  if (argc < 3 || argc > 4 || (argc == 4 && strcmp(argv[3], "-n") != 0)) {
    fprintf(2, "usage: find <dir> <name> [-n]\n");
    exit(1);
  }
  show_inum = (argc == 4);
  find(argv[1], argv[2]);
  exit(0);
}
```

```
$ mkdir a
$ mkdir a/b
$ echo x > a/b/r2
$ echo y > a/r2
$ ln cat r2
$ find . r2
$ find a b
```

*Figure 4.1 – find on a fresh disk*

`find . r2` printed `./a/b/r2`, `./a/r2` and `./r2`, and `find a b` printed `a/b`, as expected. A missing name prints nothing and a call without arguments prints the usage line.

### Stretch

*Figure 4.2 – find with inode numbers (-n)*

`find . r2 -n` gives `./a/b/r2 30`, `./a/r2 31` and `./r2 3`. `cat` is also inode 3 (`ls cat` → `2 3 36760`), so **./r2 is the same file as cat**: it was made with `ln cat r2`, and mystat shows links 2 and the size of cat for both names. The other two r2 files are different files (inodes 30 and 31, 2 bytes each).

## Conclusions

The xv6 file system shows the same ideas as ext4 in very little code: a directory is a file made of 16-byte entries (inode number + 14-character name), a file is an inode with a type, a link count, a size and 12 + 1 block addresses, and a hard link is just a second entry with the same inode number. `unlink` only decrements the link count; the blocks are freed by `iput` when nothing uses the inode any more. The constants in `fs.h` directly explain the limits I measured: names of at most 14 characters and files of at most 268 KiB. Writing `find` showed how a recursive walk of the tree is built from `open`, `read` of directory entries, `stat` and `close`.
