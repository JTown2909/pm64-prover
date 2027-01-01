"""Empirical check of the proof's invariants and side conditions on the FULL core (pmcore.so, every modeled system):
random input trajectories from the 18 box roots (Phase 2), every frame: Mario / Laki distance to the o434 ring,
y range, moveToPos.y range while riding, pushVel, overlapPushAmount, enableCollisionOverlapsCheck off RIDE, the
action states seen, Laki moveSpeed at mount."""
import sys, os, random, json, math, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
ROOTS = [90, 120, 160, 200, 240, 280, 320, 360, 400, 471, 501, 531, 561, 591, 621, 651, 681, 711]
ntraj, nfr, seed, out = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
c, R = start_from_rec('box', ROOTS[0])
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
ring = json.load(open('@PM64_SCRATCH@/pwclip/box_o434.json'))['ring']
def margin(x, z):   # signed distance to the ring (positive inside)
    m = 1e9; cx, cz = -317.5, -30
    for i in range(len(ring)):
        (x1, z1), (x2, z2) = ring[i], ring[(i + 1) % len(ring)]
        a, b = -(z2 - z1), (x2 - x1); cc = a * x1 + b * z1
        if a * cx + b * cz < cc: a, b, cc = -a, -b, -cc
        m = min(m, (a * x + b * z - cc) / math.hypot(a, b))
    return m
BTN = [0, 0x8000, 0x4000, 0x2000, 0x0004, 0x0010]   # none A B Z C-down R (N64 OSContPad bits)
random.seed(seed)
st = dict(frames=0, foot_min_margin=1e9, ride_laki_min_margin=1e9, ride_mario_min_margin=1e9, y_min=1e9, y_max=-1e9,
          ride_movey_min=1e9, ride_movey_max=-1e9, pushvel_nonzero=0, overlap_nonzero=0, ovcheck_off_ride=0,
          actions={}, mount_speed_max=0, laki_follow_min_margin=1e9, worst={})
buf = (C.c_float * (16 * nfr))()
for t in range(ntraj):
    root = random.choice(ROOTS); im = R.image(root); c.load(im, False); c.setup_partner(im)
    ins = []; b = 0; sx = sy = 0
    for k in range(nfr):
        if random.random() < 0.15: sx, sy = random.choice([(0, 0), (random.randint(-80, 80), random.randint(-80, 80)), (random.choice([-80, 80]), random.choice([-80, 80]))])
        b = random.choice(BTN) if random.random() < 0.3 else (b if random.random() < 0.5 else 0)
        ins += [b, sx, sy]
    arr = (C.c_int * len(ins))(*ins)
    L.traj(arr, nfr, buf)
    prev_mount = None
    for k in range(nfr):
        o = buf[16 * k:16 * k + 16]; x, y, z, act = o[0], o[1], o[2], int(o[3]); st['frames'] += 1
        st['actions'][act] = st['actions'].get(act, 0) + 1
        riding = int(o[8]) != 0
        mm = margin(x, z)
        if not riding:
            if mm < st['foot_min_margin']: st['foot_min_margin'] = mm; st['worst']['foot'] = (root, t, k, x, z, act)
            lm = margin(o[5], o[6]); st['laki_follow_min_margin'] = min(st['laki_follow_min_margin'], lm)
        else:
            lm = margin(o[5], o[6])
            if int(o[9]) >= 6 and lm < st['ride_laki_min_margin']: st['ride_laki_min_margin'] = lm; st['worst']['ride'] = (root, t, k, o[5], o[6], int(o[9]))
            st['ride_mario_min_margin'] = min(st['ride_mario_min_margin'], mm)
            st['ride_movey_min'] = min(st['ride_movey_min'], o[7]); st['ride_movey_max'] = max(st['ride_movey_max'], o[7])
        st['y_min'] = min(st['y_min'], y); st['y_max'] = max(st['y_max'], y)
        if o[11] != 0: st['pushvel_nonzero'] += 1
        if o[12] != 0: st['overlap_nonzero'] += 1
        if o[10] != 0 and act != 33: st['ovcheck_off_ride'] += 1
        if prev_mount == 0 and int(o[8]) == 1: st['mount_speed_max'] = max(st['mount_speed_max'], o[13])
        prev_mount = int(o[8])
    st['stubs'] = [s for s in c.stubs() if s[2]] if hasattr(c, 'stubs') else []
json.dump(st, open(out, 'w'), indent=1); print(json.dumps({k: v for k, v in st.items() if k != 'stubs'})[:1500])
