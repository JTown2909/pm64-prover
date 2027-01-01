"""Differential soundness vectors: random inputs run through the REAL decomp functions (pmcore.so, world loaded from
the emulator recording).  Written as hex floats; test_diff checks every concrete output is inside the abstract one."""
import sys, os, random, json, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
os.environ.setdefault('PMC_SHM', '/dev/shm/pmcore3/')
from pmsearch import *
rec, frame, out, n, seed = sys.argv[1], int(sys.argv[2]), sys.argv[3], int(sys.argv[4]), int(sys.argv[5])
c, R = start_from_rec(rec, frame)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
ring = json.load(open('@PM64_SCRATCH@/pwclip/box_o434.json'))['ring']
def inside(x, z):
    k = False
    for i in range(len(ring)):
        (x1, z1), (x2, z2) = ring[i], ring[i - 1]
        if (z1 > z) != (z2 > z) and x < (x2 - x1) * (z - z1) / (z2 - z1) + x1: k = not k
    return k
f = C.c_float; fp = lambda: C.c_float()
random.seed(seed); o = open(out, 'w')
def pt():
    while True:
        x, z = random.uniform(-386, -249), random.uniform(-81, 21)
        if inside(x, z): return x, z
for i in range(n):
    x, z = pt(); y = random.choice([25.0, random.uniform(25, 70)])
    kind = random.choice(['foot', 'foot', 'dis', 'ride'])
    if kind == 'foot':
        S = random.choice([0.0, random.uniform(0, 9), 4.0, 8.0, 2.0]); Y = random.uniform(0, 360)
        a, b = random.randint(0, 1), random.randint(0, 1)
        yw, sp, ox, oz = fp(), fp(), fp(), fp()
        L.conc_foot(f(x), f(y), f(z), f(S), f(Y), a, b, C.byref(yw), C.byref(sp), C.byref(ox), C.byref(oz))
        o.write('foot %a %a %a %a %a %d %d %a %a\n' % (f(x).value, f(y).value, f(z).value, yw.value, sp.value, a, b, ox.value, oz.value))
    elif kind == 'dis':
        st, yw = random.uniform(0, 0.7), random.uniform(0, 360); a = random.randint(0, 1)
        ox, oz = fp(), fp()
        L.conc_dismount(f(x), f(y), f(z), f(st), f(yw), a, C.byref(ox), C.byref(oz))
        o.write('dis %a %a %a %a %a %d %a %a\n' % (f(x).value, f(y).value, f(z).value, f(yw).value, f(st).value, a, ox.value, oz.value))
    else:
        sx, sy = random.choice([(0, 0), (random.randint(-76, 76), random.randint(-76, 76))]); py = random.uniform(0, 360)
        y = random.choice([25.0, 23.2]); an, spd, ox, oz = fp(), fp(), fp(), fp()
        L.conc_ride(f(x), f(y), f(z), sx, sy, f(py), C.byref(an), C.byref(spd), C.byref(ox), C.byref(oz))
        o.write('ride %a %a %a %a %a %a %a %a\n' % (f(x).value, f(y).value, f(z).value, an.value, spd.value, f(py).value, ox.value, oz.value))
o.close(); print('ok', n)
