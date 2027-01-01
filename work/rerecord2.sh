#!/bin/bash
# Phase 2: re-create the validation recordings in $PMC_SHM (default /dev/shm/pmcore2) on Xvfb $PMC_DISPLAY (default :272)
cd @PM64_PROVER@/work
T=@PM64_PROVER@/tools
for r in "$@"; do
  case $r in
    fz_sam10) a="fuzz fz_sam10 sam_10 0 76 1";; fz_kzn18) a="fuzz fz_kzn18 kzn_18 0 51 2";;
    fz_kzn18b) a="fuzz fz_kzn18b kzn_18 1 51 3";; fz_arn07) a="fuzz fz_arn07 arn_07 0 51 4";;
    ice_resp) a="ice_resp ice_resp";;
    *) a="$r";;
  esac
  echo "$(date +%T) $r: $(nice timeout 1500 python3 $T/record.py $a 2>&1 | tail -1)"
done
# Phase 2 routes: ./rerecord2.sh ice kzn_comm kzn_leg kzn_clip2 fz_sam10 box ice_resp
# (ice_resp = 'record.py ice_resp ice_resp'; replays: 'record.py replay <tag> <json seq>', 'record.py ice_resp <tag> <json [[s120],[s121]]>')
