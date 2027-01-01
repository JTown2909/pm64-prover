import sys; sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
import numpy as np
R = Rec('ice'); e = 0x803169b0
a = np.frombuffer(R.image(224)[e & 0x7FFFFF:(e & 0x7FFFFF) + 0x168], dtype='>u4'); b = np.frombuffer(R.image(230)[e & 0x7FFFFF:(e & 0x7FFFFF) + 0x168], dtype='>u4')
for i in range(len(a)):
    if a[i] != b[i]: print(hex(4 * i), '%08x %08x' % (a[i], b[i]))
print(R.regions)
