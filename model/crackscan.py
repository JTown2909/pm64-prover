"""crackscan.py: CONCRETE scan (pmcore.so via cworld.so) for push cracks: airborne Mario (ray height y+1) at x floats
around a face seam, fixed z, is NOT pushed although the wall is within reach.  Prints the crack points found."""
import ctypes as C, struct, sys
L = C.CDLL('@PM64_PROVER@/model/bin/cworld.so')
L.cw_load(b'@PM64_PROVER@/proof/data/kzn18_world.txt')
f = C.c_float
def nxt(v, k=1):
    i = struct.unpack('<i', struct.pack('<f', v))[0]; i = i - k if v < 0 else i + k
    return struct.unpack('<f', struct.pack('<i', i))[0]
def push(x, y, z, air):
    ox, oz = f(), f(); L.cw_push2(f(x), f(y), f(z), air, C.byref(ox), C.byref(oz)); return ox.value, oz.value
y = f(float(sys.argv[1])).value; z = f(float(sys.argv[2])).value; x0 = f(float(sys.argv[3])).value; n = int(sys.argv[4])
x = x0; cracks = []
for k in range(n):
    ox, oz = push(x, y, z, 1)
    if oz == z and ox == x: cracks.append(x)
    x = nxt(x, -1)   # toward larger x (x negative: decreasing |x| ... )
print('y %r z %r: scanned %d x floats from %r: %d unpushed' % (y, z, n, x0, len(cracks)))
for c in cracks[:10]: print('  crack x = %r (%s)' % (c, float.hex(c)))
