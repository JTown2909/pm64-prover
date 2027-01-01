"""crackscan2.py Y0 NY X0 NX Z AIR: CONCRETE 2D scan (pmcore.so via cworld.so) over NY binary32 y values from Y0
upwards and NX x values from X0 upwards at fixed z: prints the points where push2 leaves Mario unmoved."""
import ctypes as C, struct, sys
L = C.CDLL('@PM64_PROVER@/model/bin/cworld.so')
L.cw_load(b'@PM64_PROVER@/proof/data/kzn18_world.txt')
f = C.c_float
def up(v):  # next binary32 toward +inf
    i = struct.unpack('<i', struct.pack('<f', v))[0]
    i = i + 1 if v >= 0 else i - 1
    return struct.unpack('<f', struct.pack('<i', i))[0]
Y0, NY, X0, NX, Z, AIR = float.fromhex(sys.argv[1]), int(sys.argv[2]), float.fromhex(sys.argv[3]), int(sys.argv[4]), float.fromhex(sys.argv[5]), int(sys.argv[6])
ox, oz = f(), f(); y = f(Y0).value; found = []
for j in range(NY):
    x = f(X0).value
    for k in range(NX):
        L.cw_push2(f(x), f(y), f(Z), AIR, C.byref(ox), C.byref(oz))
        if ox.value == x and oz.value == Z: found.append((x, y))
        x = up(x)
    y = up(y)
print('scanned %d points: %d unmoved (z %r, air %d)' % (NX * NY, len(found), Z, AIR))
for x, y in found[:8]: print('  x %s y %s  (%r, %r)' % (float.hex(x), float.hex(y), x, y))
