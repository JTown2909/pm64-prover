"""Throughput: frames/second of the core (camera held constant, no oracles), single process and N processes.
Workload: the Ice Staircase route inputs from frame 0 (855 in-room frames), restored from a saved state each pass."""
import sys, os, time, ctypes as C, multiprocessing as mp
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pmcore import *
def prep(tag='ice', n=855):
    R = Rec(tag); c = Core(); img = R.image(0); c.load(img, True); c.setup_partner(img)
    ins = (C.c_uint * n)(*[(harness_to_n64_buttons(b) | ((x & 0xFF) << 16) | ((y & 0xFF) << 24)) for (b, x, y) in R.inputs[:n]])
    return c, c.save(), ins, n
def worker(secs, q):
    c, s0, ins, n = prep(); t0 = time.time(); frames = 0
    while time.time() - t0 < secs:
        c.restore(s0); c.lib.pmc_run(ins, n); frames += n
    q.put(frames / (time.time() - t0))
if __name__ == '__main__':
    secs = float(sys.argv[1]) if len(sys.argv) > 1 else 5
    c, s0, ins, n = prep()
    t0 = time.time(); k = 0
    while time.time() - t0 < secs: c.restore(s0); c.lib.pmc_run(ins, n); k += 1
    dt = time.time() - t0; print('single process: %.0f frames/s (%d passes of %d frames)' % (k * n / dt, k, n))
    t0 = time.time(); k = 0
    while time.time() - t0 < secs: c.restore(s0); k += 1
    print('restore only: %.0f /s (state %d bytes)' % (k / (time.time() - t0), c.ssize))
    for P_ in (4,):
        q = mp.Queue(); ps = [mp.Process(target=worker, args=(secs, q)) for i in range(P_)]
        [p.start() for p in ps]; r = [q.get() for p in ps]; [p.join() for p in ps]
        print('%d processes: %.0f frames/s total (%s)' % (P_, sum(r), ' '.join('%.0f' % x for x in r)))
