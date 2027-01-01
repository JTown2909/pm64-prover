import sys, struct; sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
R = Rec('ice'); c = Core(); img = R.image(0); c.load(img, True)
F = {f[0]: f for f in c.fields()}
def get(img, n):
    _, a, s, k = F[n]; return fval(img[a & 0x7FFFFF:(a & 0x7FFFFF) + s], k, s)
for k in range(0, 12):
    im = R.image(k)
    print(k, R.inputs[k - 1] if k else None, get(im, 'gGameStatus.stickX[0]'), get(im, 'gGameStatus.stickY[0]'), get(im, 'gPlayerStatus.stickAxis[0]'), get(im, 'ContPadData.stick_x'), get(im, 'gGameStatus.frameCounter'), round(get(im, 'gPlayerStatus.pos.x'), 3), get(im,'gPlayerStatus.actionState'))
