import sys, struct; sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
tag = sys.argv[1]
R = Rec(tag); c = Core(); img = R.image(0); c.load(img, True)
F = {f[0]: f for f in c.fields()}
def get(img, n):
    _, a, s, k = F[n]; return fval(img[a & 0x7FFFFF:(a & 0x7FFFFF) + s], k, s)
prev = None
for k in range(R.n):
    im = R.image(k)
    v = (get(im, 'gPlayerStatus.actionState'), get(im, 'gPartnerStatus.partnerActionState'), get(im, 'world_lakilester_AbilityState'))
    if v != prev:
        print(k, 'act/pas/abil', v, 'pos', [round(get(im, 'gPlayerStatus.pos.' + a), 1) for a in 'xyz'], 'tia', get(im, 'gPlayerStatus.timeInAir'), 'laki', [round(get(im, 'partnerNpc.pos.' + a), 1) for a in 'xyz'])
    prev = v
