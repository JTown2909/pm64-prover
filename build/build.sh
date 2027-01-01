#!/bin/bash
# Build pmcore.so from the decomp sources (build/files.txt + bss ordering files) and host/*.c.
set -e
P=@PM64_PROVER@
D=$P/../decomp/pm
cd $P/build
for f in $(cat files.txt) $(cat bssfiles.txt) os/sins os/coss os/sqrtf; do
  o=$(echo $f | tr / _).o
  if [ ! -f $o ] || [ $D/src/$f.c -nt $o ] || [ cc.sh -nt $o ] || [ -n "$(find $P/host/inc $P/decomp_include -newer $o -name "*.h" | head -1)" ]; then ./cc.sh -fPIC $D/src/$f.c -o $o; fi
done
objcopy --globalize-symbol=PartnerCommand.0 world_partners.o
# update_player_input is wrapped by host/pmcore.c (records whether it zeroed the per-frame stick copy: the search's
# exact stick-insensitivity fast path).  Idempotent: the rename is a no-op once applied.
objcopy --redefine-sym update_player_input=pmc_real_update_player_input 7B440.o
# sprite.c: only the player animation interpreter is part of the core.  Its render / NPC-sprite entry points are made
# local so that the other objects keep calling the generated (silent) stubs, as in phase 1.
objcopy $(for s in func_802DDEC4 set_npc_imgfx_all set_player_imgfx_all set_player_imgfx_comp spr_draw_npc_sprite spr_draw_player_sprite spr_free_sprite spr_get_notify_value spr_get_npc_color_variations spr_get_npc_palettes spr_load_npc_sprite spr_update_sprite; do echo --localize-symbol=$s; done) sprite.o
objcopy --globalize-symbol=gCurrentNpcListPtr --globalize-symbol=gWorldNpcList --globalize-symbol=gNpcPlayerCollisionsEnabled npc.o
./cc.sh -fPIC -I$P/host $P/host/globals.c -o host_globals.o
./cc.sh -fPIC -I$P/host $P/host/pmcore.c -o host_pmcore.o
gcc -c -O2 -fPIC $P/host/sys.c -o host_sys.o
./cc.sh -fPIC $P/host/ultra_asm.c -o host_ultra_asm.o
rm -f host_stubs.o
gcc -shared -o pmcore_nostubs.so *.o -Wl,-z,defs 2>&1 | grep -oE "undefined reference to \`[^']+'" | sort -u | sed -E "s/undefined reference to \`//; s/'//" > undef.txt || true
python3 $P/tools/gen_stubs.py > /dev/null
gcc -c -O2 -fPIC -w $P/host/stubs.c -o host_stubs.o
gcc -shared -o pmcore.so.new *.o -Wl,-z,defs -Wl,-Bsymbolic -lm 2>&1 | grep -v "warning\|NOTE" || true
mv -f pmcore.so.new pmcore.so   # rename: running processes keep the old inode
rm -f pmcore_nostubs.so
ls -la pmcore.so
