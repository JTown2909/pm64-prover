#!/bin/bash
cd @PM64_PROVER@/work
T=@PM64_PROVER@/tools
for r in ice kzn_comm kzn_leg kzn_clip2; do nice timeout 1200 python3 $T/record.py $r 2>&1 | tail -1; done
nice timeout 900 python3 $T/record.py fuzz fz_sam10 sam_10 0 76 1 2>&1 | tail -1
nice timeout 900 python3 $T/record.py fuzz fz_kzn18 kzn_18 0 51 2 2>&1 | tail -1
nice timeout 900 python3 $T/record.py fuzz fz_kzn18b kzn_18 1 51 3 2>&1 | tail -1
nice timeout 900 python3 $T/record.py fuzz fz_arn07 arn_07 0 51 4 2>&1 | tail -1
nice timeout 900 python3 $T/record.py replay rp_pos '[[0,0,80],[4,0,0]]' 2>&1 | tail -1
nice timeout 900 python3 $T/record.py replay rp_neg '[[0,80,0],[4,0,0]]' 2>&1 | tail -1
