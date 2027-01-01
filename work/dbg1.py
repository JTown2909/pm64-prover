import sys; sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
R = Rec('ice'); c = Core(); img = R.image(0); c.load(img, True); c.setup_partner(img)
b, x, y = R.inputs[0]; c.step(b, x, y); print('ok')
