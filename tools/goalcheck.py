"""Free run the core along a recorded route and report, per frame, the model checks the search uses: trigger
activation (goal), the kzn_18 sentinel predicate, the camera-yaw invariant, MXCSR exception flags, flagged stubs.
usage: goalcheck.py <tag> [first_k]"""
import sys, os, ctypes as C
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pmcore import *
from pmsearch import SO
tag = sys.argv[1]
R = Rec(tag); c = Core(); im = R.image(0); c.load(im, True); c.setup_partner(im)
L = C.CDLL(SO); L.pms_step_checked.restype = C.c_uint
L.pms_step_checked.argtypes = [C.c_uint, C.c_int, C.c_int, C.POINTER(C.c_int), C.POINTER(C.c_int)]
L.pms_goal.argtypes = [C.c_int, C.POINTER(C.c_float)]
print('triggers loaded:', C.c_int.in_dll(c.lib, 'pmc_num_triggers').value, 'zones:', C.c_int.in_dll(c.lib, 'pmc_num_zones').value,
      'cam precondition:', C.c_int.in_dll(c.lib, 'pmc_cam_pre').value)
tn = (C.c_uint * 64).in_dll(c.lib, 'pmc_trig_n64'); te = (C.c_uint * 64).in_dll(c.lib, 'pmc_trig_evt')
import struct
for i in range(64):
    if tn[i]:
        a = tn[i]; fl, var, col = struct.unpack('>III', im[a & 0x7FFFFF:(a & 0x7FFFFF) + 12])
        print('  trigger %d at %08x flags %08x collider %d evt %08x' % (i, a, fl, col, te[i]))
p = (C.c_float * 8)()
first = {}
trig, cam = C.c_int(), C.c_int()
fpu_frames = []
for k in range(1, R.n):
    b, x, y = R.inputs[k - 1]
    m = L.pms_step_checked(harness_to_n64_buttons(b), x, y, C.byref(trig), C.byref(cam))
    ev = []
    if trig.value: ev.append('trigger%d' % (trig.value - 1))
    if L.pms_goal(4, p): ev.append('sentinel')
    if cam.value: ev.append('cam%d' % cam.value)
    if m & 0x1F: ev.append('fpu%02x' % (m & 0x3F)); fpu_frames.append(k)
    if m >> 8: ev.append('stub%d' % (m >> 8))
    for e in ev: first.setdefault(e, k)
print(tag, 'frames', R.n - 1, 'first frame of each event:', first)
print('fpu exception frames:', len(fpu_frames), fpu_frames[:20])
