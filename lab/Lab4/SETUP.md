# Lab 4 setup on the Linux host (Exercise 2)

Host: x86-64 Ubuntu 26.04 (native, not WSL). Large files are kept outside the repo in `~/lab4`
(override with `LAB4_WORK=...`).

| What | Where | Notes |
|---|---|---|
| Debian Wheezy armhf guest | `~/lab4/qemu/` | `debian_wheezy_armhf_standard.qcow2` resized 25 GiB → 32 GiB (SD card size must be a power of 2) |
| Original kernel + initrd | `~/lab4/qemu/vmlinuz-3.2.0-4-vexpress`, `initrd.img-3.2.0-4-vexpress` | from people.debian.org/~aurel32 |
| Linaro GCC 4.8 2014.04 | `~/linaro/gcc-linaro-arm-linux-gnueabihf-4.8-2014.04_linux/` | cross compiler for the kernel (32-bit i386 binaries) |
| Kernel source, build, .deb | `~/lab4/linux-source-3.16/`, `~/lab4/*.deb` | created by `build_kernel.sh` |

Why Linaro and not crosstool-ng: kernel 3.16 predates GCC 5, and crosstool-ng's current GCC is far too
new to build it. GCC 4.8 is from the same period as the kernel. (Our crosstool-ng toolchain from
Exercise 1 was built on the WSL machine anyway.)

## 1. Host packages (once, needs sudo)

```bash
sudo dpkg --add-architecture i386
sudo apt update
sudo apt install qemu-system-arm bison flex libc6:i386 libstdc++6:i386 zlib1g:i386
```

`i386` libraries: the Linaro 2014 binaries are 32-bit. `bison`/`flex`: kernel host tools.
Check: `~/linaro/gcc-linaro-arm-linux-gnueabihf-4.8-2014.04_linux/bin/arm-linux-gnueabihf-gcc --version`.

## 2. Boot the guest and record "before"

```bash
cd lab/Lab4/part2_kernel
./run_qemu.sh            # console in this terminal, login root/root, Ctrl-A X quits
```
In a second terminal (`guest.sh` adds the old ssh algorithms Wheezy needs). Once, make a key just
for the guest so `guest.sh` stops asking for the password (it uses `~/lab4/qemu/id_lab4` if it exists):
```bash
ssh-keygen -t rsa -b 3072 -N '' -f ~/lab4/qemu/id_lab4
./guest.sh run "mkdir -p .ssh && echo '$(cat ~/lab4/qemu/id_lab4.pub)' >> .ssh/authorized_keys"   # password root
```
```bash
./guest.sh run 'uname -a; ls -l /boot' | tee results/uname_before.txt
```

## 3. Kernel source from the guest

```bash
./guest.sh run "cp -n /etc/apt/sources.list /etc/apt/sources.list.wheezy-orig"
./guest.sh put ../given/sources.list /etc/apt/
./guest.sh run 'apt-get update && apt-get install -y linux-source && ls -l /usr/src'
cd ~/lab4 && ~/dev/embedded-systems/embedded_systems/lab/Lab4/part2_kernel/guest.sh get /usr/src/linux-source-3.16.tar.xz
```
(If `apt-get install` complains, `apt-get install dpkg bzip2` first, as the assignment notes.)

## 4. Build, install, boot the new kernel

```bash
./build_kernel.sh syscall                 # applies syscall.patch; plain ./build_kernel.sh builds without it
./guest.sh put ~/lab4/linux-image-*.deb ~/lab4/linux-headers-*.deb ~/lab4/linux-libc-dev_*.deb
./guest.sh run 'dpkg -i linux-*.deb && ls -l /boot'
cd image && ../guest.sh get '/boot/vmlinuz-3.16*' '/boot/initrd.img-3.16*' && cd ..
cp ~/lab4/linux-source-3.16/arch/arm/boot/dts/vexpress-v2p-ca9.dtb image/   # 3.16 needs a device tree
./guest.sh run poweroff
./run_qemu.sh new                         # passes -dtb image/vexpress-v2p-ca9.dtb
```

What `build_kernel.sh` does to the source before building: copies `given/kernel_config` to `.config`,
applies `given/builddeb_hf.patch` (armhf packages), makes `yylloc` `extern` in
`scripts/dtc/dtc-lexer.lex.c_shipped` (host GCC ≥ 10 uses `-fno-common`), commits the clean tree to a
local git repo so `git diff` later gives `syscall.patch`, and packs the .deb files with gzip
(`DPKG_DEB_COMPRESSOR_TYPE`), because Ubuntu's zstd/xz control archives cannot be read by Wheezy's dpkg.

## Disk space

The host had about 6 GB free when this was set up. Guest image ≈ 0.25 GB (grows as packages are
installed), Linaro 0.3 GB, kernel source + build with ~1000 modules ≈ 2–3 GB. Free some space before
the kernel build if possible.
