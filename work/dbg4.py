import sys, struct; sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
R = Rec('ice'); c = Core(); img = R.image(0); c.load(img, True); c.setup_partner(img)
F = {f[0]: f for f in c.fields()}
def get(img, n):
    _, a, s, k = F[n]; return fval(img[a & 0x7FFFFF:(a & 0x7FFFFF) + s], k, s)
names = sys.argv[2].split(',')
for k in range(1, int(sys.argv[1]) + 1):
    b, x, y = R.inputs[k - 1]; c.step(b, x, y)
    emu = R.image(k); cs = c.store(emu)
    print(k, ' '.join('%s=%s/%s' % (n.split('.')[-1], get(cs, n), get(emu, n)) for n in names))
