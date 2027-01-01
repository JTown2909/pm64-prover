"""Emulator replay check: (1) core free run from frame 0 of the replay recording is bit-exact up to the first goal event
(validate.run); (2) emulator outcome at frame K0 + k: Laki x (clip = x > 440)."""
import sys, json, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
import validate
from pmsearch import *
tag = sys.argv[1]; K = int(sys.argv[2]); pred = sys.argv[3]
r = validate.run(tag, 'free', verbose=1)
R = Rec(tag); c = Core(); L = C.CDLL(SO); L.pms_summary.argtypes = [C.POINTER(C.c_float), C.POINTER(C.c_int)]
out = {}
for k in (K, K + 2, R.n - 1):
    im = R.image(k); c.load(im, False); c.setup_partner(im)
    f = (C.c_float * 8)(); n = (C.c_int * 8)(); L.pms_summary(f, n)
    out[k] = [round(v, 2) for v in f[:6]]
clip = out[K][3] > 440
print(json.dumps(dict(tag=tag, frames=r['frames'], first_divergence=r['first_divergence'], report=str(r['report'][:1])[:300],
                      emulator_laki_x_at_goal_frame=out[K][3], emulator_clip=clip, predicted=pred, agree=(clip == (pred == 'clip')), pos=out)))
