import sys, os, struct
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
c, R = start_from_rec('box', 90)
import ctypes as C
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
buf = (C.c_float * 16)(); z = (C.c_int * 3)(0, 0, 0)
for k in [0, 1, 30, 60, 90, 120, 160, 200, 240, 280, 320, 360, 400, 471, 561, 681, 711]:
    im = R.image(k); c.load(im, False); c.setup_partner(im)
    # read without stepping: use traj with 0 frames? step one neutral frame instead and report
    L.traj(z, 1, buf)
    print(k, 'after 1 neutral frame: mario %.1f %.1f %.1f laki %.1f %.1f moveY %.1f mount %d abil %d spd %.2f' % (buf[0], buf[1], buf[2], buf[5], buf[6], buf[7], buf[8], buf[9], buf[13]))
