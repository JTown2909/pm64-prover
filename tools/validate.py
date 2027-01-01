"""Bit-exact validation of the core against an emulator recording.
mode 'free': load frame 0, then run the core on the recorded inputs; compare every frame (first divergence).
mode 'step': reload the core from emulator frame k-1 before each step (per-frame exactness).
Camera: oracle (gCameras copied from the emulator's previous frame before each step) unless --nocam."""
import sys, os, json, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pmcore import *
import ctypes as C
# not compared: camera (oracle input in validation), RNG (advanced by unmodeled systems every frame; inside the core it
# only feeds visual effects: flower trails in npc.c / surfaces.c)
SKIP_DEFAULT = ['gCameras', 'gRandSeed', 'gGameStatus.nextRNG',
                'D_800F7B4C',   # render-only frame counter (appendGfx_player, 77480.c)
                'wPartnerCurrentScriptID',  # global script id counter is shared with map scripts; only equality is used
                'D_802B6E90', 'D_802B6790', 'D_802B6794', 'D_802B6798', 'D_802B679C', 'D_802B6770_E27C80',  # action overlay BSS (shared VRAM)
                'PlayerYInterpUpdateDelay',
                'NpcHitQuery',  # npc raycast scratch outputs (last NPC to raycast wins; read only right after a hit)
                ] + ['sprComp%d[%d].imgfxIdx' % (k, i) for k in range(3) for i in range(16)]  # imgfx flags set at render (render-only)
import re
IDS = [l.split()[1] for l in open(PM + 'host/inc/pmcore_ids.h') if l.startswith('#define')]
LEARNED = {}
def learn(d):
    for (name, cv, ev, ch, eh) in d:
        if re.search(r'(anim|Anim|trueAnimation)$', name) and 0x7F000000 <= (cv & 0xFFFFFFFF) < 0x7F001000:
            LEARNED.setdefault(IDS[(cv & 0xFFFFFFFF) - 0x7F000000], set()).add(ev & 0xFFFFFFFF)
def run(tag, mode='free', nmax=None, skip=SKIP_DEFAULT, verbose=3, camera_oracle=False, anim_oracle=False):
    R = Rec(tag); c = Core()
    n = R.n - 1 if nmax is None else min(nmax, R.n - 1)
    img0 = R.image(0)
    print('unmapped ptrs at load:', c.load(img0, True), 'unaddressed vars:', c.unaddressed)
    print('partner:', c.setup_partner(img0), 'sprite_err:', C.c_int.in_dll(c.lib, 'pmc_sprite_err').value)
    first = None; nbad = 0; report = []
    cam = [f for f in c.fields() if f[0].startswith('gCameras')]
    an = [f for f in c.fields() if f[0] == 'gPlayerStatus.animNotifyValue'][0]
    for k in range(1, n + 1):
        prev = R.image(k - 1)
        if mode == 'step':
            c.load(prev, False); c.setup_partner(prev)
        if camera_oracle:
            cur = c.store(prev)  # the core's view, then overwrite camera bytes with the emulator's
            buf = bytearray(cur)
            for (name, a, size, kind) in cam: o = a & 0x7FFFFF; buf[o:o + size] = prev[o:o + size]
            c.lib.pmc_load_var(b'gCameras', bytes(buf))
        b, x, y = R.inputs[k - 1]
        emu = R.image(k)
        if anim_oracle:   # sprite animation system output for this frame (not modeled): taken from the emulator
            o = an[1] & 0x7FFFFF; C.c_int.in_dll(c.lib, 'pmc_anim_notify').value = int.from_bytes(emu[o:o + 2], 'big', signed=True)
        c.step(harness_to_n64_buttons(b), x, y)
        d = diff(c, c.store(emu), emu, skip)
        learn(d)
        if d:
            nbad += 1
            if first is None: first = k
            if len(report) < verbose: report.append((k, R.inputs[k - 1], d[:12], len(d)))
    return dict(tag=tag, mode=mode, frames=n, bad_frames=nbad, first_divergence=first, report=report, stubs=c.stubs())
if __name__ == '__main__':
    tag = sys.argv[1]; mode = sys.argv[2] if len(sys.argv) > 2 else 'free'
    nmax = int(sys.argv[3]) if len(sys.argv) > 3 and sys.argv[3].isdigit() else None
    # phase 2: the sprite animation system is compiled in (no animNotify oracle); camera held constant unless --camoracle
    r = run(tag, mode, nmax, skip=SKIP_DEFAULT, camera_oracle='--camoracle' in sys.argv, anim_oracle=False)
    for k in ('tag', 'mode', 'frames', 'bad_frames', 'first_divergence'): print(k, r[k])
    for (k, inp, d, nd) in r['report']:
        print('frame', k, 'input', inp, 'ndiff', nd)
        for x in d: print('   ', x)
    print('stubs hit:', r['stubs'])
    if LEARNED: print('anim ids learned:', {k: [hex(x) for x in v] for k, v in LEARNED.items()})
    if '--learn' in sys.argv:
        known = open(PM + 'host/inc/anim_ids_known.h').read()
        for k, v in LEARNED.items():
            if len(v) == 1 and ('#define %s ' % k) not in known:
                known += '#define %s 0x%08X /* observed in emulator RAM (%s) */\n' % (k, list(v)[0], tag)
        open(PM + 'host/inc/anim_ids_known.h', 'w').write(known)
