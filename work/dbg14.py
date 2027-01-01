import sys, os; sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
R = Rec('ice'); c = Core(); img = R.image(0); c.load(img, True); c.setup_partner(img); c.canon_setup()
cur = c.save()
for k in range(1, 232):
    c.restore(cur); b, x, y = R.inputs[k - 1]; c.step(harness_to_n64_buttons(b), x, y); a = c.canon(); cur = c.save()
    if k >= 224:
        im = R.image(k); c.load(im, False); print(k, c.setup_partner(im)); b2 = c.canon()
        print(' core', a[4466:].hex()); print(' emu ', b2[4466:].hex())
