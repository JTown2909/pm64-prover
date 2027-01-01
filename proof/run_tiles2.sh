#!/bin/bash
# tiles of one lemma family, P at a time, T seconds each
cd @PM64_PROVER@/proof
FAM=$1; T=${2:-600}; P=${3:-4}
for i in 0 1 2 3 4 5; do for j in 0 1 2 3; do echo ${FAM}_t$i$j; done; done | xargs -P $P -I{} ./job15.sh cert8 {} -2 9.1 $T
