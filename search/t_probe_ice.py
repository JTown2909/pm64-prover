import sys, ctypes as C
sys.path.insert(0,'@PM64_PROVER@/tools')
from pmsearch import *
c, R = start_from_rec('ice_resp', 225 + 119)
s = Search(c, '@PM64_PROVER@/search/run_t', 1)
L = s.L; L.pms_probe.argtypes = [C.c_uint, C.c_int, C.c_int, C.POINTER(C.c_int), C.POINTER(C.c_ulong)]
up = C.c_int.in_dll(c.lib, 'pmc_upi_zeroed'); pz = C.c_int.in_dll(c.lib, 'pmc_pab_zeroed')
st = c.save()
for f in range(120, 146):
    b, x, y = R.inputs[225 + f - 1]
    sens = C.c_int(); ips = (C.c_ulong * 16)()
    c.restore(st); n = L.pms_probe(0, 41, -37, C.byref(sens), ips)
    # buttons: do successors for the 6 buttons differ (beyond prevButtons)?  (informational)
    print('frame', f, 'stick-sensitive', sens.value, 'player copy zeroed', up.value, 'partner copy zeroed', pz.value, 'traps', n, 'summary', s.summary(1) if False else '')
    c.restore(st); c.step(harness_to_n64_buttons(b), x, y); st = c.save()
