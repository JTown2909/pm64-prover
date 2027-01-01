#!/bin/bash
# check4.sh [P]: run checker4 on every finished certificate (prover exit 0) without an up-to-date .check, P at a time
cd @PM64_PROVER@/model
for l in cert/*.log; do
  grep -q "^exit 0" $l || continue; c=${l%.log}.cert
  [ -f $c.check ] && [ $c.check -nt $c ] && continue
  echo $c
done | xargs -r -P ${1:-1} -I{} bash -c "nice -n 15 timeout 3600 bin/checker4 ../proof/data/kzn18_world.txt {} > {}.check.tmp 2>&1; mv {}.check.tmp {}.check"
