# Lab 4: cross-compiling for ARM and building a Linux kernel

Assignment: [Exercise6.pdf](Exercise6.pdf). Target: QEMU `vexpress-a9` (Cortex-A9) running Debian Wheezy armhf.
Host: x86-64 Ubuntu (Exercise 1 was done on WSL Ubuntu).

**Status:** done. Exercise 1 in report section 2 (on WSL), Exercise 2 in report section 3 (on native
Ubuntu 26.04 with the Linaro GCC 4.8 toolchain): kernel `3.16.84+` with system call 386 `greeting`,
running on the guest. Report: [report/lab4_report.pdf](report/lab4_report.pdf). Host setup and every
command: [SETUP.md](SETUP.md).

The submitted archive `lab4.zip` (not in git, `.gitignore`) holds the report PDF, the changed kernel
files and `syscall.patch`, the kernel image with its initrd and device tree, `test_greeting.c`, the
scripts and `results/`.

```
lab/Lab4/
├── Exercise6.pdf                  assignment
├── SETUP.md                       host setup and step-by-step commands for Exercise 2
├── given/                         files given by the course
│   ├── phods.c                    PHODS with gettimeofday() (Lab 1 code)
│   ├── kernel_config              .config for linux-source 3.16
│   ├── builddeb_hf.patch          makes deb-pkg produce armhf packages
│   └── sources.list               archived Debian repositories for the guest
├── part1_toolchain/               Exercise 1: crosstool-ng and Linaro toolchains
│   ├── build_log.md               problems while building the toolchain and their fixes
│   ├── answers.md                 answers to questions 1-8
│   ├── phods/                     build and run scripts for phods.c
│   ├── my_foo/                    mlab_foo() added to glibc, and the program that calls it
│   └── results/                   sizes, run on QEMU (screenshots in report/figures)
├── part2_kernel/                  Exercise 2: new kernel with a system call
│   ├── build_kernel.sh, run_qemu.sh, guest.sh (ssh/scp to the guest)
│   ├── syscall.patch              all changes to the kernel source as one diff
│   ├── kernel_changes/            the changed kernel files, same paths as in the source tree
│   ├── syscall_test/              C program that uses the new system call
│   ├── image/                     final kernel image, initrd and the device tree QEMU needs for it
│   └── results/                   uname before/after, dmesg, dpkg --info, boot log, run on the old kernel
└── report/
    ├── lab4_report.pdf            submitted report
    ├── lab4_report.tex            its source (Overleaf, pdfLaTeX)
    └── figures/                   terminal screenshots of Exercise 1
```

QEMU images, toolchains, kernel source and .deb packages are not in the repository (see .gitignore).
