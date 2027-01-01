"""Scan the mount push (4 cardinal npc_test_move_simple, concrete pmcore.so) over the box: where does moveToPos end
outside the ring?  Grid 0.25 units, y in {25, 30, 40, 50, 60}, Laki moveSpeed in {0, 3, 4, 6}."""
import sys, os, ctypes as C, json, math
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
c, R = start_from_rec('box', 90)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
f = C.c_float; ox, oz = f(), f()
hits = []; best = {}
import numpy as np
for y in (25.0, 30.0, 40.0, 50.0, 60.0):
    for sp in (0.0, 3.0, 4.0, 6.0):
        for x in np.arange(-385, -250, 0.25):
            for z in np.arange(-80, 20, 0.25):
                m = margin(x, z)
                if m < 0: continue
                L.conc_mount(f(x), f(y), f(z), f(sp), C.byref(ox), C.byref(oz))
                if margin(ox.value, oz.value) < 0:
                    hits.append((float(x), float(z), y, sp, round(m, 2), ox.value, oz.value))
                    k = (y, sp); best[k] = max(best.get(k, -1), m)
print('outside cases', len(hits))
for k, v in sorted(best.items()): print('y', k[0], 'speed', k[1], 'largest start margin that ejects', round(v, 2))
json.dump(hits, open('data/mount_scan.json', 'w'))
hs = sorted(hits, key=lambda h: -h[4])[:10]
for h in hs: print(h)
