import sys, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
import os; os.environ.setdefault('PMC_SHM', '/dev/shm/pmcore3/')
from pmsearch import *
c, R = start_from_rec(sys.argv[1], int(sys.argv[2]))
D = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/dumpworld.so')
print(D.pmcdump_world(sys.argv[3].encode()))
