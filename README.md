# Embedded Systems Design: lab exercises

NTUA ECE, 9th semester (Σχεδίαση Ενσωματωμένων Συστημάτων), 2026.
Achilleas-Odysseas Metsis, Iason Zakynthinos.

| Lab | Topic | Platform | Report |
|---|---|---|---|
| [Lab 1](lab/Lab1) | Loop optimizations and design space exploration of the PHODS motion estimation kernel; cache DSE in gem5 | Renesas S7G2 (Cortex-M4), gem5 | [lab1_report.pdf](lab/Lab1/lab1_report.pdf) |
| [Lab 2](lab/Lab2) | Dynamic data type refinement (DDTR) and dynamic memory management (DMM) of YOLOv5 Non-Maximum Suppression | AUP-ZU3 (Zynq UltraScale+, Cortex-A53) | [lab2_el23408.pdf](lab/Lab2/report/lab2_el23408.pdf) ([source](lab/Lab2/report/lab2_report.tex)) |
| [Lab 4](lab/Lab4) | Cross-compiling for ARM (crosstool-ng, Linaro), building a Linux kernel with a new system call | QEMU vexpress-a9 (Cortex-A9), Debian armhf | [lab4_report.pdf](lab/Lab4/report/lab4_report.pdf) ([source](lab/Lab4/report/lab4_report.tex)) |
| [Lab 5](lab/Lab5) | High-Level Synthesis: FPGA accelerator for a KNN movie recommender (Vitis HLS, Vivado) | AUP-ZU3 (Zynq UltraScale+ PL + Cortex-A53) | [lab5_report.pdf](lab/Lab5/report/lab5_report.pdf) |
| [Lab 6](lab/Lab6) | HLS acceleration of a GAN generator (MNIST image completion), quality vs. bit width on PYNQ | AUP-ZU3 (Zynq UltraScale+ PL + Cortex-A53), PYNQ | [lab6_report.pdf](lab/Lab6/report/lab6_report.pdf) ([source](lab/Lab6/report/lab6_report.tex)) |

---

## Lab 1: PHODS on the Renesas S7G2 and gem5

```
lab/Lab1/
├── Exercise1.pdf, Renesas_Starter_Guide.pdf   assignment and board guide
├── lab1_report.pdf                            final report
├── reference/exercise1a_original.c            the original PHODS code of the assignment
├── src/                                       Part 1, board code (e2studio "Blinky" project)
│   ├── hal_entry.c                            measurement loop: DWT->CYCCNT, results in g_results
│   ├── phods_baseline.h, phods_variants.h     original and optimized versions (v1-v4)
│   └── phods_config.h, phods_runs.h, ...      block sizes, run table, test images
├── test/host_test.c, Makefile                 correctness check on a PC: `make -C lab/Lab1/test run`
├── tools/analyze.py                           GDB dump of g_results -> CSV and plots
└── part2/                                     Part 2, gem5
    ├── scripts/                               one script per question, run in the gem5 container
    └── results/                               CSVs, plots and logs of every gem5 run
```

## Lab 2: DDTR and DMM of YOLOv5 NMS on the AUP-ZU3

```
lab/Lab2/
├── Lab2_askisi.pdf, Lab2_AUP-ZU3-Guide.pdf    assignment and board guide
├── BOARD_GUIDE.md                             step by step: code to the board, measuring, results back
├── report/                                    final report PDF and its LaTeX source
├── Source_codes/                              the course repository, with our changes
│   ├── yolo_nms/
│   │   ├── postprocess.cpp                    nms() on DDTR: erase loop (Q2), #ifdef NMS_FLAG loop (Q4)
│   │   ├── allocators/                        arena, first-fit, best-fit (ours), worst-fit (given)
│   │   ├── board_measure.sh                   builds and measures all 91 versions on the board
│   │   ├── test/alloc_stress.cpp              random malloc/free check of the allocators
│   │   └── build.sh, main.cpp, upstream/, data/   given by the course
│   ├── ddtr_student/                          the DDTR library (given)
│   └── perf_setup/                            perf install scripts for the board (given)
├── results/
│   ├── q1 ... q4/                             memory footprints: Massif (glibc) and -DALLOC_STATS
│   └── board/                                 time and l2d_cache_refill measured on the AUP-ZU3
└── tools/massif_nms.py                        sums the nms() part of a Massif peak snapshot
```

