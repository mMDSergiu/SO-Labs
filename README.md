# os-2026-SergiuCatanoi

Operating Systems laboratory works, FCIM / FAF, UTM, 2026-2027.
Sergiu Cătănoi, group FAF-242.

| Lab | Topic | Track | Contents |
|-----|-------|-------|----------|
| [lab1](lab1) | The OS as a Resource Manager | A (Linux) | report, report.md |
| [lab2](lab2) | Meet the OS You Will Build | B (xv6) | report, notes.md, sleep.c |
| [lab3](lab3) | The Command Line: Shell, Pipes and Text Filters | A (Linux) | report, oneliners.sh, report.sh |
| [lab4](lab4) | The xv6 Shell from the Outside | B (xv6) | report, sleep.c, args.c, args_linux.c, Makefile |
| [lab5](lab5) | The File System with Your Own Hands | A (Linux) | report, report.md |
| [lab6](lab6) | Inside the xv6 File System | B (xv6) | report, notes.md, mystat.c, find.c, Makefile |
| [lab7](lab7) | Three Small Programs: Processes, Redirection, a Pipe | A (Linux) | report, report.md, run.c, zombie.c, redirect.c, pipeline.c, pipeline3.c |
| [lab8](lab8) | The Same Calls, Inside Your Own OS | B (xv6) | report, notes.md, run.c, pingpong.c, primes.c, Makefile |

The xv6 programs go into `~/xv6-riscv/user/` and the Makefile replaces `~/xv6-riscv/Makefile`
(it only adds the `$U/_name\` lines to `UPROGS`). Build and run with `make qemu`, exit with Ctrl-A X.

Lab 3 one-liners: `cd ~/os-lab3 && bash oneliners.sh` (needs `access.log` generated as in the lab).
