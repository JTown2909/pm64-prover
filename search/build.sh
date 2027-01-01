#!/bin/bash
# build search/pmsearch.so (links build/pmcore.so)
set -e
P=@PM64_PROVER@
cd $P/search
gcc -c -O2 -fPIC -Wall -Wno-unused-result pmsearch.c -o pmsearch.o
$P/build/cc.sh -fPIC -I$P/host pms_game.c -o pms_game.o
gcc -shared -o pmsearch.so.new pmsearch.o pms_game.o $P/build/pmcore.so -Wl,-rpath,$P/build && mv -f pmsearch.so.new pmsearch.so   # rename: running searches keep the old inode
ls -la pmsearch.so
