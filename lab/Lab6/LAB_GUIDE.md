# Lab 6: running everything on the AUP-ZU3 and saving the results

Everything that does not need the board is already built on this laptop. The lab session has
two parts, with the board in two different boot modes:

| Part | Board boot mode | Tool | What runs | Time |
|---|---|---|---|---|
| **Exercise 1** (1B, 1C, 1E) | **JTAG** | one PowerShell command (xsdb + UART) | 6 standalone apps on the A53 | ~5 min |
| **Exercise 2** (2A, 2B, 2C) | **SD card** (PYNQ v3.1) | Jupyter Lab in the browser | one notebook, 3 bitstreams | ~10 min |

Do Exercise 1 first (JTAG), then switch the board to SD boot for Exercise 2.

## 0. What the runs are

**Exercise 1** (standalone apps, prebuilt in `lab/Lab6/build/lab/<design>/`: `design.bit`,
`psu_init.tcl`, one `.elf` per run). Each app pushes the same 1000 images through the HLS IP and
through the float model on the A53, and prints time per image, speed-up and HW-vs-float quality.

| Run | Bitstream | Host `-O` | Answers |
|---|---|---|---|
| `ex1_baseline_O2`  | given code, no optimisation, 8 bit | -O2 | 1B |
| `ex1_optimized_O2` | our optimized code, 8 bit          | -O2 | 1C |
| `ex1_optimized_O3` | same bitstream                      | -O3 | 1E |
| `ex1_baseline_O3`  | same bitstream as `ex1_baseline_O2` | -O3 | 1E (extra) |
| `ex2_bits4_O2`     | optimized code, GAN_BITS=4          | -O2 | 2B/2C (extra: quality and speed over JTAG too) |
| `ex2_bits10_O2`    | optimized code, GAN_BITS=10         | -O2 | 2B/2C (extra) |

**Exercise 2** (PYNQ, files in `lab/Lab6/build/pynq/`, zipped as `lab/Lab6/build/lab6_pynq.zip`):

| File | What |
|---|---|
| `gan_b4.bit` + `gan_b4.hwh`   | optimized design, GAN_BITS=4 |
| `gan_b8.bit` + `gan_b8.hwh`   | optimized design, GAN_BITS=8 (same as `ex1_optimized`) |
| `gan_b10.bit` + `gan_b10.hwh` | optimized design, GAN_BITS=10 |
| `gan_baseline_b8.bit` + `.hwh` | the baseline (only if you want to see it in PYNQ too) |
| `lab6_part2.ipynb` | our notebook: runs all three bitstreams, saves metrics + figures |
| `plot_output.ipynb` | the course notebook (one bitstream at a time, as in the assignment) |
| `data.txt`, `weights_sw.npz` | input images and float weights (both needed by the notebooks) |

## 1. Before leaving home (5 min)

