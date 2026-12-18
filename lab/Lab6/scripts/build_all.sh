#!/usr/bin/env bash
# build_all.sh [design ...]  -- everything the lab needs, per design:
#   1. HLS synthesis + package, Vivado bitstream + .xsa, PYNQ .bit/.hwh   (scripts/build_hw.sh)
#   2. Vitis platform + standalone apps at -O2 and -O3                    (scripts/build_sw.py)
# Default designs: ex1_baseline ex1_optimized ex2_bits4 ex2_bits10. About 30-45 min each.
# Then scripts/make_lab_bundle.sh collects the PYNQ files for Exercise 2.
set -eu
LAB6=$(cd "$(dirname "$0")/.." && pwd)
designs=("$@"); [ ${#designs[@]} -eq 0 ] && designs=(ex1_baseline ex1_optimized ex2_bits4 ex2_bits10)
for d in "${designs[@]}"; do
	echo "===== $d  $(date +%T)"
	bash "$LAB6/scripts/build_hw.sh" "$d"
	(cd "$LAB6" && env -u SHELL cmd //c "C:\\AMDDesignTools\\2026.2\\Vitis\\bin\\vitis.bat -s scripts\\build_sw.py $d O2 O3" > "$LAB6/build/hw/$d/vitis.log" 2>&1) || true
	grep "RESULT\|Error\|ERROR" "$LAB6/build/hw/$d/vitis.log" | head -10
	ls "$LAB6/build/lab/$d"
done
echo "===== all done $(date +%T)"
