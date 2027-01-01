import sys; sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
R = Rec('ice'); c = Core(); img = R.image(0); c.load(img, True); c.setup_partner(img)
for k in range(1, 1060):
    p = R.image(k - 1); c.load(p, False); c.setup_partner(p); b, x, y = R.inputs[k - 1]; c.step(b, x, y)
print('ok')
