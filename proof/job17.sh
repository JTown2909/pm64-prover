#!/bin/bash
# job.sh OUTDIR LEMMA MF MR [TIMEOUT]: one prover6 run (absolute paths, nice)
cd @PM64_PROVER@/proof
nice timeout ${5:-2400} ./prover17 data/kzn18_world.txt $2 $3 $4 $1/$2.cert 140 > $1/$2.log 2>&1; echo "exit $?" >> $1/$2.log
