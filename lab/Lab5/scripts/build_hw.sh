#!/usr/bin/env bash
# build_hw.sh <design> [pl0_mhz]
# HLS package + Vivado bitstream + .xsa for one design folder (q1_baseline, q1_optimized,
# q2_fixed, q4). Vivado works in C:/l5/<design> (short path: Windows' 260-character
# limit breaks IP generation under the repo). Output: C:/l5/<design>/<design>.xsa (also
# copied to build/hw/<design>/) and timing/utilisation reports in results/hw/.
# Takes ~20-30 min per design.
set -eu
LAB5=$(cd "$(dirname "$0")/.." && pwd)
d=$1
mhz=${2:-$(awk -F= '/^clock=/{gsub(/ns/,"",$2); printf "%d", 1000/$2}' "$LAB5/$d/hls_config.cfg")}
out="/c/l5/$d"; mkdir -p "$out" "$LAB5/results/hw" "$LAB5/build/hw/$d"   # short path: Windows 260-char limit

echo "[$d] HLS package (PL0 = $mhz MHz)"
# Fresh work dir: after a csim/package run in the same dir, HLS was seen to ignore
# syn.compile.pipeline_loops=0 and auto-pipeline the baseline.
rm -rf "$LAB5/$d/build"
(cd "$LAB5/$d" && cmd //c "C:\\AMDDesignTools\\2026.2\\Vitis\\bin\\v++.bat -c --mode hls --config hls_config.cfg --work_dir build" > syn.log 2>&1)
(cd "$LAB5/$d" && cmd //c "C:\\AMDDesignTools\\2026.2\\Vitis\\bin\\vitis-run.bat --mode hls --package --config hls_config.cfg --work_dir build" > pkg.log 2>&1)
cp "$LAB5/$d/build/hls/syn/report/csynth.rpt" "$LAB5/results/hw/${d}_csynth.rpt"

echo "[$d] Vivado bitstream"
ip=$(cygpath -m "$LAB5/$d/build/hls/impl")
(cd "$out" && cmd //c "C:\\AMDDesignTools\\2026.2\\Vivado\\bin\\vivado.bat -mode batch -nojournal -log vivado.log \
	-source $(cygpath -w "$LAB5/scripts/build_hw.tcl") -tclargs $d $ip $mhz $(cygpath -m "$out")" > /dev/null 2>&1) || true
grep "RESULT\|ERROR" "$out/vivado.log" | grep -v "^#" || true
for f in timing utilization; do cp "$out/${d}_$f.rpt" "$LAB5/results/hw/" 2>/dev/null || true; done
cp "$out/$d.xsa" "$LAB5/build/hw/$d/"
