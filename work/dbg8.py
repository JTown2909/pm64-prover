import sys, struct; sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
R = Rec(sys.argv[1]); c = Core(); img = R.image(0); c.load(img, True)
F = {f[0]: f for f in c.fields()}
def get(img, n):
    _, a, s, k = F[n]; return fval(img[a & 0x7FFFFF:(a & 0x7FFFFF) + s], k, s)
seen = {}
for k in range(0, R.n):
    im = R.image(k)
    for n in ['gPlayerStatus.anim', 'gPlayerStatus.trueAnimation', 'partnerNpc.curAnim']:
        v = get(im, n) & 0xFFFFFFFF
        seen.setdefault((n, v), k)
for (n, v), k in sorted(seen.items(), key=lambda x: x[1]): print(n, hex(v), 'first at', k, 'act', get(R.image(k), 'gPlayerStatus.actionState'))
