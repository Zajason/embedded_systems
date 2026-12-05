Final kernel, copied back from the guest's /boot after `dpkg -i` (Exercise 2):

- `vmlinuz-3.16.84+`: the kernel image (same bytes as `arch/arm/boot/zImage` of the build)
- `initrd.img-3.16.84+`: made on the guest by `update-initramfs` when the package was installed
- `vexpress-v2p-ca9.dtb`: device tree from `arch/arm/boot/dts/`; 3.16 does not boot on vexpress-a9 without it

Boot with `../run_qemu.sh new`.
