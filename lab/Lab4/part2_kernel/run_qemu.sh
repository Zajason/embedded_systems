#!/bin/bash
# Starts the Debian Wheezy armhf guest on QEMU vexpress-a9.
#   ./run_qemu.sh          original kernel 3.2.0-4-vexpress (as given by the course)
#   ./run_qemu.sh new      our kernel, from image/ (vmlinuz-* and initrd.img-* copied back from the guest)
#                          3.16 boots only with a device tree (multiplatform, no ATAGs board file):
#                          image/vexpress-v2p-ca9.dtb, from arch/arm/boot/dts of the kernel build
# Serial console in this terminal (Ctrl-A X quits QEMU). ssh: ssh -p 22223 root@127.0.0.1 (password root).
# Large files live outside the repo, in $LAB4_WORK (default ~/lab4).
set -e
WORK=${LAB4_WORK:-$HOME/lab4}
HERE=$(cd "$(dirname "$0")" && pwd)
DISK=$WORK/qemu/debian_wheezy_armhf_standard.qcow2

if [ "$1" = new ]; then
    KERNEL=$(ls "$HERE"/image/vmlinuz-* | head -1)
    INITRD=$(ls "$HERE"/image/initrd.img-* | head -1)
    DTB=(-dtb "$HERE/image/vexpress-v2p-ca9.dtb")
else
    KERNEL=$WORK/qemu/vmlinuz-3.2.0-4-vexpress
    INITRD=$WORK/qemu/initrd.img-3.2.0-4-vexpress
fi
echo "kernel: $KERNEL"
echo "initrd: $INITRD"

exec qemu-system-arm -M vexpress-a9 -m 1024 \
    -kernel "$KERNEL" -initrd "$INITRD" "${DTB[@]}" \
    -drive if=sd,file="$DISK" \
    -append "root=/dev/mmcblk0p2 console=ttyAMA0" \
    -net nic -net user,hostfwd=tcp:127.0.0.1:22223-:22 \
    -nographic
