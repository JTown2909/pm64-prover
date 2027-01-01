import sys, os, ctypes as C, struct, math, json
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
c, R = start_from_rec('box', 90)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
f = C.c_float; ox, oz = f(), f()
def nxt(v): b = struct.unpack('<i', struct.pack('<f', v))[0]; return struct.unpack('<f', struct.pack('<i', b - 1 if v < 0 else b + 1))[0]
cnt = 0; worst = 99; wp = None
for y in [25.2890625, 25.28906, 25.2891]:
    x = -359.50195
    while x <= -359.50003:
        L.conc_dismount(f(x), f(y), f(-58.374), f(0.1428), f(0.0), 0, C.byref(ox), C.byref(oz))
        m = margin(ox.value, oz.value)
        if m < worst: worst, wp = m, (f(x).value, f(y).value, ox.value, oz.value)
        if m < 9.0: cnt += 1
        x = f(x).value; x = -abs(x); x = struct.unpack('<f', struct.pack('<i', struct.unpack('<i', struct.pack('<f', x))[0] - 1))[0]
print('points with margin < 9 after the dismount frame:', cnt, 'worst', worst, wp)
