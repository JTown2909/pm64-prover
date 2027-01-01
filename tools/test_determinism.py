"""Determinism + canonical-state checks:
1. run the ice route (855 frames) twice from a saved state -> identical hash sequence;
2. for frames 0..855, canon(core after free run) == canon(core loaded from the emulator frame) (the canonical
   encoding covers exactly what was validated);
3. hash of a state is the same in a fresh process (printed for the last frame)."""
import sys, os, ctypes as C
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pmcore import *
R = Rec('ice'); c = Core(); img = R.image(0); c.load(img, True); c.setup_partner(img); c.canon_setup()
s0 = c.save(); N = 855
def run():
    c.restore(s0); hs = [c.hash()]
    for k in range(N):
        b, x, y = R.inputs[k]; c.step(harness_to_n64_buttons(b), x, y); hs.append(c.hash())
    return hs
h1 = run(); h2 = run()
print('repeatable:', h1 == h2, 'distinct states:', len(set(h1)), 'of', len(h1), 'canon bytes:', len(c.canon()))
# (one shared library instance per process: the free-running state is saved/restored around each emulator load)
c.restore(s0); bad = []; cur = c.save()
for k in range(N + 1):
    c.restore(cur)
    if k: b, x, y = R.inputs[k - 1]; c.step(harness_to_n64_buttons(b), x, y)
    a = c.canon(); cur = c.save()
    im = R.image(k); c.load(im, False); c.setup_partner(im); b_ = c.canon()
    if a != b_:
        diffs = [i for i in range(min(len(a), len(b_))) if a[i] != b_[i]] if len(a) == len(b_) else [-1]
        names = set()
        for i in diffs:
            v, e, f = C.c_int(), C.c_int(), C.c_int()
            if c.lib.pmc_canon_locate(i, C.byref(v), C.byref(e), C.byref(f)) == 0:
                fl = c.lib.pmc_fields(v.value); names.add('%s[%d].%s' % (c.names[v.value] if v.value < c.nvars else 'partnerNpc', e.value, fl[f.value].name.decode()))
            else: names.add('extra@%d' % i)
        bad.append((k, sorted(names)))
print('canon(core) == canon(emulator) on', N + 1 - len(bad), 'of', N + 1, 'frames; first mismatches', bad[:3])
from collections import Counter
print('mismatching fields over all frames:', Counter(n for k, ns in bad for n in ns).most_common(20))
print('final hash', hex(h1[-1]))
