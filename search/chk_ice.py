import sys, json, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
import validate
from pmsearch import *
tag, pred = sys.argv[1], sys.argv[2]
r = validate.run(tag, 'free', verbose=1)
R = Rec(tag); c = Core(); L = C.CDLL(SO); L.pms_summary.argtypes = [C.POINTER(C.c_float), C.POINTER(C.c_int)]
land = None
for f in range(121, 150):
    im = R.image(225 + f); c.load(im, False); c.setup_partner(im)
    x = (C.c_float * 8)(); n = (C.c_int * 8)(); L.pms_summary(x, n)
    if n[0] == 10 or (n[0] in (0, 1, 2) and n[1] == 0): land = (f, x[0], x[1], x[2]); break
if land is None: out = 'no landing'
elif abs(land[2] + 20) < 0.5 and land[1] < -187 and land[3] > -20: out = 'OOB(%.2f,%.2f)' % (land[1], land[3])
else: out = 'inbounds(%.1f,%.1f,%.1f)' % (land[1], land[2], land[3])
print(json.dumps(dict(tag=tag, frames=r['frames'], first_divergence=r['first_divergence'], emulator=out, core_prediction=pred, agree=out == pred)))
