#!/bin/bash
# job4.sh LEMMA [TIMEOUT]: one prover4 run under nice + timeout; certificate and log in model/cert/
cd @PM64_PROVER@/model
[ -f cert/$1.log ] && grep -q "^exit 0" cert/$1.log && exit 0
nice -n 15 timeout ${2:-900} bin/prover4 ../proof/data/kzn18_world.txt $1 -2 9.1 cert/$1.cert 140 > cert/$1.log 2>&1; echo "exit $?" >> cert/$1.log
