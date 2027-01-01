import sys, struct, ctypes as C; sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
R = Rec('ice'); img = R.image(0)
rd = lambda a: struct.unpack('>I', img[a & 0x7FFFFF:(a & 0x7FFFFF) + 4])[0]
rh = lambda a: struct.unpack('>h', img[a & 0x7FFFFF:(a & 0x7FFFFF) + 2])[0]
cd = 0x800B42C0; verts, cl, ab, n = rd(cd), rd(cd+4), rd(cd+8), rh(cd+12)
print('verts %x colliders %x aabbs %x n %d' % (verts, cl, ab, n))
vs = set(); tts = []
for i in range(n):
    c = cl + 0x1C*i; nt = rh(c+0xA); tt = rd(c+0xC); tts.append((tt, nt))
    for t in range(nt):
        for k in range(3): vs.add(rd(tt + 0x40*t + 4*k))
print('verts used', len(vs), hex(min(vs)), hex(max(vs)), 'tri tables', hex(min(t for t, n in tts if n)), hex(max(t + 0x40*n for t, n in tts)))
print('ntri', sum(n for t, n in tts))
c = Core(); c.load(img, True)
print(c.lib.pmc_num_colliders if False else '', C.c_int.in_dll(c.lib, 'pmc_num_tris').value, C.c_int.in_dll(c.lib, 'pmc_num_verts').value, C.c_int.in_dll(c.lib,'pmc_unmapped_ptrs').value, C.c_char_p.in_dll(c.lib,'pmc_last_unmapped').value)
w = (C.c_char_p * 64).in_dll(c.lib, 'pmc_unmapped_what'); v = (C.c_uint * 64).in_dll(c.lib, 'pmc_unmapped_val')
print([(w[i], hex(v[i])) for i in range(64) if w[i]])
