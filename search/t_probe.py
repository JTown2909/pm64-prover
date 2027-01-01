import sys, ctypes as C, subprocess
sys.path.insert(0,'@PM64_PROVER@/tools')
from pmsearch import *
c, R = start_from_rec('kzn_comm', 244)
s = Search(c, '@PM64_PROVER@/search/run_t', 1)
L = s.L; L.pms_probe.argtypes = [C.c_uint, C.c_int, C.c_int, C.POINTER(C.c_int), C.POINTER(C.c_ulong)]
print('allowed', [(hex(a), hex(b)) for a, b in allowed_ranges(c.lib)])
out = subprocess.run(['nm', '-S', '--defined-only', PM + 'build/pmcore.so'], capture_output=True, text=True).stdout
syms = []
for l in out.split('\n'):
    p = l.split()
    if len(p) == 4 and p[2] in 'tT': syms.append((int(p[0], 16), int(p[1], 16), p[3]))
base = C.cast(c.lib.pmc_step, C.c_void_p).value - [a for a, n, nm in syms if nm == 'pmc_step'][0]
def where(ip):
    for a, n, nm in syms:
        if a <= ip - base < a + n: return nm
    return '?'
st = c.save()
for k, (b, x, y) in enumerate([(0, 41, -37), (0x0004, 41, -37)] + [(0, 41, -37)] * 6):
    sens = C.c_int(); ips = (C.c_ulong * 16)()
    c.restore(st); n = L.pms_probe(b, x, y, C.byref(sens), ips)
    print('frame', k, 'button', hex(b), 'traps', n, 'sensitive', sens.value, [where(ips[i]) for i in range(16) if ips[i]][:6])
    st = c.save()
