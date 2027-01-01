import sys, struct; sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
R = Rec('ice')
rd = lambda im, a: struct.unpack('>I', im[a & 0x7FFFFF:(a & 0x7FFFFF) + 4])[0]
prev = None
for k in range(0, 900):
    im = R.image(k); evt = rd(im, JP['wPartnerCurrentScript']['addr'])
    v = (hex(evt), hex(rd(im, evt + 348)) if evt else 0, hex(rd(im, evt + 128)) if evt else 0, im[(evt & 0x7FFFFF)] if evt else -1, im[(evt+5) & 0x7FFFFF] if evt else -1, im[(evt+2) & 0x7FFFFF] if evt else -1)
    if v != prev: print(k, 'evt', v[0], 'firstLine', v[1], 'callFn', v[2], 'state', v[3], 'blocked', v[4], 'op', v[5])
    prev = v
