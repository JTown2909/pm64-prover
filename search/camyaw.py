import sys, struct
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
c = Core()
F = {f[0]: f for f in c.fields()} if False else None
for tag in sys.argv[1:]:
    R = Rec(tag); img = R.image(0); c.load(img, True)
    fl = {f[0]: f for f in c.fields()}
    keys = ['gCameras[0].curYaw', 'gCameras[0].mode', 'gCameras[0].updateMode', 'gCameras[0].interpYaw' ]
    keys = [k for k in keys if k in fl]
    vals = {}
    for k in range(R.n):
        im = R.image(k)
        for key in keys:
            a, sz, kind = fl[key][1], fl[key][2], fl[key][3]
            v = im[a & 0x7FFFFF:(a & 0x7FFFFF) + sz]
            vals.setdefault(key, {}).setdefault(v.hex(), []).append(k)
    for key in keys:
        print(tag, key, {h: (fval(bytes.fromhex(h), fl[key][3], fl[key][2]), len(v), v[0], v[-1]) for h, v in vals[key].items()})
