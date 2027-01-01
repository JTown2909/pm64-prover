import sys, struct
sys.path.insert(0, '../tools')
from pmcore import *
R = Rec('kzn_comm'); img = R.image(0)
rd = lambda a: struct.unpack('>I', img[a & 0x7FFFFF:(a & 0x7FFFFF) + 4])[0]
for a in range(0x80113040, 0x80113120, 4): print(hex(a), '%08x' % rd(a))
ps = rd(0x80113098)
print('Mario1 data', hex(ps), [hex(rd(ps + 4 * i)) for i in range(8)])
cl = 0x80371290
print('complist', [hex(rd(cl + 4 * i)) for i in range(20)])
