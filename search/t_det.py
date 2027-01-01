import sys, ctypes as C
sys.path.insert(0,'@PM64_PROVER@/tools')
from pmcore import *
tag, K = sys.argv[1], int(sys.argv[2])
R = Rec(tag); c = Core(); im = R.image(0); c.load(im, True); c.setup_partner(im); c.canon_setup()
for k in range(K):
    b, x, y = R.inputs[k]; c.step(harness_to_n64_buttons(b), x, y)
st = c.save()
runs = []
for rep in range(3):
    c.restore(st); cs = []
    for j in range(4):
        b, x, y = R.inputs[K + j]; c.step(harness_to_n64_buttons(b), x, y); cs.append(c.canon())
    runs.append(cs)
print('repeat 1==2', runs[0] == runs[1], '2==3', runs[1] == runs[2])
for j in range(4):
    if runs[0][j] != runs[1][j]:
        d = [i for i in range(len(runs[0][j])) if runs[0][j][i] != runs[1][j][i]]
        names = set()
        for i in d:
            v, e, f = C.c_int(), C.c_int(), C.c_int()
            if c.lib.pmc_canon_locate(i, C.byref(v), C.byref(e), C.byref(f)) == 0:
                fl = c.lib.pmc_fields(v.value); names.add('%s[%d].%s' % (c.names[v.value] if v.value < c.nvars else 'partnerNpc', e.value, fl[f.value].name.decode()))
            else: names.add('extra@%d' % i)
        print('frame +', j + 1, sorted(names)[:10]); break
fl = [f for f in c.fields() if f[0] == 'gPlayerStatus.flags'][0]
for rep in range(3):
    c.restore(st); b, x, y = R.inputs[K]; c.step(harness_to_n64_buttons(b), x, y)
    out = c.store(R.image(K + 1)); a = fl[1] & 0x7FFFFF
    print('run', rep, 'flags', out[a:a + 4].hex(), 'emulator', R.image(K + 1)[a:a + 4].hex())
print('---')
for rep in range(3):
    c.restore(st); row = []
    for j in range(4):
        b, x, y = R.inputs[K + j]; c.step(harness_to_n64_buttons(b), x, y)
        out = c.store(R.image(K + 1 + j)); a = fl[1] & 0x7FFFFF; row.append(out[a:a + 4].hex())
    print('rep', rep, row, 'inputs', R.inputs[K:K + 4])
print('emu', [R.image(K + 1 + j)[(fl[1] & 0x7FFFFF):(fl[1] & 0x7FFFFF) + 4].hex() for j in range(4)])