Build and check one version (on the board, or any arm64/x86 Linux with g++):
```bash
cd lab/Lab2/Source_codes/yolo_nms
./build.sh double_linked_list arena -DVALIDATE
./bin/nms-double_linked_list-arena-validate input=data/detrac_y5s_640.bin   # validate: OK
```

Main results (AUP-ZU3, one pass of `nms()` over all 192 frames):

| Version | Time (ms) | Footprint (B) |
|---|---:|---:|
| Original (`std::vector`, glibc) | 347.54 | 295,936 |
| Q2 best time: DLLR-NS, glibc | 86.32 | 155,712 |
| Q2 least memory: SLL-NS, glibc | 103.73 | 148,224 |
| Q3 best time: DLL-NS, arena | 54.87 | 162,624 |
| Q4 best: SLLR-NS, arena, flags | 58.95 | 148,816 |

## Lab 4: cross-compiling and a custom kernel

See [lab/Lab4/README.md](lab/Lab4/README.md) for the layout and [lab/Lab4/SETUP.md](lab/Lab4/SETUP.md)
for the host setup and every command of Exercise 2.

- **Exercise 1:** `phods.c` cross-compiled with a crosstool-ng toolchain (glibc 2.34+) and with Linaro
  GCC 4.8: ELF attributes, dynamic vs static sizes, `strip`, glibc version mismatch on the guest.
- **Exercise 2:** Debian `linux-source-3.16` cross-compiled with Linaro GCC 4.8 into `.deb` packages,
  with a new system call 386 `greeting(int team_no)` that prints
  `Greeting from kernel and team no 12 (Metsis - Zakynthinos)` to the kernel log.

| | Before | After |
|---|---|---|
| `uname -r` | `3.2.0-4-vexpress` (Debian) | `3.16.84+` (ours) |
| `./test_greeting` | `Function not implemented` | returns 0, message in `dmesg` |

The 3.16 kernel only boots on QEMU vexpress-a9 with a device tree (`-dtb vexpress-v2p-ca9.dtb`).

Build and boot (after [SETUP.md](lab/Lab4/SETUP.md)):
```bash
cd lab/Lab4/part2_kernel
./build_kernel.sh syscall   # ~1 min on 24 threads, .deb files in ~/lab4
./run_qemu.sh new           # boots image/vmlinuz-3.16.84+
```

## Lab 5: HLS accelerator on the AUP-ZU3

See [lab/Lab5/README.md](lab/Lab5/README.md) for the layout, the code walkthrough and
[LAB_GUIDE.md](lab/Lab5/LAB_GUIDE.md) for building and running on the board.

`calcDistancesHW` (Euclidean distances of 1024 movies × 32 users, KNN recommender) as a
Vitis HLS 2026.2 accelerator in the PL, run bare-metal against the same code on the A53:

| Version | PL clock | HW per call (µs) | Speedup vs A53 -O0 |
|---|---:|---:|---:|
| Q1A/B no directives | 100 MHz | 5490.50 | 0.25× |
| Q1C pragmas, all loops II=1 | 100 MHz | 108.47 | 12.74× |
| Q2 fixed point `ap_ufixed<12,10>` (224 → 63 DSP) | 100 MHz | 107.19 | 12.90× |
| Q4 streaming, load and compute overlapped | 250 MHz | 46.01 | 30.05× |

With the host at -O3 the A53 takes 137.45 µs, and the Q4 accelerator is still 2.99× faster.

Course lectures and exams are kept out of the repository (copyrighted material).
