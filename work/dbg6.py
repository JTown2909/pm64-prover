import sys; sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
R = Rec('ice'); c = Core(); img = R.image(0); c.load(img, True)
F = {f[0]: f for f in c.fields()}
def get(img, n):
    _, a, s, k = F[n]; return fval(img[a & 0x7FFFFF:(a & 0x7FFFFF) + s], k, s)
prev = None
for k in range(0, R.n):
    im = R.image(k)
    v = tuple(get(im, n) for n in ['NextPartnerCommand', 'PartnerCommand.0', 'PartnerCommandState', 'gPartnerStatus.partnerActionState', 'gPartnerStatus.actingPartner', 'world_lakilester_AbilityState', 'world_lakilester_MountState', 'gPlayerStatus.actionState', 'gGameStatus.frameCounter'])
    if prev is None or v[:8] != prev[:8]: print(k, v)
    prev = v
