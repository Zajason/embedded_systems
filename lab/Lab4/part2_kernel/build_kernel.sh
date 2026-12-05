#!/bin/bash
# Exercise 2: cross-compiles the Debian linux-source-3.16 kernel into .deb packages.
#   ./build_kernel.sh           plain kernel (question 1)
#   ./build_kernel.sh syscall   with our system call (syscall.patch, questions 2-3)
# Needs $LAB4_WORK/linux-source-3.16.tar.xz (default ~/lab4), copied from the guest's /usr/src.
# The .deb files end up in $LAB4_WORK.
set -eo pipefail
WORK=${LAB4_WORK:-$HOME/lab4}
HERE=$(cd "$(dirname "$0")" && pwd)
GIVEN=$HERE/../given
CROSS=${CROSS_COMPILE:-$HOME/linaro/gcc-linaro-arm-linux-gnueabihf-4.8-2014.04_linux/bin/arm-linux-gnueabihf-}
SRC=$WORK/linux-source-3.16
JOBS=${JOBS:-$(nproc)}

cd "$WORK"
if [ ! -d "$SRC" ]; then
    tar -xf linux-source-3.16.tar.xz
    cd "$SRC"
    cp "$GIVEN/kernel_config" .config
    # deb-pkg would name the packages "armel"; the guest is armhf
    patch -p0 scripts/package/builddeb < "$GIVEN/builddeb_hf.patch"
    # host gcc >= 10 defaults to -fno-common: "multiple definition of yylloc" in dtc
    sed -i 's/^YYLTYPE yylloc;/extern YYLTYPE yylloc;/' scripts/dtc/dtc-lexer.lex.c_shipped
    # Debian's .gitignore ignores the whole top level, hence -f; the commit is the base of syscall.patch
    git init -q && git add -Af . && git -c user.name=lab4 -c user.email=lab4@localhost commit -qm "clean tree"
fi
cd "$SRC"

if [ "$1" = syscall ]; then
    git apply --check "$HERE/syscall.patch" 2>/dev/null && git apply "$HERE/syscall.patch" \
        || echo "syscall.patch already applied (or empty), building the tree as it is"
fi

# the guest's dpkg (Wheezy 1.16) cannot read zstd/xz control archives
export DPKG_DEB_COMPRESSOR_TYPE=gzip
make ARCH=arm CROSS_COMPILE="$CROSS" olddefconfig
time make ARCH=arm CROSS_COMPILE="$CROSS" -j"$JOBS" deb-pkg 2>&1 | tee "$WORK/build_$(date +%H%M%S).log"
ls -l "$WORK"/*.deb
