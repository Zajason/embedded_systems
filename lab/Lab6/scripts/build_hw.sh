#!/usr/bin/env bash
# build_hw.sh <design> [pl0_mhz]
# HLS synthesis + package, then Vivado bitstream + .xsa for one design folder
# (ex1_baseline, ex1_optimized, ex2_bits4, ex2_bits10). Vivado works in C:/l6/<design>
# (short path: Windows' 260-character limit breaks IP generation under the repo).
# Output:
#   C:/l6/<design>/<design>.xsa          -> build/hw/<design>/   (for the Vitis platform)
#   build/pynq/<pynq name>.bit + .hwh     (for Exercise 2, PYNQ Jupyter on the board)
#   results/hw/<design>_{csynth,timing,utilization}.rpt
# Takes ~20-40 min per design.
set -eu
LAB6=$(cd "$(dirname "$0")/.." && pwd)
d=$1
mhz=${2:-$(awk -F= '/^clock=/{gsub(/ns/,"",$2); printf "%d", 1000/$2}' "$LAB6/$d/hls_config.cfg")}
bits=$(grep -o 'GAN_BITS=[0-9]*' "$LAB6/$d/hls_config.cfg" | head -1 | cut -d= -f2)
out="/c/l6/$d"; mkdir -p "$out" "$LAB6/results/hw" "$LAB6/build/hw/$d" "$LAB6/build/pynq"

echo "[$d] HLS synthesis + package (GAN_BITS=$bits, PL0 = $mhz MHz)"
bash "$LAB6/scripts/hls.sh" "$d" syn pkg
cp "$LAB6/$d/build/hls/hls/syn/report/csynth.rpt" "$LAB6/results/hw/${d}_csynth.rpt"

echo "[$d] Vivado bitstream"
ip=$(cygpath -m "$LAB6/$d/build/hls/hls/impl")
(cd "$out" && env -u SHELL cmd //c "C:\\AMDDesignTools\\2026.2\\Vivado\\bin\\vivado.bat -mode batch -nojournal -log vivado.log \
	-source $(cygpath -w "$LAB6/scripts/build_hw.tcl") -tclargs $d $ip $mhz $(cygpath -m "$out")" > vivado_stdout.txt 2>&1) || true
grep "RESULT\|ERROR" "$out/vivado.log" | grep -v "^#" || true
for f in timing utilization; do cp "$out/${d}_$f.rpt" "$LAB6/results/hw/" 2>/dev/null || true; done
cp "$out/$d.xsa" "$LAB6/build/hw/$d/"

# PYNQ needs the bitstream and the hardware handoff with the same base name
case $d in ex1_baseline) p=gan_baseline_b$bits ;; *) p=gan_b$bits ;; esac   # ex1_optimized -> gan_b8
cp "$out/v/p.runs/impl_1/design_1_wrapper.bit" "$LAB6/build/pynq/$p.bit"
cp "$out/v/p.gen/sources_1/bd/design_1/hw_handoff/design_1.hwh" "$LAB6/build/pynq/$p.hwh"
echo "[$d] done: build/hw/$d/$d.xsa, build/pynq/$p.bit + $p.hwh"
