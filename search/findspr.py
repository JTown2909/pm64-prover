import sys, json, zlib, struct
sys.path.insert(0, '../tools')
from pmcore import *
R = Rec('kzn_comm'); img = R.image(0)
ps = JP['gPlayerStatus']['addr']
c = Core(); fl = [f for f in c.fields() if f[0] in ('gPlayerStatus.trueAnimation', 'gPlayerStatus.animNotifyValue', 'gPlayerStatus.anim')]
print(fl)
rd = lambda a: struct.unpack('>I', img[a & 0x7FFFFF:(a & 0x7FFFFF) + 4])[0]
ta = rd([f for f in fl if f[0] == 'gPlayerStatus.trueAnimation'][0][1])
print('trueAnimation %x' % ta)
for o in range(0, 0x800000 - 12, 4):
    if struct.unpack('>I', img[o + 4:o + 8])[0] == ta:
        p = struct.unpack('>I', img[o:o + 4])[0]
        if 0x80000000 <= p < 0x80800000: print(hex(0x80000000 + o), hex(p), struct.unpack('>i', img[o + 8:o + 12])[0])
