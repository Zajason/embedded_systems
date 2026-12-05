#!/bin/bash
# Exercise 1, question 6: copy the binaries to the QEMU guest (ssh forwarded to port 22223) and run them.
set -e
scp -P 22223 phods_*.out root@127.0.0.1:
ssh -p 22223 root@127.0.0.1 'ldd --version | head -1; for f in phods_*.out; do echo "== $f"; ./$f; done'
