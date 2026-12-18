#!/usr/bin/env bash
# bits_sweep.sh [bits ...]   (default 3 4 5 6 7 8 9 10) -- Exercise 2B/2C before the lab.
# For each GAN_BITS value, with the optimized source (ex1_optimized/src/network.cpp):
#   - C simulation on all 1000 images (scripts/csim.sh): max pixel error, MSE, PSNR of the
#     generated half vs. the float model -- the same numbers the board gives, since the
#     fixed-point hardware is bit-exact with its C model
#   - C synthesis: latency and resources
# Results: results/ex2_bits.csv, results/ex2_bits/b<N>_csynth.rpt, build/csim/bits_b<N>/tb_output.txt
set -u
LAB6=$(cd "$(dirname "$0")/.." && pwd)
VPP="C:\\AMDDesignTools\\2026.2\\Vitis\\bin\\v++.bat"
A=$(cygpath -m "$LAB6"); SRC=$(cygpath -m "$LAB6/ex1_optimized/src/network.cpp")
bits=("$@"); [ ${#bits[@]} -eq 0 ] && bits=(3 4 5 6 7 8 9 10)
mkdir -p "$LAB6/results/ex2_bits"

syn_one() {
	b=$1; w="$LAB6/build/bits/b$b"; rm -rf "$w"; mkdir -p "$w"
	sed -e "s#\(=\|,\|-I\)\.\./#\1$A/#g" -e "s#\(=\|,\)src/network.cpp#\1$SRC#g" -e "s/GAN_BITS=8/GAN_BITS=$b/g" \
		"$LAB6/ex1_optimized/hls_config.cfg" > "$w/hls_config.cfg"
	(cd "$w" && env -u SHELL cmd //c "$VPP -c --mode hls --config hls_config.cfg --work_dir comp" > syn.log 2>&1)
	cp "$w/comp/hls/syn/report/csynth.rpt" "$LAB6/results/ex2_bits/b${b}_csynth.rpt" 2>/dev/null && echo "syn done b$b" || echo "syn FAIL b$b"
}
for b in "${bits[@]}"; do syn_one $b &
	while [ "$(jobs -rp | wc -l)" -ge ${SWEEP_JOBS:-2} ]; do wait -n; done
done
for b in "${bits[@]}"; do CSIM_TAG=bits_b$b bash "$LAB6/scripts/csim.sh" "$LAB6/ex1_optimized/src/network.cpp" $b > "$LAB6/results/ex2_bits/b${b}_csim.txt" 2>&1; echo "csim done b$b"; done
wait

csv="$LAB6/results/ex2_bits.csv"
echo "bits,lut_entries,max_pixel_error,mse,psnr_db,latency_cycles,latency_us,BRAM_18K,DSP,FF,LUT" > "$csv"
for b in 3 4 5 6 7 8 9 10; do
	c="$LAB6/results/ex2_bits/b${b}_csim.txt"; r="$LAB6/results/ex2_bits/b${b}_csynth.rpt"
	[ -f "$c" ] || continue
	q=$(awk -F: '/LUT size/{split($0,a,"LUT size = "); split(a[2],s,","); lut=s[1]}
	             /Max pixel/{gsub(/ /,"",$2); m=$2} /^MSE/{gsub(/ /,"",$2); e=$2}
	             /^PSNR/{split($2,p," "); ps=p[1]} END{printf "%s,%s,%s,%s", lut, m, e, ps}' "$c")
	s=""; [ -f "$r" ] && s=$(bash "$LAB6/scripts/parse_rpt.sh" b$b "$r" | awk -F, '{printf "%s,%s,%s,%s,%s,%s", $2,$3,$6,$7,$8,$9}')
	echo "$b,$q,$s" >> "$csv"
done
column -s, -t < "$csv"
