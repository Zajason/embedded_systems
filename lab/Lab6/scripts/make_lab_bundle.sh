#!/usr/bin/env bash
# make_lab_bundle.sh -- collect what Exercise 2 needs on the board's Jupyter into build/pynq/
# (bitstreams + hardware handoffs written there by build_hw.sh, the notebooks, data.txt and
# weights_sw.npz) and zip it as build/lab6_pynq.zip (upload it, then unzip in a Jupyter terminal).
set -eu
LAB6=$(cd "$(dirname "$0")/.." && pwd)
M="$LAB6/HLS_Lab_6_Material/LAB6_HLS_GAN"
P="$LAB6/build/pynq"; mkdir -p "$P"
cp "$LAB6/notebook/lab6_part2.ipynb" "$LAB6/notebook/plot_output.ipynb" "$M/data/data.txt" "$M/notebook/weights_sw.npz" "$P/"
for n in gan_b4 gan_b8 gan_b10; do
	for e in bit hwh; do [ -f "$P/$n.$e" ] || echo "WARNING: $P/$n.$e missing (run scripts/build_hw.sh)"; done
done
PY=/c/AMDDesignTools/2026.2/Vitis/tps/win64/python-3.13.0/python.exe
"$PY" -I -c "import shutil,sys; shutil.make_archive(sys.argv[1], 'zip', sys.argv[2])" \
	"$(cygpath -m "$LAB6/build/lab6_pynq")" "$(cygpath -m "$P")"
ls -la "$P" "$LAB6/build/lab6_pynq.zip"