1. Check the prebuilt files exist. In PowerShell, in the repo root:
   ```powershell
   Get-ChildItem lab\Lab6\build\lab, lab\Lab6\build\pynq -Recurse -File | Select-Object FullName, Length
   ```
   `build\lab` must have 4 folders (`ex1_baseline`, `ex1_optimized`, `ex2_bits4`, `ex2_bits10`), each
   with `design.bit`, `psu_init.tcl` and `<design>_O2.elf` + `<design>_O3.elf`.
   `build\pynq` must have the 4 `.bit`/`.hwh` pairs, the two notebooks, `data.txt` and `weights_sw.npz`.
   If something is missing, rebuild it ([section 8](#8-rebuilding-something)).
2. Bring: laptop + charger, a **micro-USB data cable** (JTAG/UART) and a **USB-C cable**
   (for PYNQ, the port labelled *USB 3.0 DRP I*). The lab has the board, power supply and SD card.

## 2. Exercise 1: board setup (JTAG)

1. Power **off**. Set the **BOOT mode switch to JTAG** (the switch circled in red in the
   assignment's photo on page 2; the labels printed next to it say which position is JTAG and SD).
2. Connect the micro-USB cable from the board's **JTAG/UART** port to the laptop.
3. Power **on**. Find the COM port: *Device Manager → Ports (COM & LPT)*, or
   ```powershell
   [System.IO.Ports.SerialPort]::GetPortNames()
   ```
   In Lab 5 it was **COM4**. With two ports the UART is usually the higher number.
4. Close anything else holding the COM port (PuTTY, Vitis serial monitor).

## 3. Exercise 1: run everything (one command)

From the repository root (`C:\Users\zakja\dev\embedded_systems`):

```powershell
powershell -ExecutionPolicy Bypass -File lab\Lab6\scripts\run_on_board.ps1 -Com COM4
```

For each run it opens the UART at 115200 baud, programs the board over JTAG with xsdb
(reset → bitstream → `psu_init` → ELF on A53 core 0 → run), shows the output live, waits for the
final `Done.` and saves it. A good run looks like this (numbers differ per run):

```
=== GAN generator: HLS IP vs Cortex-A53 (standalone) ===
IP base address : 0xa0000000
Images          : 1000
Timer           : 33333328 ticks/s
Starting hardware calculations...
...
Hardware time / image :      ...  ticks  (    ... us)
Software time / image :      ...  ticks  (    ... us)
Speed-Up              :      ...
Quality over all 1000 images (generated half):
  Max pixel error : 57
  PSNR            : 38.17 dB
  idx 10 : max error ..., PSNR ... dB
  ...
Done.
```

What to expect (see [section 7](#7-expected-numbers) for the full table):
* `ex1_baseline_O2`: HW **slower** than the ARM (speed-up < 1). That is the point of 1B.
* `ex1_optimized_O2`: HW about 100x faster than the baseline, several times faster than the ARM.
* `-O3`: SW time drops, HW time stays the same.
* Quality lines: **8 bit must give Max pixel error 57, PSNR 38.17 dB** for both the baseline and
  the optimized design (the C simulation gives exactly these; the hardware is bit-exact).
  4 bit: 255 / 12.76 dB. 10 bit: 10 / 50.37 dB.

To run only some (e.g. to repeat one):

```powershell
powershell -ExecutionPolicy Bypass -File lab\Lab6\scripts\run_on_board.ps1 -Com COM4 -Runs ex1_optimized_O2,ex1_optimized_O3
```

Running the whole list twice is worth it if time allows (each run appends a summary row).

## 4. Exercise 2: PYNQ (SD boot)

1. Power **off**. Set the **BOOT switch to SD** (the SD card with PYNQ v3.1 stays in the slot).
2. Connect the USB-C cable to the port labelled **USB 3.0 DRP I** (blue circle in the assignment's photo).
   The micro-USB cable can stay connected.
3. Power **on** and wait for the **DONE** LED. The board appears as a USB drive with a file
   `delete for <OS>.txt`. If it says `delete for windows.txt`: **delete that file**, then press the
   reset push button next to the DONE LED and wait for DONE again. (If it already names Windows from
   an earlier session, the network is already set up for Windows; skip the reset.)
4. Open **http://192.168.3.1:9090** in a browser (password, if asked: `xilinx`). Jupyter Lab opens.
5. In the file browser, right click → **New Folder**, name it `lab6`, open it.
6. Upload the files: drag `lab\Lab6\build\lab6_pynq.zip` onto the file list, then
   *File → New → Terminal* and run:
   ```bash
   cd ~/lab6 && unzip -o lab6_pynq.zip && ls
   ```
   (Jupyter's home may be `/home/xilinx/jupyter_notebooks`; use `cd` to the folder you created.)
   Or drag the files from `lab\Lab6\build\pynq\` in directly (data.txt is 29 MB, takes a few seconds).
   The `.bit` and `.hwh` of a design **must have the same name** and be in the same folder as the notebook.
7. Open **`lab6_part2.ipynb`** and run all cells (*Run → Run All Cells*). It:
   * loads each of `gan_b4`, `gan_b8`, `gan_b10` with `Overlay(...)` (`PL.reset()` first),
   * runs the 1000 images through the IP, computes the course notebook's metrics against the float model
     (max error, mean error, PSNR for idx 10, 11, 12 and over all images),
   * draws idx 10, 11, 12 (input, SW, HW) per design, a SW-vs-all-designs comparison and a 16-image gallery,
   * saves everything in `results_lab6/` and zips it as `results_lab6.zip`.
   It takes about a minute per design.
8. **Download** `results_lab6.zip` (right click → Download) and also *File → Download* the executed
   notebook (`lab6_part2.ipynb`, with its outputs). Save both into `lab\Lab6\results\pynq\` and unzip
   the zip there.
9. For the assignment's own flow (2A asks for it): open `plot_output.ipynb`, set the bitstream
   name in `Overlay("gan_b8.bit")`, run all cells, take a screenshot of the idx 10 figure; repeat with
   `idx = 11` and `12`. Then change it to `gan_b4.bit`, `gan_b10.bit` and repeat (the screenshots
   are a backup; `lab6_part2.ipynb` already saves the same figures as PNG).
10. Shut down cleanly: in the Jupyter terminal `sudo shutdown -h now` (password `xilinx`), wait ~20 s,
    then power off.

Expected (`metrics.csv`, row `all_generated` = generated half only, same as the JTAG app):
8 bit 57 / 38.17 dB, 4 bit 255 / 12.76 dB, 10 bit 10 / 50.37 dB. The idx rows and `all_full` use the
full 28x28 image like the course notebook: same max error, PSNR ~3 dB higher (half the pixels are the
identical input half).

## 5. Where the results are saved

| File | Contents |
|---|---|
| `lab/Lab6/results/board/<run>.txt` | full UART output of that run |
| `lab/Lab6/results/board/<run>.xsdb.log` | xsdb log of that run (troubleshooting; not committed) |
| `lab/Lab6/results/board_summary.csv` | one row per run: HW/SW ticks and µs per image, speed-up, max error, PSNR |
| `lab/Lab6/results/pynq/` | `results_lab6.zip` unzipped (metrics.csv, PNGs, npy) + executed notebook |

Already there from the laptop (no board needed):

| File | Contents |
|---|---|
| `results/hw/<design>_csynth.rpt` | HLS synthesis report (1A, 1D: per-loop latency, Bind Op Report) |
| `results/hw/<design>_{timing,utilization}.rpt` | Vivado post-implementation timing / utilisation |
| `results/ex1_designs.csv`, `results/dse/*.rpt` | 1C design-space exploration |
| `results/hw/ex1_optimized_bind_op.txt` | 1D Bind Op Report summary (operations, instances, DSPs) |
| `results/ex2_bits.csv`, `results/ex2_bits/` | 2C: quality (C simulation, 1000 images) and resources for GAN_BITS 3..10 |

## 6. When you are back

Send me (Claude) "results are saved" and I will check them, commit and push, and write the report.
Or commit yourself:

```powershell
git add lab/Lab6/results; git commit -m "Lab 6: board and PYNQ results"; git push
```

## 7. Expected numbers

HLS estimate of the kernel alone (100 MHz). The board's "Hardware time / image" adds the host's
cache flush/invalidate, register writes and polling, a few µs per image, so it will be somewhat higher.
The timer runs at 33.33 MHz (it printed 33333328 ticks/s): 1 tick = 3 PL cycles at 100 MHz.

| Design | Kernel cycles | Kernel time | Vivado slack | LUT | FF | BRAM tiles | DSP | Quality vs float (max error / PSNR) |
|---|---|---|---|---|---|---|---|---|
| `ex1_baseline`  | 70,995 | 710 µs  | +4.67 ns | 8,323  | 4,607 | 2.5  | 3   | 57 / 38.17 dB |
| `ex1_optimized` | 278    | 2.78 µs | +2.08 ns | 14,207 | 6,425 | 33.5 | 350 | 57 / 38.17 dB |
| `ex2_bits4`     | 279    | 2.79 µs | +3.96 ns | 22,599 | 7,613 | 48   | 78  | 255 / 12.76 dB |
| `ex2_bits10`    | 278    | 2.78 µs | +2.57 ns | 16,566 | 7,151 | 35.5 | 350 | 10 / 50.37 dB |

(LUT/FF/BRAM/DSP: Vivado post-implementation, whole block design.)

* Baseline vs optimized: 255x fewer cycles. The baseline is expected to lose to the A53 at -O2.
* Optimized vs ARM: the float model does 32,860 multiply-adds per image; expect the HW to win at -O2
  and, by a smaller margin, at -O3 (1E).
* The quality lines depend only on GAN_BITS, not on the -O level or the optimisation: C simulation,
  the JTAG app and the PYNQ notebook must all give the numbers above (`results/pynq_expected_metrics.csv`
  has the notebook's per-idx values: e.g. 8 bit idx 10 -> max 16, PSNR 42.68 dB).

GAN_BITS sweep (C simulation, 1000 images; `results/ex2_bits.csv`):

| GAN_BITS | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 |
|---|---|---|---|---|---|---|---|---|
| tanh LUT entries | 32 | 64 | 128 | 256 | 512 | 1024 | 2048 | 4096 |
| max pixel error | 255 | 255 | 255 | 239 | 137 | 57 | 20 | 10 |
| PSNR (dB) | 11.55 | 12.76 | 18.65 | 22.33 | 30.13 | 38.17 | 46.64 | 50.37 |

## 8. Rebuilding something

All from Git Bash in `lab/Lab6`:

```bash
bash scripts/build_all.sh ex1_optimized       # HLS + Vivado + Vitis apps (O2, O3) for one design, ~40 min
bash scripts/make_lab_bundle.sh               # re-collect build/pynq + build/lab6_pynq.zip
bash scripts/csim.sh ex1_optimized/src/network.cpp 8   # C simulation (1000 images), ~1 min
bash scripts/run_dse.sh                       # 1C exploration (synthesis only)
bash scripts/bits_sweep.sh                    # 2C sweep GAN_BITS 3..10
```

Notes:
* Vivado projects live in `C:\l6\<design>` and Vitis workspaces in `C:\l6\ws_<design>` (short paths:
  Windows' 260-character limit breaks Vivado's IP generation under the repo path).
* `vitis-run --csim` fails on this laptop because a stray file `C:\dev\null` exists (the HLS makefile
  includes `/dev/null`). Deleting `C:\dev\null` fixes it; `scripts/csim.sh` works either way.

## 9. Troubleshooting

* **No UART output, xsdb log fine**: wrong COM port; try the other one.
* **`ERROR: timeout waiting for ap_done`**: bitstream not loaded (check the xsdb log for `fpga -file`
  errors) or the board was not reset; power-cycle and run again.
* **xsdb: no targets**: BOOT switch not on JTAG, or the micro-USB cable is charge-only.
* **PYNQ page does not open**: wait for DONE; check the USB-C is in *USB 3.0 DRP I*; the board's
  network adapter must appear in Windows (*Network Connections*, "Remote NDIS"); try http://192.168.3.1:9090/lab.
* **`Overlay(...)` error about the .hwh**: the `.bit` and `.hwh` names differ, or the `.hwh` is missing.
* **`AttributeError: forward_propagation_0`**: the overlay loaded a different design; check the name in `Overlay()`.
