import sys, os, ctypes as C, random
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
c, R = start_from_rec('box', 90)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
f = C.c_float
random.seed(1); nopush = 0; n = 0
for i in range(200000):
    x = random.uniform(-323.44897, -323.44852); z = random.uniform(-76.0, -75.9995); y = random.uniform(69.99, 70.0)
    ox, oz = f(), f()
    L.conc_dismount(f(x), f(y), f(z), f(0.1428), f(0.0), 0, C.byref(ox), C.byref(oz)); n += 1
    if oz.value < -70: nopush += 1
    if nopush == 1 and oz.value < -70: print('no push at', f(x).value, f(y).value, f(z).value, '->', ox.value, oz.value)
print('samples', n, 'no push', nopush)
# wider scan along the seam: y such that y+10.58 hits the diagonal at x
cnt = 0
for i in range(200000):
    x = random.uniform(-330, -315); z = -76.0; ys = 25 + 100 * (-x - 314) / 17 - 10.582
    y = ys + random.uniform(-0.01, 0.01)
    ox, oz = f(), f(); L.conc_dismount(f(x), f(y), f(z), f(0.1428), f(0.0), 0, C.byref(ox), C.byref(oz))
    if oz.value < -70: cnt += 1; 
    if cnt == 1 and oz.value < -70: print('seam no-push', f(x).value, f(y).value, oz.value)
print('seam scan no-push', cnt)
