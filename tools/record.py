"""Record an emulator run one game frame at a time (game frame = gGameStatus.frameCounter change).
For every game frame k: the controller input that was active when the frame ran, and the RAM regions REGIONS
(big-endian bytes) after the frame.  Stored in /dev/shm/pmcore/<tag>.rec (zlib, xor-delta vs previous frame);
frame 0 = state at the start (before any recorded input), full 8 MB in <tag>.ram0.
usage: record.py <tag>   (route definitions below)"""
import sys, os, json, zlib, struct, pickle
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from emulib import *
import numpy as np, math
REGIONS = [(0x80070000, 0x800B8000), (0x800D9000, 0x80112000), (0x80150000, 0x80161000), (0x802B6000, 0x802C0000),
           (0x80300000, 0x80320000),  # general heap window (partner Npc, partner Evt scripts)
           (0x802D9000, 0x802DB000),  # evt/script_list.c BSS (gWorldScriptList, gCurrentScriptListPtr, UniqueScriptCounter)
           (0x80112000, 0x80114000)]  # sprite.c BSS (PlayerSprites, CurPlayerAnimInfo) [phase 2]
def snap_regions(e, regions):
    return b''.join(ram_bytes(e, lo, hi) for lo, hi in regions)
class Recorder:
    def __init__(self, e, tag):
        self.e, self.tag = e, tag
        self.inputs, self.blobs, self.vis, self.npcaddr = [], [], [], []
        self.prev = None; self.cur_in = (0, 0, 0); self.nvi = 0
        # heap objects: partner Npc (0x340) and the partner's current script (Evt, 0x168)
        npc = partner_npc(e) or 0; evt = e.u32(0x8010CF10 + 0xD0 - 0xD0 + 0x0) if False else 0
        self.regions = list(REGIONS) + ([(npc, npc + 0x340)] if npc and not (0x80300000 <= npc < 0x8031FCC0) else [])
        # player sprite component blocks (heap): (n+1) list words + n * 0x50 (phase 2: sprite system in the core)
        nc = e.u32(0x801130D0)
        for k in range(3):
            lst = e.u32(0x801130D8 + 12 * k)
            if lst and 0 < nc <= 16: self.regions.append((lst & ~3, (lst + 4 * (nc + 1) + 0x50 * nc + 3) & ~3))
        open(SH + tag + '.ram0', 'wb').write(zlib.compress(ram_bytes(e), 3))
        self._snap()
    def _snap(self):
        b = np.frombuffer(snap_regions(self.e, self.regions), dtype=np.uint8)
        d = b if self.prev is None else (b ^ self.prev)
        self.blobs.append(zlib.compress(d.tobytes(), 3)); self.prev = b
        self.npcaddr.append(partner_npc(self.e) or 0)
    def step(self, b=0, x=0, y=0, n=1):
        for i in range(n):
            c0 = fc(self.e)
            self.e.step(b, x, y, 1); self.nvi += 1
            if fc(self.e) != c0:
                self.inputs.append((b, x, y)); self.vis.append(self.nvi); self._snap()
    def save(self, meta):
        meta = dict(meta, regions=self.regions, inputs=self.inputs, vis=self.vis, npcaddr=self.npcaddr, nframes=len(self.inputs))
        pickle.dump(dict(meta=meta, blobs=self.blobs), open(SH + self.tag + '.rec', 'wb'))
        json.dump(meta, open(PM + 'work/' + self.tag + '.meta.json', 'w'))
        print('saved', self.tag, len(self.inputs), 'frames', sum(len(x) for x in self.blobs) // 1024, 'KB')

def route_ice(tag='ice'):
    """Ice Staircase Skip full route: icestair2/work/f1_inputlog.json replayed from the sam_10 entry-0 state"""
    e = boot('sam_10', 0, story=76)
    log = json.load(open(SS + 'icestair2/work/f1_inputlog.json'))
    r = Recorder(e, tag)
    for (b, x, y, n) in log['steps']: r.step(b, x, y, n)
    r.save(dict(route='icestair2 f1_inputlog.json from sam_10 entry 0 story 76', where=list(where(e))))
import nav as NAV
def route_ice_resp(tag='ice_resp', s120=(64, 64), s121=(64, 64), tail=60):
    """Ice Staircase respawn (icemenu t8 setup): logged route up to the clip C-down (frame 0), neutral frames 1-119
    (no stick during the fall), stick s120 / s121 on frames 120 / 121, then neutral.  Frame f = game frame 225 + f."""
    e = boot('sam_10', 0, story=76)
    log = json.load(open(SS + 'icestair2/work/f1_inputlog.json'))['steps']
    ic = next(i for i, st in enumerate(log) if st[0] & 0x0400)
    r = Recorder(e, tag)
    for (b, x, y, n) in log[:ic]: r.step(b, x, y, n)
    _fstep(r, 0x0400)
    for f in range(1, 120): _fstep(r)
    _fstep(r, 0, *s120); _fstep(r, 0, *s121)
    for f in range(tail): _fstep(r)
    r.save(dict(route='ice respawn: log to C-down, neutral 1-119, stick %s %s on 120/121, neutral' % (s120, s121), where=list(where(e))))
def _fstep(r, b=0, sx=0, sy=0):
    # one game frame (as pwlib.fstep): step VIs until gGameStatus.frameCounter changes
    c0 = fc(r.e); n = 0
    while True:
        r.step(b, sx, sy, 1); n += 1
        if fc(r.e) != c0 or n > 10: return
def _go(r, x, z, maxf, tol):
    for f in range(maxf):
        p = player(r.e)
        if math.hypot(p['x'] - x, p['z'] - z) < tol: return
        _fstep(r, 0, *NAV.stick_world(r.e, NAV.world_yaw_to(p, x, z)))
def route_kzn_comm(tag='kzn_comm'):
    """kzn_18 Peach Warp clip 1, community setup (pwclip RESULTS 3, t23.py): entry 0 story 51, walk to (200,-266), settle,
    right 18, spin, right 20, hammer with stick left, 10 neutral, C-down, then the fall (until the sentinel cutscene)"""
    e = boot('kzn_18', 0, story=51)
    for i in range(30): e.step(0, 0, 0, 2)
    r = Recorder(e, tag)
    _go(r, 190, -266, 600, 1.5); _go(r, 200, -266, 100, 1.0)
    for i in range(60): _fstep(r)
    seq = [(0, 90, 80)] * 18 + [(Z, 90, 80)] + [(0, 90, 80)] * 20 + [(B, 270, 80)] + [(0, None, 0)] * 10
    for (b, wy, mag) in seq:
        sx, sy = NAV.stick_world(e, wy, mag) if wy is not None else (0, 0); _fstep(r, b, sx, sy)
    _fstep(r, D_CBUTTON)
    for f in range(60): _fstep(r)
    r.save(dict(route='kzn_18 community Laki clip (pwclip t23.py) from entry 0 story 51', where=list(where(e))))
def route_kzn_leg(tag='kzn_leg'):
    """kzn_18 Peach Warp clip 1, leg clip (pwclip RESULTS 3): entry 1, stick world yaw 184 full 21 frames, C-down, fall"""
    e = boot('kzn_18', 1, story=51)
    for i in range(30): e.step(0, 0, 0, 2)
    r = Recorder(e, tag)
    for f in range(21): _fstep(r, 0, *NAV.stick_world(e, 184, 80))
    _fstep(r, D_CBUTTON)
    for f in range(60): _fstep(r)
    r.save(dict(route='kzn_18 leg clip from entry 1 story 51', where=list(where(e))))
class _NoRec:
    def __init__(self, e): self.e = e
    def step(self, b=0, x=0, y=0, n=1): self.e.step(b, x, y, n)
def route_kzn_clip2(tag='kzn_clip2'):
    """kzn_18 Peach Warp clip 2 (pwclip RESULTS 4, t23.py): community clip 1 + sentinel cutscene (not recorded), then
    recorded from Mario's respawn: hammer left, 14 neutral, C-down, hold left 220 frames (fall, OOB respawn, forced dismount)"""
    e = boot('kzn_18', 0, story=51)
    for i in range(30): e.step(0, 0, 0, 2)
    r = _NoRec(e)
    _go(r, 190, -266, 600, 1.5); _go(r, 200, -266, 100, 1.0)
    for i in range(60): _fstep(r)
    seq = [(0, 90, 80)] * 18 + [(Z, 90, 80)] + [(0, 90, 80)] * 20 + [(B, 270, 80)] + [(0, None, 0)] * 10
    for (b, wy, mag) in seq:
        sx, sy = NAV.stick_world(e, wy, mag) if wy is not None else (0, 0); _fstep(r, b, sx, sy)
    _fstep(r, D_CBUTTON)
    for f in range(124): _fstep(r)
    for f in range(900):
        _fstep(r, A if f % 10 == 0 else 0)
        if e.s8(PLAYER + 0x15) == 0 and f > 30: break
    for f in range(10): _fstep(r)
    R = Recorder(e, tag)
    _fstep(R, B, *NAV.stick_world(e, 270, 80))
    for f in range(14): _fstep(R)
    _fstep(R, D_CBUTTON)
    for f in range(220): _fstep(R, 0, *NAV.stick_world(e, 270, 80))
    R.save(dict(route='kzn_18 clip 2 after the sentinel cutscene (recorded from the respawn), hold left', where=list(where(e))))
def route_box(tag='box'):
    """kzn_18 lower-room lava-pit rim box o434.  POSITION SET (start-state creation only): Mario to (-318, 25, -30),
    Laki to (-300, 40, -30), as pwclip t18.  Then real inputs only: settle 90 frames, run into the walls in 8
    directions, C-down (mount), ride into the walls in 8 directions, C-down (dismount), jump / spin / hammer."""
    e = boot('kzn_18', 1, story=51)
    for i in range(30): e.step(0, 0, 0, 2)
    e.wf32(PLAYER + 0x28, -318); e.wf32(PLAYER + 0x2C, 25); e.wf32(PLAYER + 0x30, -30)
    n = partner_npc(e); e.wf32(n + 0x38, -300); e.wf32(n + 0x3C, 40); e.wf32(n + 0x40, -30)
    r = Recorder(e, tag)
    for f in range(90): _fstep(r)
    for a in range(0, 360, 45):
        sx, sy = int(round(80 * math.sin(math.radians(a)))), int(round(80 * math.cos(math.radians(a))))
        for f in range(30): _fstep(r, 0, sx, sy)
        for f in range(10): _fstep(r)
    _fstep(r, D_CBUTTON)
    for f in range(60): _fstep(r)
    for a in range(0, 360, 45):
        sx, sy = int(round(80 * math.sin(math.radians(a)))), int(round(80 * math.cos(math.radians(a))))
        for f in range(30): _fstep(r, 0, sx, sy)
    for f in range(20): _fstep(r)
    _fstep(r, D_CBUTTON)
    for f in range(60): _fstep(r)
    for b in (A, Z, B):
        _fstep(r, b, 40, 40)
        for f in range(40): _fstep(r)
    r.save(dict(route='box o434: position set, then real inputs (walls, mount, ride, dismount, jump, spin, hammer)', where=list(where(e))))
def route_fuzz(tag, m, ent, story, seed, nframes=600, buttons=True):
    """pseudo-random real input (seeded): stick segments of random direction/magnitude (incl. inside the deadzone),
    A (jump), Z (spin), B (hammer), C-down (Laki on/off).  No menu buttons."""
    import random
    rng = random.Random(seed)
    e = boot(m, ent, story=story)
    for i in range(30): e.step(0, 0, 0, 2)
    r = Recorder(e, tag); f = 0
    while f < nframes:
        n = rng.randint(4, 30); mag = rng.choice([0, 3, 5, 10, 30, 50, 70, 80, 80]); a = rng.uniform(0, 360)
        sx, sy = int(round(mag * math.sin(math.radians(a)))), int(round(mag * math.cos(math.radians(a))))
        for k in range(n):
            b = 0
            if buttons and k == 0:
                b = rng.choice([0, 0, 0, A, A, Z, B, D_CBUTTON])
            _fstep(r, b, sx, sy); f += 1
    r.save(dict(route='fuzz seed %d in %s entry %d story %d' % (seed, m, ent, story), where=list(where(e))))
def route_kzn_replay(tag, seq):
    """kzn_comm with its inputs from frame 245 on replaced by seq (N64 button layout) + 32 neutral frames:
    replays a search result in the emulator"""
    base = json.load(open(PM + 'work/kzn_comm.meta.json'))['inputs'][:244]
    e = boot('kzn_18', 0, story=51)
    for i in range(30): e.step(0, 0, 0, 2)
    r = Recorder(e, tag)
    for (b, x, y) in base: _fstep(r, b, x, y)
    for (b, x, y) in seq: _fstep(r, ((b & 0xFF) << 8) | (b >> 8), x, y)
    for f in range(32): _fstep(r)
    n = partner_npc(e)
    out = dict(tag=tag, seq=seq, laki=[e.f32(n + 0x38), e.f32(n + 0x3C), e.f32(n + 0x40)])
    print('REPLAY', json.dumps(out))
    r.save(dict(route='kzn_comm prefix (244 frames) + search sequence %s' % seq, where=list(where(e)), replay=out))
if __name__ == '__main__':
    if sys.argv[1] == 'replay':
        route_kzn_replay(sys.argv[2], json.loads(sys.argv[3])); sys.exit(0)
    if sys.argv[1] == 'ice_resp':
        a = json.loads(sys.argv[3]) if len(sys.argv) > 3 else [[64, 64], [64, 64]]
        route_ice_resp(sys.argv[2] if len(sys.argv) > 2 else 'ice_resp', tuple(a[0]), tuple(a[1])); sys.exit(0)
    if sys.argv[1] == 'fuzz':
        route_fuzz(sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5]), int(sys.argv[6])); sys.exit(0)
    {'box': route_box, 'ice': route_ice, 'kzn_comm': route_kzn_comm, 'kzn_leg': route_kzn_leg, 'kzn_clip2': route_kzn_clip2}[sys.argv[1]]()
