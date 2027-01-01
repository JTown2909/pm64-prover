#!/bin/bash
# Phase 2 searches, sequential (4 workers each); big run files are deleted after each analysis
S=@PM64_PROVER@/search
cd $S/../work
clean() { rm -f $1/arena.bin $1/blob0.bin $1/blob1.bin $1/keep.bin $1/table.bin $1/front.bin $1/index.bin $1/edges_*.bin; }
echo "$(date +%T) kzn C-down subtree"; rm -rf $S/run_kzn
timeout 3000 python3 $S/kzn_search.py 20 $S/run_kzn > $S/kzn_search.log 2>&1; python3 $S/an_kzn2.py $S/run_kzn > $S/an_kzn2.log 2>&1; clean $S/run_kzn
echo "$(date +%T) kzn F2"; rm -rf $S/run_f2
timeout 3000 python3 $S/kzn_f2.py $S/run_f2 > $S/kzn_f2.log 2>&1; python3 $S/an_f2.py $S/run_f2 > $S/an_f2.log 2>&1; clean $S/run_f2
for fam in both f120; do
  echo "$(date +%T) ice $fam"; rm -rf $S/run_ice
  timeout 3600 python3 $S/ice_ext.py $fam 135 $S/run_ice > $S/ice_ext_$fam.log 2>&1; clean $S/run_ice
done
echo "$(date +%T) done"
