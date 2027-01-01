"""ice_d120.py: number of distinct canonical states after ice frame 120 over every raw stick (s8 x s8) with no button,
from the recorded state before frame 120 (ice_resp recording frame 225 + 119); also after 121 with neutral 121."""
import sys
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
c, R = start_from_rec('ice_resp', 225 + 119); s = c.save(); seen = {}
for x in range(-128, 128):
    for y in range(-128, 128):
        c.restore(s); c.step(0, x, y); k = c.canon(); seen.setdefault(k, []).append((x, y))
print('distinct states after frame 120 (65,536 raw sticks, no button):', len(seen))
sizes = sorted((len(v) for v in seen.values()), reverse=True); print('largest classes', sizes[:5], 'singletons', sum(1 for v in sizes if v == 1))
