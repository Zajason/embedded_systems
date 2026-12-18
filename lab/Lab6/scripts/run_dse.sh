#!/usr/bin/env bash
# run_dse.sh [design ...]  -- Exercise 1C design-space exploration (C synthesis only).
# Every point uses the same C code, dse/network_dse.cpp: the first optimized version with its PIPELINE /
# UNROLL / ARRAY_PARTITION pragmas stripped (INTERFACE pragmas kept). The directives of
# dse/<design>.dir (syn.directive.* lines) are added to the HLS config instead, so the points
# differ only in directives. Results: results/ex1_designs.csv + results/dse/<design>.rpt
set -u
LAB6=$(cd "$(dirname "$0")/.." && pwd)
VPP="C:\\AMDDesignTools\\2026.2\\Vitis\\bin\\v++.bat"
OUT="$LAB6/results/dse"; BUILD="$LAB6/build/dse"; mkdir -p "$OUT" "$BUILD/src"
cp "$LAB6/dse/network_dse.cpp" "$BUILD/src/network.cpp"
SRC=$(cygpath -m "$BUILD/src/network.cpp"); A=$(cygpath -m "$LAB6")

designs=("$@")
[ ${#designs[@]} -eq 0 ] && designs=($(cd "$LAB6/dse" && ls *.dir | sed 's/\.dir$//'))

run_one() {
	d=$1; w="$BUILD/$d"; rm -rf "$w"; mkdir -p "$w"
	{
		sed -e "s#\(=\|,\|-I\)\.\./#\1$A/#g" -e "s#\(=\|,\)src/network.cpp#\1$SRC#g" "$LAB6/ex1_optimized/hls_config.cfg"
		grep -v '^#' "$LAB6/dse/$d.dir"
	} > "$w/hls_config.cfg"
	(cd "$w" && env -u SHELL cmd //c "$VPP -c --mode hls --config hls_config.cfg --work_dir comp" > syn.log 2>&1)
	rpt="$w/comp/hls/syn/report/csynth.rpt"
	if [ -f "$rpt" ]; then cp "$rpt" "$OUT/$d.rpt"; echo "done  $d"; else echo "FAIL  $d (see $w/syn.log)"; fi
}

for d in "${designs[@]}"; do run_one "$d" &
	while [ "$(jobs -rp | wc -l)" -ge ${DSE_JOBS:-3} ]; do wait -n; done
done
wait

csv="$LAB6/results/ex1_designs.csv"
echo "design,latency_cycles,latency_us,timing_issue,slack_ns,BRAM_18K,DSP,FF,LUT,loops" > "$csv"
for d in $(cd "$LAB6/dse" && ls *.dir | sed 's/\.dir$//'); do
	[ -f "$OUT/$d.rpt" ] && bash "$LAB6/scripts/parse_rpt.sh" "$d" "$OUT/$d.rpt" >> "$csv"
done
column -s, -t < "$csv" | cut -c1-200
