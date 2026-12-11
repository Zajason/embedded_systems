#!/usr/bin/env bash
# run_q2_sweep.sh -- Q2 evidence: C simulation + C synthesis of q2_fixed for several
# (INT_BITS, DEC_BITS) pairs. Shows that <10,2> is the smallest exact type:
# fewer fractional bits round the .25 of the squares, fewer integer bits overflow.
# Output: results/q2_bits.csv (+ csim logs in results/q2_bits/)
set -u
LAB5=$(cd "$(dirname "$0")/.." && pwd)
OUT="$LAB5/results/q2_bits"; mkdir -p "$OUT"
pairs="16,8 12,4 10,2 10,1 9,2 8,1"

run_one() {
	ib=${1%,*}; db=${1#*,}; tag="i${ib}_d${db}"; w="$LAB5/build/q2_bits/$tag"
	rm -rf "$w"; mkdir -p "$w/src" "$w/tb"
	cp "$LAB5/q2_fixed/src/calcDist.cpp" "$LAB5/q2_fixed/src/dataset.h" "$w/src/"
	cp "$LAB5/q2_fixed/tb/tb_calcDist.cpp" "$w/tb/"
	sed -e "s/^#define INT_BITS .*/#define INT_BITS $ib/" -e "s/^#define DEC_BITS .*/#define DEC_BITS $db/" \
		"$LAB5/q2_fixed/src/calcDist.h" > "$w/src/calcDist.h"
	cp "$LAB5/q2_fixed/hls_config.cfg" "$w/"
	(cd "$w" && cmd //c "C:\\AMDDesignTools\\2026.2\\Vitis\\bin\\vitis-run.bat --mode hls --csim --config hls_config.cfg --work_dir comp" > csim.log 2>&1
	          cmd //c "C:\\AMDDesignTools\\2026.2\\Vitis\\bin\\v++.bat -c --mode hls --config hls_config.cfg --work_dir comp" > syn.log 2>&1)
	cp "$w/csim.log" "$OUT/$tag.csim.log"
	line=$(grep -h "Correct =" "$w/csim.log" | head -1)
	correct=$(echo "$line" | sed -n 's/.*Correct = \([0-9]*\).*/\1/p')
	maxerr=$(echo "$line" | sed -n 's/.*MaxAbsError = \([^ ]*\).*/\1/p')
	syn=$(bash "$LAB5/scripts/parse_rpt.sh" "$tag" "$w/comp/hls/syn/report/csynth.rpt" | cut -d, -f2-9)
	echo "$ib,$db,${correct:-?},${maxerr:-?},$syn" > "$w/row.csv"
}

for p in $pairs; do run_one "$p" & while [ "$(jobs -rp | wc -l)" -ge 3 ]; do wait -n; done; done
wait
csv="$LAB5/results/q2_bits.csv"
echo "INT_BITS,DEC_BITS,correct_of_1024,max_abs_error,latency_cycles,latency_us,timing_issue,slack_ns,BRAM_18K,DSP,FF,LUT" > "$csv"
for p in $pairs; do cat "$LAB5/build/q2_bits/i${p%,*}_d${p#*,}/row.csv"; done >> "$csv"
column -s, -t < "$csv"
