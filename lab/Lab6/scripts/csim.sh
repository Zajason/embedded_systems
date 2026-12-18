#!/usr/bin/env bash
# csim.sh <network.cpp> <GAN_BITS> [n_images]  -- C simulation without the Vitis csim makefile.
# Compiles the given testbench (common/tb/tb_network.cpp: float reference + quality metrics)
# together with the HLS source, using the g++ and ap_fixed headers that ship with Vitis, and
# runs it on data.txt -- the same program "Run C Simulation" builds. (Here the Vitis csim
# makefile failed: it includes /dev/null, which breaks when a file C:\dev\null exists.)
# Prints max pixel error / MSE / PSNR of the generated half (vs. the float model) and keeps
# build/csim/<tag>/tb_output.txt ("sw;hw" per pixel). -O0: g++ -O2 chokes on the weight tables.
set -eu
LAB6=$(cd "$(dirname "$0")/.." && pwd)
src=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); bits=$2; n=${3:-1000}
tag=${CSIM_TAG:-$(basename "$(dirname "$(dirname "$src")")")_b$bits}
B=/c/AMDDesignTools/2026.2/Vitis/tps/mingw/10.0.0/win64.o/nt/bin; export PATH="$B:$PATH"
INC="-I C:/AMDDesignTools/2026.2/Vitis/include -I $(cygpath -m "$LAB6/common/src")"
out="$LAB6/build/csim/$tag"; mkdir -p "$out"; cd "$out"
g++.exe -O0 -w -c -std=c++14 $INC -DGAN_BITS=$bits "$(cygpath -m "$src")" -o net.o
g++.exe -O0 -w -c -std=c++14 $INC -DGAN_BITS=$bits -DTB_IMAGES=$n "$(cygpath -m "$LAB6/common/tb/tb_network.cpp")" -o tb.o
g++.exe net.o tb.o -o tb.exe
./tb.exe "$(cygpath -m "$LAB6/HLS_Lab_6_Material/LAB6_HLS_GAN/data/data.txt")"
