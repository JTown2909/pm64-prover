"""gen_vec4.py OUT N SEED: differential vectors from the REAL compiled decomp (pmcore.so, world via cworld.so):
random on-foot positions in and around J(3.0) near the o434 walls, grounded (y = 25.0) and airborne (y in [25, 70]),
for push2 and the lateral update (ovOff 0 = whole frame, 1 = without the final pushes).  Hex floats."""
import ctypes as C, random, sys, math
L = C.CDLL('@PM64_PROVER@/model/bin/cworld.so')
L.cw_load(b'@PM64_PROVER@/proof/data/kzn18_world.txt')
f = C.c_float
R = [(-331, -80), (-357, -70), (-380, -50), (-385, -30), (-380, -10), (-357, 10), (-331, 20), (-314, 20), (-270, 10), (-255, -10), (-250, -30), (-255, -50), (-270, -70), (-314, -80)]
def margin(x, z):
    m = 1e9
    for i in range(14):
        (x1, z1), (x2, z2) = R[i], R[(i + 1) % 14]; a, b = -(z2 - z1), (x2 - x1); c = a * x1 + b * z1
        if a * -317.5 + b * -30 < c: a, b, c = -a, -b, -c
        m = min(m, (a * x + b * z - c) / math.hypot(a, b))
    return m
out, n, seed = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); random.seed(seed); o = open(out, 'w')
for i in range(n):
    while True:
        x, z = random.uniform(-386, -249), random.uniform(-81, 21)
        if 2.5 < margin(x, z) < 16: break
    air = random.randint(0, 1); y = random.uniform(25, 70) if air else 25.0
    x, y, z = f(x).value, f(y).value, f(z).value
    ox, oz = f(), f()
    if random.random() < 0.4:
        L.cw_push2(f(x), f(y), f(z), air, C.byref(ox), C.byref(oz))
        o.write('push2 %a %a %a %d %a %a\n' % (x, y, z, air, ox.value, oz.value))
    else:
        S = random.choice([random.uniform(0, 8.6), 4.0, 8.0, random.uniform(0, 1)]); Y = random.uniform(0, 360); ov = random.randint(0, 1)
        yw, sp = f(), f(); L.cw_prefix(f(S), f(Y), air, C.byref(yw), C.byref(sp))
        L.cw_foot(f(x), f(y), f(z), f(S), f(Y), air, ov, C.byref(ox), C.byref(oz))
        o.write('foot %a %a %a %d %d %a %a %a %a\n' % (x, y, z, air, ov, yw.value, sp.value, ox.value, oz.value))
