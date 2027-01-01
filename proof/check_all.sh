#!/bin/bash
# run the checker on every complete certificate (END marker), 4 at a time; results in cert6/CHECK.txt
cd @PM64_PROVER@/proof
ls cert6/*.cert cert_d03/foot_a0_s0.cert 2>/dev/null | grep -v neg | while read c; do grep -q '^END' $c && echo $c; done | \
  xargs -P 4 -I{} bash -c "nice ./checker7 data/kzn18_world.txt {} > {}.check 2>&1"
cat cert6/*.cert.check cert_d03/*.cert.check 2>/dev/null | grep -v "^leaf does not\|^enumerated leaf" > cert6/CHECK.txt
cat cert6/CHECK.txt
