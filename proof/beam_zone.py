"""Beam search on the full core: can Mario (on foot, consistent-history root) reach a mount-ejection zone?
Score = distance from Mario to the zone box (0 inside).  Each round: every beam state x M random 1..6-frame input
bursts (stick any direction, run/walk, buttons none/A/B/Z); keep the K best (with a position-diversity filter).
At every new best, branch a C-down mount and check whether Mario or Laki ends outside the ring."""
import sys, os, random, json, math, ctypes as C, time
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
root, zone, K, M, rounds, seed, out = int(sys.argv[1]), json.loads(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5]), int(sys.argv[6]), sys.argv[7]
c, R = start_from_rec('box', root); im = R.image(root); c.load(im, False); c.setup_partner(im)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so'); one = (C.c_float * 16)()
def zdist(x, z): return math.hypot(max(zone[0] - x, 0, x - zone[1]), max(zone[2] - z, 0, z - zone[3]))
random.seed(seed)
L.traj((C.c_int * 3)(0, 0, 0), 1, one)
beam = [(zdist(one[0], one[2]), c.save(), [0, 0, 0], (one[0], one[2]))]
best = beam[0][0]; t0 = time.time(); found = []
CD = (C.c_int * 3)(4, 0, 0); NEU = (C.c_int * 72)(*([0] * 72)); buf = (C.c_float * (16 * 24))()
for r in range(rounds):
    cand = []
    for (d, s, ins, p) in beam:
        for m in range(M):
            c.restore(s); seq = []
            a = random.uniform(0, 2 * math.pi); mag = random.choice([30, 50, 80]); b = random.choice([0, 0, 0, 0x8000, 0x4000, 0x2000])
            for f in range(random.randint(1, 6)):
                sx, sy = int(mag * math.sin(a)), int(mag * math.cos(a)); seq += [b if f == 0 else (b if b == 0x8000 else 0), sx, sy]
            L.traj((C.c_int * len(seq))(*seq), len(seq) // 3, (C.c_float * (16 * (len(seq) // 3)))())
            L.traj((C.c_int * 3)(0, 0, 0), 1, one); seq += [0, 0, 0]
            if int(one[8]) != 0 or int(one[3]) not in (0, 1, 2): continue     # on foot and standing/walking/running
            dd = zdist(one[0], one[2]); cand.append((dd, c.save(), ins + seq, (one[0], one[2])))
    cand.sort(key=lambda q: q[0]); nb = []
    for q in cand:
        if all(math.hypot(q[3][0] - o[3][0], q[3][1] - o[3][1]) > 0.05 for o in nb): nb.append(q)
        if len(nb) >= K: break
    beam = nb or beam
    if beam[0][0] < best - 1e-4 or r % 10 == 0:
        best = min(best, beam[0][0])
        c.restore(beam[0][1]); L.traj(CD, 1, one); L.traj(NEU, 24, buf)
        mm = min(margin(buf[16 * j], buf[16 * j + 2]) for j in range(24)); lm = min(margin(buf[16 * j + 5], buf[16 * j + 6]) for j in range(24))
        print('round %d best zone dist %.3f at (%.3f, %.3f) margin %.2f | mount branch: mario min margin %.2f laki %.2f  %.0fs' % (r, beam[0][0], beam[0][3][0], beam[0][3][1], margin(*beam[0][3]), mm, lm, time.time() - t0)); sys.stdout.flush()
        if mm < 0 or lm < 0:
            found.append(dict(root=root, inputs=beam[0][2] + [4, 0, 0] + [0] * 72)); json.dump(found, open(out, 'w')); print('ESCAPE'); break
json.dump(dict(best=best, found=found, pos=beam[0][3], inputs=beam[0][2]), open(out, 'w'))
