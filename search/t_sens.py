import sys, os, time, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
c, R = start_from_rec('kzn_comm', 244)
s0 = c.save()
c.step(0x0004, 0, 0)   # C-down neutral
for k in range(int(sys.argv[1])):
    st = c.save()
    for b in (0, 0x0004, 0x8000):
        seen = {}
        for x in range(-76, 77, 4):
            for y in range(-76, 77, 4):
                c.restore(st); c.step(b, (x + 4 if x > 0 else x - 4 if x < 0 else 0), (y + 4 if y > 0 else y - 4 if y < 0 else 0))
                seen.setdefault(c.canon(), 0); seen[c.canon()] += 1
        print('frame after C-down', k + 1, 'button', hex(b), 'classes tried', 39 * 39, 'distinct successors', len(seen))
    c.restore(st); c.step(0, 0, 0)
