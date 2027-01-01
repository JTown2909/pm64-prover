import sys, os, struct, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
tag, K = sys.argv[1], int(sys.argv[2])
R = Rec(tag); c = Core(); im = R.image(0); c.load(im, True); c.setup_partner(im)
for k in range(1, K + 1):
    b, x, y = R.inputs[k - 1]; c.step(harness_to_n64_buttons(b), x, y)
    out = c.store(R.image(k))
    if k >= K - 1:
        for (name, a, size, kind) in c.fields():
            if kind == 2 and size == 4:
                v = struct.unpack('>I', out[a & 0x7FFFFF:(a & 0x7FFFFF) + 4])[0]
                if (v & 0x7F800000) == 0 and (v & 0x7FFFFF): print(k, name, hex(v), struct.unpack('>f', struct.pack('>I', v))[0])
