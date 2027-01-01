import sys, struct; sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
import numpy as np
R = Rec('ice')
lo, hi = 0x8010C900, 0x8010D400
ser = np.array([np.frombuffer(R.image(k)[lo & 0x7FFFFF:hi & 0x7FFFFF], dtype='>u4') for k in range(215, 260)])
for i in range(ser.shape[1]):
    col = ser[:, i]
    if len(set(col)) > 1 and max(col) < 20: print(hex(lo + 4 * i), list(col))
