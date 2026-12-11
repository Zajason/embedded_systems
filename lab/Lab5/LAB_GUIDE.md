# Lab 5: running everything on the AUP-ZU3 and saving the results

Everything that does not need the board is already built on this laptop. In the lab you
only plug in the board, run **one PowerShell command**, and the UART output of every run
is saved into `lab/Lab5/results/`. A manual fallback through the Vitis IDE + PuTTY (the
way the assignment describes it) is in [section 5](#5-fallback-vitis-ide--putty).

## 0. What the runs are

| Run | Bitstream (PL clock) | Host `-O` | Answers |
|---|---|---|---|
| `q1_baseline_O0`  | baseline, no directives (100 MHz)     | -O0 | Q1B |
| `q1_optimized_O0` | Q1C directives, float (100 MHz)        | -O0 | Q1C |
| `q2_fixed_O0`     | Q2 `ap_ufixed<12,10>` + directives (100 MHz) | -O0 | Q2 |
| `q2_fixed_O1/O2/O3` | same bitstream as `q2_fixed_O0`      | -O1/-O2/-O3 | Q3 |
| `q4_O0`           | Q4 streaming fixed point (250 MHz)     | -O0 | Q4 |
| `q4_O1/O2/O3`     | same bitstream as `q4_O0`              | -O1/-O2/-O3 | Q3 (extra) |

All ten are prebuilt in `lab/Lab5/build/lab/<design>/` (bitstream `design.bit`,
`psu_init.tcl`, one `.elf` per run). One run takes ~15-30 s (the baseline ~40 s).

## 1. Before leaving home (5 min)

1. Check the prebuilt files exist. In a PowerShell terminal in the repo:
   ```powershell
   Get-ChildItem lab\Lab5\build\lab -Recurse -File | Select-Object FullName, Length
   ```
   You should see 4 folders (`q1_baseline`, `q1_optimized`, `q2_fixed`, `q4`), each with
   `design.bit`, `psu_init.tcl` and its `.elf` files (q2_fixed and q4 have O0-O3).
   If something is missing, rebuild it ([section 7](#7-rebuilding-something)).
2. Bring: laptop + charger, a **micro-USB data cable** (not charge-only) for the board's
   JTAG/UART port. The lab has the board and its power supply.

## 2. Board setup in the lab

1. Power **off**. Set the **BOOT mode switch to JTAG** (the switch circled in green in the
   assignment's board photo; JTAG = all boot-mode switches in the JTAG position, see the
   label printed next to it).
2. Connect the micro-USB cable from the board's **JTAG/UART (PROG/UART)** port to the laptop.
3. Connect power and switch the board **on**. The power LED lights; Windows installs/uses the
   FTDI drivers we installed with Vitis (needs a few seconds the first time).
4. Find the board's COM port: *Device Manager → Ports (COM & LPT)*. The board shows up as
   one or two *USB Serial Port (COMx)* entries. Or in PowerShell:
   ```powershell
   [System.IO.Ports.SerialPort]::GetPortNames()
   ```
   If there are two, the UART is usually the higher number. If the run below prints
   nothing on the UART, try the other one.
5. Close anything else that might hold the COM port (PuTTY, Vitis serial monitor).

## 3. Run everything (one command)

From the repository root (`C:\Users\zakja\dev\embedded_systems`):

```powershell
powershell -ExecutionPolicy Bypass -File lab\Lab5\scripts\run_on_board.ps1 -Com COM5
```

(replace `COM5` with the port from step 2.4; with only one COM port you can leave
`-Com` out). For each run the script:

1. opens the UART at 115200 baud,
2. calls `xsdb` with `scripts/run_board.tcl`: system reset → program the PL with the
   design's bitstream → PS init (`psu_init.tcl`) → download the ELF to A53 core 0 → run,
3. prints the app's output live and waits for the final `Correct = ..., Score = ...` line,
4. saves it.

What a good run prints (numbers differ per design):

```
=== kNN on AUP-ZU3: 1024 iterations ===
Recommendations for movie with id 0 (Toy Story (1995)):
  0. Jurassic Park (1993), with distance of 10.712143
  ...
  9. E.T. the Extra-Terrestrial (1982), with distance of 12.399597
SW total: 1415530.2 us  (1382.35 us per call)
HW total: 366783.7 us  (358.19 us per call)
Speedup : 3.86x
Correct = 1024, Score = 1.000000
```

What to expect (HLS estimate of the kernel alone; the board's "HW per call" adds the
cache flush/invalidate and start/poll overhead, so it will be somewhat higher):

| Run | Kernel cycles (estimate) | Kernel time | PL clock | Timing slack (Vivado) |
|---|---|---|---|---|
| `q1_baseline`  | 572,498 | 5.7 ms  | 100 MHz | +5.31 ns |
| `q1_optimized` | 9,681   | 96.8 µs | 100 MHz | +4.52 ns |
| `q2_fixed`     | 9,556   | 95.6 µs | 100 MHz | +1.67 ns |
| `q4`           | 8,535   | 34.1 µs | 250 MHz | +0.41 ns |

The baseline will be **slower** than the ARM (speedup < 1); that is expected and is the
point of Q1B. The SW time grows smaller with -O1/-O2/-O3 while HW time stays about the
same (Q3).

`Correct = 1024` means the accelerator's 1024 distances all match the ARM's (all our
designs are exact, including the fixed-point ones). The recommendation list must be the
same for every run.

To run only some of them (e.g. to repeat one):

```powershell
powershell -ExecutionPolicy Bypass -File lab\Lab5\scripts\run_on_board.ps1 -Com COM5 -Runs q2_fixed_O0,q4_O0
```

Running each one 2-3 times is worth it if time allows: every run appends a row to the
summary, so you can report the average.

## 4. Where the results are saved

| File | Contents |
|---|---|
| `lab/Lab5/results/board/<run>.txt` | full UART output of that run (timestamped header) |
| `lab/Lab5/results/board/<run>.xsdb.log` | JTAG/xsdb log of that run (for troubleshooting) |
| `lab/Lab5/results/board_summary.csv` | one row per run: SW/HW total and per-call µs, speedup, correct |

Already there from the laptop (no board needed):

| File | Contents |
|---|---|
| `results/q1_designs.csv`, `results/dse/*.rpt` | Q1D: every directive combination, cycles + LUT/FF/DSP/BRAM, per-loop II |
| `results/q2_bits.csv`, `results/q2_bits/*.log` | Q2: INT_BITS/DEC_BITS sweep, C-sim errors + resources |
| `results/hw/<design>_csynth.rpt` | HLS synthesis report of each built design (Q1A, Q1C, Q2, Q4) |
| `results/hw/<design>_utilization.rpt`, `_timing.rpt` | Vivado post-implementation resources and timing |

When you're back, commit `lab/Lab5/results/` (ask Claude to do it).

**Converting cycles:** the app reports microseconds measured with the A53's global timer
(`XTime`, `COUNTS_PER_SECOND`). For Q1B "in how many cycles": HW cycles at the PL clock =
µs per call × 100 (100 MHz designs) or × 250 (Q4). Compare with the HLS estimate in
`results/hw/<design>_csynth.rpt`; the board number is higher because it also includes the
cache flush/invalidate of 128 KB + 4 KB and the AXI-Lite start/poll per call.

## 5. Fallback: Vitis IDE + PuTTY

Use this if the script cannot find the board or you want to do it the assignment's way.

1. Start **PuTTY**: *Session* → *Serial*, line `COM5`, speed `115200`.
   *Session → Logging* → *All session output*, log file name e.g.
   `C:\Users\zakja\dev\embedded_systems\lab\Lab5\results\board\q2_fixed_O0.txt`
   (change it per run). *Open*.
2. Start **Vitis Unified IDE 2026.2** → *File → Set Workspace* → `C:\l5\ws_<design>`
   (e.g. `C:\l5\ws_q2_fixed`). Each design has its own workspace with its platform
   (`<design>_platform`) and apps (`<design>_O<n>`), already built.
3. In *Vitis Components* select the app (e.g. `q2_fixed_O0`). In the *FLOW* panel click
   **Run** (it programs the bitstream of the app's platform, runs psu_init and starts the ELF).
4. Read the output in PuTTY; the log file has it. Close PuTTY before the next run (or
   change the log file name), then select the next app and Run (for another design,
   switch workspace first).
5. Add the numbers to `results/board_summary.csv` by hand.

Q3 by hand (if the O1-O3 apps were not prebuilt): select `q2_fixed_O0` →
*Settings → UserConfig.cmake → Optimization → Optimization Level* = `-O1` → Build → Run.
Repeat for -O2 and -O3. No new bitstream is needed.

## 6. Troubleshooting

| Symptom | Fix |
|---|---|
| `no targets found` / xsdb cannot connect | Board powered? USB cable is a data cable in the JTAG/UART port? BOOT switch on JTAG (power-cycle after changing it)? Device Manager must show the Digilent/FTDI device; if not, rerun the cable driver installer: `C:\AMDDesignTools\2026.2\data\xicom\cable_drivers\nt64\install_drivers_wrapper.bat` as admin. |
| Script says several COM ports | Give `-Com COMx`; try the other one if nothing prints. |
| Programs fine but no UART text | Wrong COM port, or the port is open in PuTTY/Vitis. |
| `Driver init failed at 0x...` | The ELF was built for a different bitstream: rebuild with `scripts/build_sw.py` for that design. |
| Output stops after "=== kNN ..." line for > 1 min | Accelerator not responding: power-cycle the board, rerun that run. Check `<run>.xsdb.log` for errors at `fpga -file`. |
| `Correct` below 1024 | Save it anyway and tell Claude; all designs are exact in C simulation. |
| PowerShell refuses to run the script | Use the `powershell -ExecutionPolicy Bypass -File ...` form exactly as above. |

## 7. Rebuilding something

Everything is scripted (Git Bash, from `lab/Lab5`):

```bash
bash scripts/run_dse.sh                 # Q1D: C synthesis of all dse/*.dir directive sets -> results/q1_designs.csv
bash scripts/run_q2_sweep.sh            # Q2: INT/DEC sweep -> results/q2_bits.csv
bash scripts/build_hw.sh q2_fixed       # HLS synth + package + Vivado bitstream + .xsa (~20-30 min)
C:/AMDDesignTools/2026.2/Vitis/bin/vitis.bat -s scripts/build_sw.py q2_fixed O0 O1 O2 O3   # platform + apps -> build/lab/q2_fixed/
```

C simulation of one design: `cd q2_fixed` then
`vitis-run --mode hls --csim --config hls_config.cfg --work_dir build`.
