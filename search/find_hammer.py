import sys, struct, ctypes as C
sys.path.insert(0,'@PM64_PROVER@/tools')
from pmcore import *
R = Rec('kzn_comm'); c = Core(); im = R.image(0); c.load(im, True); c.setup_partner(im)
hh = (C.c_uint32 * 8).in_dll(c.lib, 'D_802B6E90')
found = {}
for k in range(1, 250):
    b, x, y = R.inputs[k - 1]; c.step(harness_to_n64_buttons(b), x, y)
    if hh[6] == 0: continue   # timer
    pat = b''.join(struct.pack('>I', v) for v in hh)
    img = R.image(k); lo = 0x802B6000 & 0x7FFFFF
    i = img.find(pat, lo, lo + 0xA000)
    if i >= 0: found[k] = hex(0x80000000 + i)
print(found)
