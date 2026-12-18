# Lab 6: HLS acceleration of a GAN generator on the AUP-ZU3

The assignment is `Exercise6_HLS_GAN.pdf`. The course material (`HLS_Lab_6_Material/`, downloaded
from the course Google Drive link, not committed) holds the given code, weights and data.
**How to run everything in the lab: [LAB_GUIDE.md](LAB_GUIDE.md).**
**Report: [report/lab6_report.pdf](report/lab6_report.pdf)** ([LaTeX source](report/lab6_report.tex)).

## Where each question is answered

| Question | What | Where |
|---|---|---|
| 1A | Baseline estimate (100 MHz, no optimisation) | `ex1_baseline/` → `results/hw/ex1_baseline_csynth.rpt` |
| 1B | Baseline on the board, host -O2 | `build/lab/ex1_baseline/ex1_baseline_O2.elf` → `results/board/ex1_baseline_O2.txt` |
| 1C | Design-space exploration | `dse/*.dir` + `dse/network_dse.cpp` → `results/ex1_designs.csv`, `results/dse/*.rpt` |
| 1C | Optimized design on the board | `ex1_optimized/src/network.cpp` → `results/board/ex1_optimized_O2.txt` |
| 1D | Per-loop latency, Bind Op report | `results/hw/ex1_optimized_csynth.rpt`, `results/hw/ex1_optimized_bind_op.txt` |
| 1E | Host -O3 | `results/board/ex1_optimized_O3.txt` (and `ex1_baseline_O3.txt`) |
| 2A | Images idx 10-12, SW vs HW (8 bit) | `notebook/lab6_part2.ipynb` on PYNQ → `results/pynq/` |
| 2B | GAN_BITS = 4 and 10 | `ex2_bits4/`, `ex2_bits10/` (same source, other `GAN_BITS`) → `results/pynq/` |
| 2C | Max pixel error / PSNR, best bit width 3..10 | `results/ex2_bits.csv` (C simulation + synthesis for 3..10), `results/pynq/metrics.csv` |

## Folders

```
common/src/          given headers, unchanged: network.h (types, sizes, GAN_BITS), weight_definitions.h,
                     tanh_lut.h, tanh/tanh_<bits>.h
common/tb/           given testbench, unchanged: tb_network.cpp, sw_reference.h (float model + metrics),
                     software_weight_definitions.h
ex1_baseline/        given network.cpp (inner loops only labelled) + hls_config.cfg, GAN_BITS=8
ex1_optimized/       our optimized network.cpp + hls_config.cfg, GAN_BITS=8
ex2_bits4/, ex2_bits10/  only hls_config.cfg: ex1_optimized's source with -DGAN_BITS=4 / 10
dse/                 Exercise 1C directive sets (d00..d06) and their pragma-free source
notebook/            plot_output.ipynb (given) and lab6_part2.ipynb (ours: all bit widths in one run)
scripts/             the whole flow, see below
results/             reports, CSVs, board and PYNQ outputs
report/              the report: lab6_report.tex, the PDF, figures/
```

`hls_config.cfg` of every design: part `xczu3eg-sfvc784-2-e`, top `forward_propagation`, clock 10 ns,
`GAN_BITS` passed as a compiler flag (`syn.file_cflags`, `tb.file_cflags`), the testbench run on
all 1000 images, and the four lines the assignment asks for (`pipeline_loops=0`,
`throughput_driven=off`, `m_axi_max_widen_bitwidth=128`, `m_axi_alignment_byte_size=16`).

## Scripts

| Script | Does |
|---|---|
| `hls.sh <design> csim\|syn\|pkg` | Vitis HLS on a design (makes the config paths absolute in `<design>/build/`) |
| `csim.sh <network.cpp> <bits>` | C simulation with Vitis' own g++ (the Vitis csim makefile breaks on this PC, see LAB_GUIDE) |
| `run_dse.sh` | Exercise 1C: synthesises every `dse/*.dir`, writes `results/ex1_designs.csv` |
| `bits_sweep.sh` | Exercise 2C: C simulation + synthesis for GAN_BITS 3..10, writes `results/ex2_bits.csv` |
| `build_hw.sh <design>` | synthesis, package, Vivado block design + bitstream (`build_hw.tcl`), `.xsa`, PYNQ `.bit`/`.hwh` |
| `build_sw.py <design> O2 O3` | Vitis platform + one standalone app per -O level (run with `vitis -s`) |
| `build_all.sh` | `build_hw.sh` + `build_sw.py` for all four designs |
| `make_lab_bundle.sh` | collects the PYNQ files (bit/hwh, notebook, data, weights) into `build/pynq/` |
| `run_on_board.ps1` | in the lab: JTAG-programs and runs each app, saves the UART output |
| `run_board.tcl` | xsdb steps used by `run_on_board.ps1` |

## How the code works

**The network** (`forward_propagation`, one image per call): the input is the top half of a 28x28
MNIST digit (392 pixels in -1..1), the output the generated bottom half (392 pixels).
`dense 392->30 -> relu -> dense 30->50 -> relu -> dense 50->392 -> tanh`, 32,860 multiply-adds.
Everything is fixed point: `quantized_type = ap_fixed<BITS+2,2>` for inputs, weights and the
layer-1 products, `l_quantized_type = ap_fixed<BITS+9,9>` for sums and activations; tanh is a
2^(BITS+2)-entry look-up table over [-2, 2). `BITS` = `GAN_BITS` (default 8).
The IP reads `x` and writes `y` in DDR through one AXI master (`gmem`, on the PS's HP0 port);
start/done and the two 64-bit addresses are AXI-Lite registers (on HPM0).

**Baseline** (`ex1_baseline`): the given code. With `pipeline_loops=0` every loop runs sequentially,
one multiply-add every 2 cycles: 70,995 cycles (710 us at 100 MHz) per image.

**Optimized** (`ex1_optimized`), same arithmetic, so bit-identical output:
* `layer_1`: reads 4 input pixels per cycle straight from DDR (one 128-bit beat) and does their
  4 x 30 multiply-adds in the same cycle; `W1` split into 60 banks (complete on neurons, cyclic 2 on
  inputs) so the 120 weights arrive together.
* `layer_2`: one neuron per cycle (30 products and an adder tree).
* `layer_3`: four output pixels per cycle (4 x 50 products), four tanh look-ups (HLS builds the table
  as a multi-port ROM) and the write to DDR, one 128-bit beat per cycle, in the same pipeline;
  `W3` split into 100 banks.
* All loops pipelined with II=1: 101 + 50 + 101 cycles, **278 cycles (2.78 us) per image**, 255x
  fewer than the baseline. Both ends are limited by the AXI port (98 beats of 128 bit each way).
* Version history (kept for the report): v1 = separate read/write loops, layer_1 x2, layer_3 x2
  (679 cycles, = DSE point d04); v2 = loops fused, layer_1 x4 (376 cycles); v3 = layer_3 x4 (278).

**Host (Exercise 1)**: the given `sw/src/main.cpp`, unchanged, built as a standalone A53 app with
`xforward_propagation_hw.h` from the packaged IP. It runs 1000 images through the IP and through
the float model, prints time per image (timer ticks and us), speed-up, and the max pixel error /
PSNR of HW vs. float.

**PYNQ (Exercise 2)**: `lab6_part2.ipynb` loads each bitstream (`gan_b4`, `gan_b8`, `gan_b10`)
with `Overlay`, runs the 1000 images through the IP, computes the notebook's metrics against
numpy's float model, draws idx 10, 11, 12 and saves everything to `results_lab6.zip`.
