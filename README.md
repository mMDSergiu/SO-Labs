# SO Labs

Operating Systems laboratory works, FCIM / FAF, UTM, 2026-2027.
Sergiu Cătănoi, group FAF-242.

The labs alternate between two tracks: **A** uses Linux from the outside (shell, files, processes),
**B** works inside **xv6**, the small teaching Unix from MIT, running on RISC-V in QEMU.

## Labs

| Lab | Topic | Track | Report | Code |
|-----|-------|-------|--------|------|
| [1](lab1) | The OS as a Resource Manager | A (Linux) | [docx](lab1/Lab1_SergiuCatanoi_FAF-242.docx), [md](lab1/report.md) | — |
| [2](lab2) | Meet the OS You Will Build | B (xv6) | [docx](lab2/Lab2_SergiuCatanoi_FAF-242.docx), [notes](lab2/notes.md) | `sleep.c` |
| [3](lab3) | The Command Line: Shell, Pipes and Text Filters | A (Linux) | [docx](lab3/Lab3_SergiuCatanoi_FAF-242.docx) | `oneliners.sh`, `report.sh` |
| [4](lab4) | The xv6 Shell from the Outside | B (xv6) | [docx](lab4/Lab4_SergiuCatanoi_FAF-242.docx) | `sleep.c`, `args.c`, `args_linux.c`, `Makefile` |
| [5](lab5) | The File System with Your Own Hands | A (Linux) | [docx](lab5/Lab5_SergiuCatanoi_FAF-242.docx), [md](lab5/report.md) | — |
| [6](lab6) | Inside the xv6 File System | B (xv6) | [docx](lab6/Lab6_SergiuCatanoi_FAF-242.docx), [notes](lab6/notes.md) | `mystat.c`, `find.c`, `Makefile` |
| [7](lab7) | Three Small Programs: Processes, Redirection, a Pipe | A (Linux) | [docx](lab7/Lab7_SergiuCatanoi_FAF-242.docx), [md](lab7/report.md) | `run.c`, `zombie.c`, `redirect.c`, `pipeline.c`, `pipeline3.c` |
| [8](lab8) | The Same Calls, Inside Your Own OS | B (xv6) | [docx](lab8/Lab8_SergiuCatanoi_FAF-242.docx), [notes](lab8/notes.md) | `run.c`, `pingpong.c`, `primes.c`, `Makefile` |
| [9](lab9) | Watching System Calls with strace | A (Linux) | [docx](lab9/Lab9_SergiuCatanoi_FAF-242.docx), [md](lab9/report.md) | `syscalls.c` |
| [10](lab10) | Add Your Own System Call: trace | B (xv6) | [docx](lab10/Lab10_SergiuCatanoi_FAF-242.docx), [notes](lab10/notes.md) | `trace.c`, `trace.patch` |
| [11](lab11) | The Race and the Semaphore | A (Linux) | [docx](lab11/Lab11_SergiuCatanoi_FAF-242.docx), [md](lab11/report.md) | `race.c`, `mutex.c`, `sem.c`, `order.c`, `parking.c` |
| [12](lab12) | Producer, Consumer and the Other Tools | A (Linux) | [docx](lab12/Lab12_SergiuCatanoi_FAF-242.docx), [md](lab12/report.md) | `prodcons.c`, `condvar.c`, `readers.c`, `deadlock.c` |
| [13](lab13) | Semaphores in Your Own Kernel | B (xv6) | [docx](lab13/Lab13_SergiuCatanoi_FAF-242.docx), [notes](lab13/notes.md) | `sem.c`, `semtest.c`, `mix.c`, `semaphores.patch` |
| [17](lab17) | Threads Share Memory, and Race | A (Linux) | [docx](lab17/Lab17_SergiuCatanoi_FAF-242.docx), [md](lab17/report.md) | `fire.c` |
| [18](lab18) | Build a User-Level Thread Switch | B (xv6) | [docx](lab18/Lab18_SergiuCatanoi_FAF-242.docx), [notes](lab18/notes.md) | `uthread.c`, `uthread_switch.S`, `uthread.patch` |

## Environment

- Ubuntu 26.04 in VirtualBox (kernel 7.0, 2 CPUs, 4 GB RAM), gcc 15.2
- xv6-riscv from [mit-pdos/xv6-riscv](https://github.com/mit-pdos/xv6-riscv) (newer than Aug 2025, so the system call is `pause()`, not `sleep()`)
- QEMU 10.2 for RISC-V, `gcc-riscv64-linux-gnu`

## How to run

**Linux programs (Labs 4, 7, 9, 11, 12 and 17)**

```sh
cd lab7
gcc -Wall -Wextra -o run run.c && ./run
gcc -Wall -Wextra -o pipeline pipeline.c && ./pipeline

cd ../lab9 && gcc -Wall -Wextra -o syscalls syscalls.c && strace ./syscalls
cd ../lab11 && gcc -Wall -pthread -o race race.c && ./race     # threads: always -pthread, no -O2
cd ../lab12 && gcc -Wall -pthread -o prodcons prodcons.c && ./prodcons
cd ../lab17 && gcc -Wall -Wextra -pthread -o fire fire.c && ./fire
```

**xv6 programs (Labs 2, 4, 6 and 8)**

Copy the `.c` files into `~/xv6-riscv/user/` and the lab's `Makefile` over `~/xv6-riscv/Makefile`
(it only adds the `$U/_name\` lines to `UPROGS`), then:

```sh
cd ~/xv6-riscv
make CPUS=1 qemu
```

At the xv6 `$` prompt run the program, e.g. `sleep 10`, `pingpong`, `primes`, `find . r2`.
Exit QEMU with Ctrl-A, then X.

**xv6 kernel labs (Labs 10, 13 and 18)**

These change the kernel, so each lab folder has a patch. Apply them in order on a clean
xv6-riscv tree (Lab 13 builds on Lab 10, Lab 18 on Lab 13):

```sh
cd ~/xv6-riscv
git apply /path/to/SO-Labs/lab10/trace.patch
git apply /path/to/SO-Labs/lab13/semaphores.patch
git apply /path/to/SO-Labs/lab18/uthread.patch
make CPUS=1 qemu
```

Then at the `$` prompt: `trace 32 grep hello README`, `semtest`, `mix lock`, `uthread`
(for `mix` without the lock use `make CPUS=2 qemu`, so the two processes really run in parallel).

**Lab 3 one-liners**

```sh
cd ~/os-lab3 && bash oneliners.sh    # needs access.log generated as in the lab
```
