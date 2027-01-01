import sys, ctypes as C
sys.path.insert(0,'@PM64_PROVER@/tools')
from pmsearch import *
c, R = start_from_rec('kzn_comm', 244)
L = C.CDLL(SO); L.pms_summary.argtypes = [C.POINTER(C.c_float), C.POINTER(C.c_int)]
seq = [(0x0004, 0, 0)] + [(0, 0, 0)] * 45
for k, (b, x, y) in enumerate(seq):
    c.step(b, x, y); f = (C.c_float * 8)(); n = (C.c_int * 8)(); L.pms_summary(f, n)
    print(k + 1, 'mario', [round(v, 1) for v in f[0:3]], 'laki', [round(v, 1) for v in f[3:6]], 'act', n[0], 'pas', n[1], 'ride', n[2])
