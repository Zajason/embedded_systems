# Lab 5: High-Level Synthesis of a KNN movie recommender on the AUP-ZU3

Assignment: [NewExercise5_HLS.pdf](NewExercise5_HLS.pdf). Tool install: [Vitis_Unified_IDE_Introduction.pdf](Vitis_Unified_IDE_Introduction.pdf).
**Report: [report/lab5_report.pdf](report/lab5_report.pdf).** Setup steps and work plan: [CLAUDE.md](CLAUDE.md). **Running it in the lab: [LAB_GUIDE.md](LAB_GUIDE.md).**

`calcDistancesHW` (Euclidean distances between MovieLens rating vectors) is synthesized with Vitis HLS
2026.2 into a PL accelerator on the xczu3eg, and run bare-metal on the A53 against the software version.

```
lab/Lab5/
├── q1_baseline/     Q1A/Q1B: course code, no directives        src/ (hand-in files), tb/, hls_config.cfg
├── q1_optimized/    Q1C: same code + HLS pragmas (II=1)
├── q2_fixed/        Q2: ap_ufixed<12,10> datapath + Q1C pragmas
├── q4/              Q4: streaming fixed-point kernel at 250 MHz
├── dse/             Q1D: one directive set per design point (applied to q1_baseline/src)
├── host/            ARM application (course main.cpp, unchanged) used for every design
├── scripts/         build + run automation (see LAB_GUIDE.md section 7)
├── results/         synthesis/implementation reports, CSVs, board UART output
├── build/           generated (git-ignored); Vivado/Vitis work in C:\l5 (short paths)
└── report/          final report lab5_report.pdf and its LaTeX source lab5_report.tex
```

## Where each question is answered in the code

| Question | Code | Evidence |
|---|---|---|
| Q1A estimate, no optimisation | `q1_baseline/src/calcDist.cpp` (course 01 code, inner loops labelled) | `results/hw/q1_baseline_csynth.rpt`, `results/dse/d00_baseline.rpt` |
| Q1B board run | same, bitstream at 100 MHz | `results/board/q1_baseline_O0.txt` |
| Q1C directives | `q1_optimized/src/calcDist.cpp` (pragmas, = `dse/d08_ii1_load4_write4.dir`) | `results/hw/q1_optimized_csynth.rpt`, `results/board/q1_optimized_O0.txt` |
| Q1D Pareto | `dse/d00..d08*.dir`, run by `scripts/run_dse.sh` | `results/q1_designs.csv` |
| Q2 fixed point | `q2_fixed/src/calcDist.h` (`INT_BITS 10`, `DEC_BITS 2`), `q2_fixed/src/calcDist.cpp` | `results/q2_bits.csv`, `results/board/q2_fixed_O0.txt` |
| Q3 host -O levels | `scripts/build_sw.py` builds `q2_fixed_O0..O3` (+ q4) | `results/board/q2_fixed_O[1-3].txt` |
| Q4 faster another way | `q4/src/calcDist.cpp` + `clock=4ns` in `q4/hls_config.cfg` | `results/hw/q4_*`, `results/board/q4_O0.txt` |

## How the code works

**Host (`host/main.cpp`, runs on the A53).** Copies the 1024×32 rating matrix into a
64-byte-aligned buffer, then times 1024 calls of the software `calcDistances` and 1024
calls of `calcDistancesHW`. The HW version flushes the input from the data cache to DDR,
writes the two buffer addresses into the accelerator's AXI-Lite registers, starts it,
polls `IsDone`, and invalidates the output range so the CPU sees the PL's writes. It then
prints the 10 nearest movies to movie 0, SW/HW time, speedup and how many of the 1024
distances agree within 0.001.

**Kernel (`calcDistancesHW`, in the PL).** Two AXI4 masters (`data_hw`, `dists_hw`,
both in bundle `gmem` → one 128-bit port to the PS's HP0) read/write DDR; an AXI-Lite
slave holds the addresses and start/done. For every movie i it computes
`sqrt(Σ_j (data[i][j] − data[0][j])²)` over the 32 users.

* **Baseline**: copy all 32768 floats into a 1 Mbit BRAM buffer one by one, copy row 0,
  then a doubly nested loop with one float subtract/multiply/add at a time, then write
  1024 distances back. Nothing is pipelined: ~572k cycles (5.7 ms) estimated;
  `COMPUTE_DISTS` takes 436k of them.
* **Q1C** (pragmas): `ARRAY_PARTITION complete dim=2` splits the buffer into 32 column
  banks so a whole row is readable in one cycle; `PIPELINE II=1` on `COMPUTE_DISTS`
  unrolls the user loop into 32 subtract/multiply units and an adder chain, one movie per
  cycle (pipelining the *inner* loop instead stalls on the float accumulation:
  `d01_pipe_inner` needs II=1 at a −18.9 ns slack, i.e. it cannot run at 100 MHz);
  `UNROLL factor=4` on the load/write loops uses all 128 bits of each AXI beat. ~9.7k
  cycles; the 8192-cycle load is now the bottleneck.
* **Q2**: same structure with `DTYPE1 = ap_ufixed<12,10>`: ratings (multiples of 0.5),
  their |differences|, squares (multiples of 0.25) and sums (≤ 800) are all exact in 10
  integer + 2 fractional bits, so results are bit-identical. DSPs drop 224 → 32, FFs
  27.6k → 3.7k, BRAM 76 → 44, same cycles (the load still dominates).
* **Q4**: no buffer at all. Row 0 is read first; then every cycle one 128-bit beat
  (4 ratings) goes straight into 4 fixed-point |diff|² units and the running sum of the
  current movie; every 8th beat finishes a movie (`sqrt`). Load and compute overlap
  (~8.5k cycles), BRAM 44 → 12, and the short fixed-point paths let it run at 250 MHz
  (HLS estimate Fmax 342 MHz): ~34 µs per call versus ~96 µs for Q2.

## Results on the board

Time per call of `calcDistancesHW`, mean of 1024 calls; every run gives all 1024 distances
correct (`results/board_summary.csv`, UART logs in `results/board/`).

| Design | PL clock | HW (µs) | SW -O0 (µs) | Speedup | DSP / LUT (implemented) |
|---|---:|---:|---:|---:|---|
| Q1A/B baseline | 100 MHz | 5490.50 | 1382.31 | 0.25× | 5 / 3,587 |
| Q1C pragmas, II=1 | 100 MHz | 108.47 | 1382.31 | 12.74× | 224 / 17,343 |
| Q2 `ap_ufixed<12,10>` | 100 MHz | 107.19 | 1382.35 | 12.90× | 63 / 6,715 |
| Q4 streaming | 250 MHz | 46.01 | 1382.33 | 30.05× | 7 / 5,220 |

Q3, host compiled with -O1/-O2/-O3: SW 407.61 / 213.97 / 137.45 µs, so the speedup is
3.81× / 2.00× / 1.28× for Q2 and 8.87× / 4.66× / 2.99× for Q4.

**Status:** done. Final report: [report/lab5_report.pdf](report/lab5_report.pdf).
