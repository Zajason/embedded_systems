#!/usr/bin/env bash
# hls.sh <design> <step...>   steps: csim | syn | pkg     e.g.  scripts/hls.sh ex1_optimized csim syn
# Runs Vitis HLS on <design>/hls_config.cfg. The config uses paths relative to the design
# folder (so it also opens in the Vitis GUI); here they are made absolute in a copy,
# <design>/build/hls_config.cfg, because the -I include paths inside the cflags would
# otherwise be relative to wherever the compiler happens to run.
# Logs: <design>/build/<step>.log. Synthesis report: <design>/build/hls/hls/syn/report/csynth.rpt
# Optional: HLS_CFG_EXTRA=<file> appends extra lines (directives) to the config.
set -eu
LAB6=$(cd "$(dirname "$0")/.." && pwd)
d=$1; shift
dir="$LAB6/$d"; b="$dir/build"
A=$(cygpath -m "$LAB6"); D=$(cygpath -m "$dir")
VITIS="C:\\AMDDesignTools\\2026.2\\Vitis\\bin"

mkdir -p "$b"
{
	sed -e "s#\(=\|,\|-I\)\.\./#\1$A/#g" -e "s#\(=\|,\|-I\)src/#\1$D/src/#g" "$dir/hls_config.cfg"
	[ -n "${HLS_CFG_EXTRA:-}" ] && grep -v '^#' "$HLS_CFG_EXTRA"
	true
} > "$b/hls_config.cfg"

for step in "$@"; do
	case $step in
	csim) cmd="vitis-run.bat --mode hls --csim --config hls_config.cfg --work_dir hls" ;;
	syn)  rm -rf "$b/hls"   # fresh: a reused work dir was seen to ignore pipeline_loops=0 (Lab 5)
	      cmd="v++.bat -c --mode hls --config hls_config.cfg --work_dir hls" ;;
	pkg)  cmd="vitis-run.bat --mode hls --package --config hls_config.cfg --work_dir hls" ;;
	*) echo "unknown step $step"; exit 1 ;;
	esac
	echo "[$d] $step"
	if ! (cd "$b" && env -u SHELL -u MAKEFLAGS -u MAKELEVEL cmd //c "$VITIS\\$cmd" > "$step.log" 2>&1); then
		echo "[$d] $step FAILED, see $b/$step.log"; tail -20 "$b/$step.log"; exit 1
	fi
	[ "$step" = csim ] && grep -E "BITS =|Max pixel|MSE|PSNR|TEST" "$b/$step.log" | sed "s/^/[$d]   /"
done
true
