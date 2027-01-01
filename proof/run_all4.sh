#!/bin/bash
# per-face certificates (cert4/), P at a time: MF = -delta (per-face on-foot region I_pf(delta)), MR = Laki margin
cd @PM64_PROVER@/proof
MF=${MF:--1.5}; MR=${MR:-9.1}; T=${T:-1800}; P=${P:-3}
jobs="foot_a1_s0 dismount_a0_first dismount_a0_next dismount_a1_first dismount_a1_next mount_v6 mount_v16 mount_v24 mount_v32 mount_v40 mount_v44"
for k in 0 1 2 3 4 5 6 7; do jobs="$jobs foot_a0_s1_p$k foot_a1_s1_p$k"; done
jobs="$jobs ride_s0"; for k in 0 1 2 3 4 5 6 7; do jobs="$jobs ride_s1_p$k"; done
echo $jobs | tr ' ' '\n' | xargs -P $P -I{} bash -c "[ -f cert4/{}.cert ] && grep -q '^END' cert4/{}.cert && exit 0; nice timeout $T ./prover4 data/kzn18_world.txt {} $MF $MR cert4/{}.cert 140 > cert4/{}.log 2>&1; echo exit \$? >> cert4/{}.log"
