#!/bin/bash
# sub-tiles of the given mount_v6g tiles, P at a time, T seconds each
cd @PM64_PROVER@/proof
T=$1; P=$2; shift 2
for t in "$@"; do for a in 0 1 2 3 4; do for b in 0 1 2 3 4; do echo mount_v6g_${t}_s$a$b; done; done; done | \
  xargs -P $P -I{} ./job14.sh cert8 {} -2 9.1 $T
