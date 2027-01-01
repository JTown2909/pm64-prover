#!/bin/bash
# lemma certificates, P at a time (nice, timeout per job); margins: foot MF, Laki MR
cd @PM64_PROVER@/proof
MF=${MF:-4.5}; MR=${MR:-9.1}; T=${T:-3600}; P=${P:-3}
jobs="foot_a1_s0 mount"
for k in $(seq 0 13); do jobs="$jobs dismount_a0_k$k dismount_a1_k$k"; done
jobs="$jobs ride_s0"
for k in 0 1 2 3 4 5 6 7; do jobs="$jobs ride_s1_p$k foot_a1_s1_p$k foot_a0_s1_p$k"; done
echo $jobs | tr ' ' '\n' | xargs -P $P -I{} bash -c "[ -f cert/{}.cert ] && grep -q '^END' cert/{}.cert && exit 0; nice timeout $T ./prover data/kzn18_world.txt {} $MF $MR cert/{}.cert 90 > cert/{}.log 2>&1; echo exit \$? >> cert/{}.log"
