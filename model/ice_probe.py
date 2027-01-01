"""ice_probe.py: along the recorded ice_resp path (C-down at recording frame 225 = ice frame 0), for every ice frame
f in 1..125, restore the recorded core state before f and step with 9 probe sticks x {none, A, B, Z, C-down, R}:
report per frame whether the stick changed the canonical successor (stick-sensitive) and which buttons did.
Diagnostic for the "inputs before frame 120" question (exact only along this path)."""
import sys, os
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
F0 = 225
c, R = start_from_rec('ice_resp', F0)
BT = dict(none=0, A=0x8000, B=0x4000, Z=0x2000, CD=0x0004, R=0x0010)
sticks = [(0, 0), (80, 0), (-80, 0), (0, 80), (0, -80), (57, 57), (-57, 57), (57, -57), (-57, -57)]
s = c.save(); sens = []
for f in range(1, 126):
    base = c.save()
    outs = {}
    for bn, b in BT.items():
        ks = set()
        for sx, sy in sticks:
            c.restore(base); c.step(b, sx, sy); ks.add(c.canon())
        outs[bn] = ks
    stick = any(len(v) > 1 for v in outs.values())
    btn = sorted(bn for bn in BT if bn != 'none' and outs[bn] != outs['none'])
    sens.append((f, stick, btn))
    c.restore(base); c.step(0, 0, 0)     # follow the recorded (neutral) path
for f, st, b in sens:
    if st or f % 10 == 0 or f > 115: print('frame %3d stick-sensitive %s buttons that change the state: %s' % (f, st, b))
