#!/bin/bash
# Exercise 1, questions 4, 5, 7: phods.c with both cross-compilers (commands as run for the report).
set -e
CT=$HOME/x-tools/arm-cortexa9_neon-linux-gnueabihf/bin/arm-cortexa9_neon-linux-gnueabihf-
LIN=$HOME/linaro/gcc-linaro-arm-linux-gnueabihf-4.8-2014.04_linux/bin/arm-linux-gnueabihf-
SRC=${1:-../../given/phods.c}
FLAGS="-O0 -std=gnu99 -Wall"

# Q4, Q5: dynamic
${CT}gcc  $FLAGS $SRC -o phods_crosstool.out
${LIN}gcc $FLAGS $SRC -o phods_linaro.out
# Q7: static, then stripped copies
${CT}gcc  $FLAGS -static $SRC -o phods_crosstool_static.out
${LIN}gcc $FLAGS -static $SRC -o phods_linaro_static.out
cp phods_crosstool_static.out phods_crosstool_static_stripped.out
cp phods_linaro_static.out    phods_linaro_static_stripped.out
${CT}strip  phods_crosstool_static_stripped.out
${LIN}strip phods_linaro_static_stripped.out

file *.out
ls -l *.out
size *.out
