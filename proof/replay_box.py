"""Emulator replay of a box trajectory: the 'box' route prefix (position set + recorded inputs to frame ROOT), then the
trajectory's inputs (N64 button layout).  Records a validation recording TAG (same format as record.py)."""
import sys, os, json
sys.path.insert(0, '@PM64_PROVER@/tools')
sys.argv_save = sys.argv[:]; sys.argv = [sys.argv[0]]
import record as RC
sys.argv = sys.argv_save
esc = json.load(open(sys.argv[1])); tag = sys.argv[2]; nfr = int(sys.argv[3])
root, ins = esc['root'], esc['inputs']
base = json.load(open(RC.PM + 'work/box.meta.json'))['inputs'][:root]
e = RC.boot('kzn_18', 1, story=51)
for i in range(30): e.step(0, 0, 0, 2)
e.wf32(RC.PLAYER + 0x28, -318); e.wf32(RC.PLAYER + 0x2C, 25); e.wf32(RC.PLAYER + 0x30, -30)
n = RC.partner_npc(e); e.wf32(n + 0x38, -300); e.wf32(n + 0x3C, 40); e.wf32(n + 0x40, -30)
r = RC.Recorder(e, tag)
for (b, x, y) in base: RC._fstep(r, b, x, y)
for k in range(nfr):
    b, x, y = ins[3 * k:3 * k + 3]
    RC._fstep(r, ((b & 0xFF) << 8) | (b >> 8), x, y)
pp = [e.f32(RC.PLAYER + 0x28), e.f32(RC.PLAYER + 0x2C), e.f32(RC.PLAYER + 0x30)]
lk = [e.f32(n + 0x38), e.f32(n + 0x3C), e.f32(n + 0x40)]
print('EMU_FINAL', json.dumps(dict(mario=pp, laki=lk, where=list(RC.where(e)))))
r.save(dict(route='box prefix to frame %d + trajectory %s (%d frames)' % (root, sys.argv[1], nfr), where=list(RC.where(e)), final=dict(mario=pp, laki=lk)))
