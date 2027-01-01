"""Phase-2 preview: exhaustive BFS with exact canonical-state dedup from the kzn_18 community stand state
(emulator frame 244 of kzn_comm: Mario wedged at the corner facing left, Laki idle; the frame before the recorded C-down).
Alphabet: 9 stick classes (neutral + 8 directions at full tilt) x {no button, C-down} = 18 inputs per frame.
Each reached state is then probed with 32 neutral frames; 'clip' = Laki ends beyond wall o379 over the void
(x > 440, y < 245). States where a flagged (unmodeled) stub fired are counted separately and not expanded."""
import sys, os, json, time, math, ctypes as C
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pmcore import *
D = int(sys.argv[1]) if len(sys.argv) > 1 else 3
PROBE = 32
R = Rec('kzn_comm'); c = Core(); img0 = R.image(0); c.load(img0, True)
K0 = 244; im = R.image(K0); c.load(im, False); c.setup_partner(im); c.canon_setup()
S = [(0, 0)] + [(int(round(80 * math.sin(math.radians(a)))), int(round(80 * math.cos(math.radians(a))))) for a in range(0, 360, 45)]
ALPHA = [(b, sx, sy) for b in (0, 0x0004) for (sx, sy) in S]     # 0x0004 = BUTTON_C_DOWN (N64 layout)
npc = c.lib.pmc_var_ptr(b'partnerNpc')
import re as _re
HOFF = int(_re.search(r'\{"pos.x", (\d+), ', open(PM + 'host/fields.h').read().split('PMC_FIELDS_Npc[]')[1]).group(1))
fl = (C.c_float * 3).from_address(npc + HOFF)     # host partner Npc.pos
def laki_pos(): return list(fl)
c.lib.pmc_clear_flags()
start = c.save(); seen = {c.canon(): ()}; frontier = [(start, ())]; t0 = time.time(); steps = 0
stats = []; clips = []; outside = 0
for depth in range(1, D + 1):
    nxt = []
    for (st, seq) in frontier:
        for a in ALPHA:
            c.restore(st); c.lib.pmc_clear_flags(); c.step(*a); steps += 1
            if c.lib.pmc_flags(): outside += 1; continue
            key = c.canon()
            if key in seen: continue
            s2 = c.save(); seen[key] = seq + (a,); nxt.append((s2, seq + (a,)))
            for f in range(PROBE): c.step(0, 0, 0)
            steps += PROBE
            x, y, z = laki_pos()
            if x > 440 and y < 245: clips.append((seq + (a,), round(x, 2), round(y, 2), round(z, 2)))
    stats.append((depth, len(nxt), len(seen)))
    frontier = nxt
dt = time.time() - t0
print('depth, new states, total distinct:', stats)
print('core frames stepped %d in %.1fs (%.0f/s); out-of-model expansions %d' % (steps, dt, steps / dt, outside))
print('clip states:', len(clips))
first = {}
for (seq, x, y, z) in clips:
    k = len(seq); first.setdefault(k, (seq, x, y, z))
print('shortest clip per length:', first)
cd_at = {}
for (seq, x, y, z) in clips:
    i = next(i for i, a in enumerate(seq) if a[0] == 4); cd_at[i] = cd_at.get(i, 0) + 1
print('clips by C-down position in the sequence:', cd_at)
json.dump(dict(K0=K0, stats=stats, clips=[(list(map(list, s)), x, y, z) for (s, x, y, z) in clips[:200]], outside=outside), open(PM + 'work/bfs_demo.json', 'w'))
