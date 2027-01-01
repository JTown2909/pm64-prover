import sys, struct; sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
for tag in ['kzn_comm', 'kzn_leg']:
    R = Rec(tag); c = Core(); img = R.image(0); c.load(img, True)
    F = {f[0]: f for f in c.fields()}
    def get(img, n):
        _, a, s, k = F[n]; return fval(img[a & 0x7FFFFF:(a & 0x7FFFFF) + s], k, s)
    cd = [k for k, i in enumerate(R.inputs) if i[0] == 0x400][0] + 1
    for k in [cd - 1, cd + 14, cd + 16, cd + 25, R.n - 23]:
        im = R.image(k)
        print(tag, k, 'mario', [round(get(im, 'gPlayerStatus.pos.' + a), 2) for a in 'xyz'], 'laki', [round(get(im, 'partnerNpc.pos.' + a), 2) for a in 'xyz'], 'face', round(get(im, 'gPlayerStatus.spriteFacingAngle'), 1), 'ability', get(im, 'world_lakilester_AbilityState'))
