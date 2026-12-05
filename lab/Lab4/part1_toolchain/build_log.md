# Building the crosstool-ng toolchain: problems and fixes

Built on WSL (Ubuntu), sample `arm-cortexa9_neon-linux-gnueabihf`, C library glibc.
Report section 1 has the same text in Greek.

1. **`./bootstrap` failed in `/mnt/c/...`** with `/mnt/c/MinGW/bin/autoreconf: not found` (Windows MinGW
   on the PATH), so no `./configure` was generated. Fixed by installing `autoconf automake libtool` in
   Linux and moving the clone to `~/crosstool-ng` (also avoids the case-insensitive Windows filesystem).
2. **Missing packages at `./configure`**: installed `gawk bison flex texinfo help2man gperf
   libncurses-dev libtool-bin unzip python3-dev`.
3. **`ct-ng build` stopped at "Configuring C library localedef"** (glibc locales). Locales are not
   needed, so `C-library -> Build and install locales` was turned off in `ct-ng menuconfig`.
   `Paths and misc options -> Debug crosstool-NG -> Save intermediate steps` was turned on, so a
   failed build can restart from the last step (`ct-ng list-steps`, `RESTART=<step>`).

The resulting toolchain uses a recent glibc: binaries need `GLIBC_2.34`, the guest has 2.13.
