# Lab 5 (HLS on the AUP-ZU3): setup and work plan for Claude

You are helping on a fresh machine with the tool install and with the lab itself. Read this first, then
`NewExercise5_HLS.pdf` (the assignment, Greek) and `Vitis_Unified_IDE_Introduction.pdf` (install guide).

## Situation
- NTUA ECE "Embedded Systems Design", lab 5. Team: Achilleas-Odysseas Metsis, Iason Zakynthinos.
- **Deadline: the lab is open for this assignment only one more day.** Everything that does not need
  the board must be done before going there. In the lab only: program over JTAG, run, record UART output.
- Expected machine: 2019 MacBook Pro 16" (Intel i9) booted into **Windows (Boot Camp)**. Possibly an
  Ubuntu PC instead. Vitis/Vivado do **not** run on macOS.
- Supported OS (install guide): Windows 11 24H2/25H2; Ubuntu 22.04.4/22.04.5, 24.04.1-24.04.4, 26.04.

## 1. Pre-checks (do these before downloading)
- OS version: Windows `winver` (Windows 10 is not on the list; warn the user, it may still work).
  Ubuntu `lsb_release -a`.
- Free disk on the install drive: **≥100 GB** (install is ~70 GB, plus room while installing).
  On Boot Camp only the Windows partition counts.
- RAM: 16 GB comfortable, 8 GB workable.
- Ask the user whether the teammate already has the tools installed (backup machine).

## 2. Downloads
| What | Where |
|---|---|
| AMD Unified Installer 2026.2 (web installer, needs a free AMD account) | https://www.amd.com/en/support/downloads/adaptive-socs-and-fpgas/development-tools/2026-2.html |
| AUP-ZU3 board files | https://github.com/RealDigitalOrg/aup-zu3-bsp |
| Course code (host/, 01/, 02/, tb_files/, dataset.h) | https://drive.google.com/file/d/1q7VnBdVh57rca34gCyj_jo5Ygfbq7ufY/view?usp=sharing |
| Serial terminal | Windows: PuTTY (https://putty.org); Linux: `screen` |

The user signs in to AMD and Google Drive themselves. Never type their passwords.
The dataset is small (it is `dataset.h` inside the course code); only the tools are large.

## 3. Install
- Product: **Vitis** (Vitis Unified IDE + Vivado). Devices: only **Zynq UltraScale+ MPSoCs** (keeps it small).
- Tick the **cable / JTAG drivers** option (Windows: needs admin). Without it the board is not found.
  On Linux, run the installer's `install_drivers` script afterwards as root.
- Licence: Vivado → *Manage Licenses 2026.2* → *Obtain License* → *Connect Now* → AMD account →
  **Vivado Basic Tier License**, node-locked to the MAC address (Host ID) of the Ethernet/WiFi adapter
  (Linux: `ip link show`). Download `Xilinx.lic`, then *Manage Licenses* → *Load License* → *Copy License*.
  The xczu3eg is covered by the free tier.
- Board files: unzip the board-files repo somewhere fixed, then in the Vivado Tcl console
  `set_param board.repoPaths [list "<path-to-board-files>"]`. To make it permanent, put that line in
  `Vivado_init.tcl` (Windows: `%APPDATA%\Xilinx\Vivado\`, Linux: `~/.Xilinx/Vivado/`).
  Check: *New Project → Boards* lists "Zynq UltraScale+ AUP-ZU3 4GB Development Board".
- Vitis Unified IDE: *Set Workspace* to a folder outside OneDrive, with no spaces in the path.

## 4. Project settings (from the assignment)
- HLS component: design files `calcDist.cpp`, `calcDist.h`; testbench `tb_calcDist.cpp`, `dataset.h`;
  top function `calcDistancesHW`; part `xczu3eg-sfvc784-2-e`; clock 10 ns;
  `package.output.format=ip_catalog`. Under `[hls]` in `hls_config.cfg` add:
  ```
  syn.compile.pipeline_loops=0
  syn.array_partition.throughput_driven=off
  syn.interface.m_axi_max_widen_bitwidth=128
  syn.interface.m_axi_alignment_byte_size=16
  ```
- Vivado: RTL project, board AUP-ZU3 **4GB**; IP repo `<hls_component>/calcDistancesHW/hls/impl`;
  block design: Zynq UltraScale+ MPSoC → Run Block Automation (Apply Board Preset) → enable
  **AXI HPM0 FPD** (master) and **AXI HP0 FPD** (slave) → PL0 clock = HLS clock → add
  `calcDistancesHW`, **Data width 128** → Run Connection Automation (all) → Validate →
  Create HDL Wrapper (let Vivado manage) → Generate Bitstream (~20-30 min) →
  Export Hardware **with bitstream** → `.xsa`.
- Vitis: Platform component from the `.xsa` (standalone, psu_cortexa53_0, 64-bit); Application
  component with `main.cpp`, `dataset.h`, `calcDist.h`; host `-O0` to start
  (Settings → UserConfig.cmake → Optimization Level).
- Board: BOOT switch to **JTAG**, UART 115200 baud (Windows COMx, Linux /dev/ttyACMx).

## 5. Work plan (tonight)
1. Q1A baseline: C simulation, C synthesis; save the synthesis report (latency, II, cycles per loop,
   LUT/FF/DSP/BRAM). Then package → bitstream #1 → platform → app. Do this first: it flushes out
   setup mistakes.
2. Q1C/D: try directives (PIPELINE, UNROLL, ARRAY_PARTITION, interface/burst) with **C synthesis
   only**; record every try (directives, cycles, LUT, FF, DSP, BRAM) in `results/q1_designs.csv`.
   Goal II=1. Best one → bitstream #2.
3. Q2: `ap_fixed` DTYPE1, choose INT_BITS/DEC_BITS (ratings 0..5 in 0.5 steps → 1 fractional bit is
   exact; integer bits must hold the differences/squares/sums). Record, bitstream #3.
   C simulation may report a mismatch when precision changes; the assignment says that is expected.
4. Q4 (go faster some other way: higher clock, wider transfers, more parallel units) → bitstream #4
   if time allows.
5. Keep one Vivado project/.xsa/platform/app per design so in the lab each one is just Run.

## 6. In the lab
For each prepared app: program + run, save the UART output (cycles SW/HW, speedup, top-10 list) to
`results/board_<design>.txt`. Q3: rebuild only the host app with -O1, -O2, -O3 and rerun the best
design (no new bitstream).

## Repository conventions
- Put our versions of `calcDist.cpp`/`calcDist.h` per question in `q1_baseline/`, `q1_optimized/`,
  `q2_fixed/`, `q4/`; reports and CSVs in `results/`; report LaTeX in `report/` (pdfLaTeX, same
  preamble as `lab/Lab4/report/lab4_report.tex`).
- Do not commit Vivado/Vitis project folders, bitstreams over a few MB, or `Xilinx.lic`.
- Commit/push only when the user asks.
