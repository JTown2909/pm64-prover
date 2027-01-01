#!/bin/bash
S=@PM64_PROVER@/search
cd $S/../work
clean() { rm -f $1/arena.bin $1/blob0.bin $1/blob1.bin $1/keep.bin $1/table.bin $1/front.bin $1/index.bin $1/edges_*.bin; }
ALL=90,120,160,200,240,280,320,360,400,471,501,531,561,591,621,651,681,711
echo "$(date +%T) box d1 (all 18 roots, depth 1)"; rm -rf $S/run_box_d1
timeout 3000 python3 $S/box_search.py d1 1 $S/run_box_d1 $ALL > $S/box_d1.log 2>&1; clean $S/run_box_d1
for r in 90 200 360 471 561 681; do
  echo "$(date +%T) box C-down subtree root $r"; rm -rf $S/run_box_cd_$r
  timeout 3000 python3 $S/box_search.py cd 30 $S/run_box_cd_$r $r > $S/box_cd_$r.log 2>&1; clean $S/run_box_cd_$r
done
echo "$(date +%T) done"
