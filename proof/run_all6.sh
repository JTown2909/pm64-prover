#!/bin/bash
# final batch: per-face on-foot region I_pf(2.0) (MF = -2), Laki riding margin 9.1, P jobs at a time
cd @PM64_PROVER@/proof
MF=${MF:--2}; MR=${MR:-9.1}; T=${T:-3000}; P=${P:-4}
jobs="dismount_a0_first dismount_a0_next dismount_a1_first dismount_a1_next mount_v6 mount_v24 mount_v44"
for k in 0 1 2 3 4 5 6 7; do jobs="$jobs foot_a0_s1_p$k foot_a1_s1_p$k"; done
jobs="$jobs ride_s0"; for k in 0 1 2 3 4 5 6 7; do jobs="$jobs ride_s1_p$k"; done
jobs="$jobs mount_v16 mount_v32 mount_v40"
echo $jobs | tr ' ' '\n' | xargs -P $P -I{} ./job.sh cert6 {} $MF $MR $T
