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

## Environment

- Ubuntu 26.04 in VirtualBox (kernel 7.0, 2 CPUs, 4 GB RAM), gcc 15.2
- xv6-riscv from [mit-pdos/xv6-riscv](https://github.com/mit-pdos/xv6-riscv) (newer than Aug 2025, so the system call is `pause()`, not `sleep()`)
- QEMU 10.2 for RISC-V, `gcc-riscv64-linux-gnu`

## How to run

**Linux programs (Labs 4 and 7)**

```sh
cd lab7
gcc -Wall -Wextra -o run run.c && ./run
gcc -Wall -Wextra -o pipeline pipeline.c && ./pipeline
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

**Lab 3 one-liners**

```sh
cd ~/os-lab3 && bash oneliners.sh    # needs access.log generated as in the lab
```
