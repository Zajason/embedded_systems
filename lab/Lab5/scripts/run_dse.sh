#!/usr/bin/env bash
# run_dse.sh [design ...]  -- Q1D design-space exploration (C synthesis only).
# Each dse/<design>.dir holds HLS directives (syn.directive.*). They are applied to the
# baseline source q1_baseline/src/calcDist.cpp, so every point has identical C code and
# differs only in directives. Results: results/q1_designs.csv + results/dse/<design>.rpt
set -u
LAB5=$(cd "$(dirname "$0")/.." && pwd)
VPP="C:\\AMDDesignTools\\2026.2\\Vitis\\bin\\v++.bat"
SRC=$(cygpath -m "$LAB5/q1_baseline")
OUT="$LAB5/results/dse"; mkdir -p "$OUT"
BUILD="$LAB5/build/dse"; mkdir -p "$BUILD"

designs=("$@")
[ ${#designs[@]} -eq 0 ] && designs=($(cd "$LAB5/dse" && ls *.dir | sed 's/\.dir$//'))

run_one() {
	d=$1; w="$BUILD/$d"; mkdir -p "$w"
	{
		sed -e "s#^syn.file=src/#syn.file=$SRC/src/#" -e "s#^tb.file=\(src\|tb\)/#tb.file=$SRC/\1/#" \
			"$LAB5/q1_baseline/hls_config.cfg"
		grep -v '^#' "$LAB5/dse/$d.dir"
	} > "$w/hls_config.cfg"
	(cd "$w" && cmd //c "$VPP -c --mode hls --config hls_config.cfg --work_dir comp" > syn.log 2>&1)
	rpt="$w/comp/hls/syn/report/csynth.rpt"
	if [ -f "$rpt" ]; then cp "$rpt" "$OUT/$d.rpt"; echo "done  $d"; else echo "FAIL  $d (see $w/syn.log)"; fi
}

for d in "${designs[@]}"; do run_one "$d" &
	while [ "$(jobs -rp | wc -l)" -ge 3 ]; do wait -n; done
done
wait

csv="$LAB5/results/q1_designs.csv"
echo "design,latency_cycles,latency_us,timing_issue,slack_ns,BRAM_18K,DSP,FF,LUT,loops" > "$csv"
for d in $(cd "$LAB5/dse" && ls *.dir | sed 's/\.dir$//'); do
	[ -f "$OUT/$d.rpt" ] && bash "$LAB5/scripts/parse_rpt.sh" "$d" "$OUT/$d.rpt" >> "$csv"
done
column -s, -t < "$csv" | cut -c1-200
