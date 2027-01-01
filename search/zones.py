"""Static camera-yaw check per room: every camera zone's settings (gZoneCollisionData, JP 0x800D91B0) read from RAM;
boomYaw computed with the core's compiled atan2 for the constant-yaw control types."""
import sys, struct, json, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
lib = C.CDLL(PM + 'build/pmcore.so'); lib.atan2.restype = C.c_float; lib.atan2.argtypes = [C.c_float] * 4
TYPES = {0: 'FIXED_ORIENTATION', 1: 'LOOK_AT_POINT', 2: 'CONSTRAIN_TO_LINE', 3: 'FOLLOW_PLAYER', 4: 'FIXED_POS_AND_ORIENTATION',
         5: 'LOOK_AT_POINT_CONSTRAIN_TO_LINE', 6: 'CONSTRAIN_BETWEEN_POINTS'}
for tag in sys.argv[1:]:
    R = Rec(tag); img = R.image(0)
    rd = lambda a: struct.unpack('>I', img[a & 0x7FFFFF:(a & 0x7FFFFF) + 4])[0]
    rf = lambda a: struct.unpack('>f', img[a & 0x7FFFFF:(a & 0x7FFFFF) + 4])[0]
    zd = 0x800D91B0; cl = rd(zd + 4); n = struct.unpack('>h', img[(zd + 12) & 0x7FFFFF:(zd + 14) & 0x7FFFFF])[0]
    seen = {}
    for i in range(n):
        c = cl + 0x1C * i; cs = rd(c + 0x10); ntri = struct.unpack('>h', img[(c + 10) & 0x7FFFFF:(c + 12) & 0x7FFFFF])[0]
        if cs in seen: seen[cs][1].append(i); continue
        if cs in (0, 0xFFFFFFFF, 0xFFFFFFFE) or not (0x80000000 <= cs < 0x80800000): seen[cs] = (dict(settings=hex(cs)), [i]); continue
        t = rd(cs); Ax, Ay, Az, Bx, By, Bz = [rf(cs + 12 + 4 * k) for k in range(6)]
        d = dict(settings=hex(cs), type=TYPES.get(t, t), boomLength=rf(cs + 4), boomPitch=rf(cs + 8), A=(Ax, Ay, Az), B=(Bx, By, Bz),
                 viewPitch=rf(cs + 0x24), flag=rd(cs + 0x28))
        if t in (0, 2, 4): d['boomYaw'] = lib.atan2(0, 0, Bx - Ax, Bz - Az)
        if t == 6: d['boomYaw'] = lib.atan2(0, 0, Bz - Az, -(Bx - Ax))
        seen[cs] = (d, [i])
    print(tag, 'zones', n)
    for cs, (d, ids) in seen.items(): print('   ', d, 'zone colliders', ids)
    camf = {f[0]: f for f in Core().fields()}
