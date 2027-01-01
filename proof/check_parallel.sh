#!/bin/bash
# check every complete certificate of a family that has no up-to-date .check file, P at a time
cd @PM64_PROVER@/proof
FAM=$1; P=${2:-4}
for c in cert8/${FAM}_t*.cert; do
  tail -c 8 $c | grep -q END || continue
  [ -f $c.check ] && [ $c.check -nt $c ] && continue
  echo $c
done | xargs -P $P -I{} bash -c "nice ./checker17 data/kzn18_world.txt {} > {}.check.tmp 2>&1 && mv {}.check.tmp {}.check"
