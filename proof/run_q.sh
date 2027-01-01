#!/bin/bash
# sub-sub-tiles of the given sub-tiles (e.g. mount_v6g_t41_s40), P at a time, T seconds each
cd @PM64_PROVER@/proof
T=$1; P=$2; shift 2
for s in "$@"; do for c in 0 1 2 3 4; do for d in 0 1 2 3 4; do echo ${s}_q$c$d; done; done; done | xargs -P $P -I{} ./job16.sh cert8 {} -2 9.1 $T
