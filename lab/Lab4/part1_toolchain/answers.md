# Exercise 1: answers

The full answers are in the report, [report/lab4_report.tex](../report/lab4_report.tex), section 2
(questions 1-8). Short version:

1. armel = little-endian EABI with the soft-float ABI (floats passed in integer registers);
   armhf = hard-float ABI, needs ARMv7 + VFPv3, floats passed in VFP registers.
2. `cortexa9_neon` matches the vexpress-a9 CPU (ARMv7-A, NEON), `linux-gnueabihf` matches the
   armhf Debian guest. Another sample gives `Exec format error` / `SIGILL` (wrong ISA) or a missing
   dynamic linker (`ld-linux.so.3` instead of `ld-linux-armhf.so.3`, wrong ABI).
3. glibc, the same C library as the guest (`ldd --version`: eglibc 2.13).
4. ELF32 LSB ARM EABI5, dynamic, interpreter `/lib/ld-linux-armhf.so.3`; attributes ARMv7-A,
   VFPv3, NEONv1, `Tag_ABI_VFP_args: VFP registers`. See results/.
5. crosstool 15,236 B vs Linaro 8,884 B: debug info in the crosstool startup files, and a different
   gcc/glibc (text 4,354 vs 3,135 B).
6. The guest's own `/lib/arm-linux-gnueabihf/libc.so.6` is loaded; it fails with
   `GLIBC_2.34 not found` (glibc is backward but not forward compatible).
7. Static: 2,694,652 B (crosstool, with debug info) vs 508,773 B (Linaro); after strip
   447,380 vs 383,160 B.
8. A: `Exec format error` on the x86 host. B: fails on the guest (the guest libc has no
   `mlab_foo`). C: with `-static` it runs. Answered in theory, not run.
