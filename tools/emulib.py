"""pmcore emulator side (JP 1.0). Own display $PMC_DISPLAY (default :272), own $PMC_SHM (default /dev/shm/pmcore2). Wraps the existing headless mupen64plus
harness (@PM64_HARNESS@/emu.py, harness.so) without modifying it. Setup helpers are the same room-warp used by
the icestair2 / pwclip labs (nok_14 exit rewrite + story/partner/item writes)."""
import sys, os, math, json, struct, zlib, shutil
os.environ['DISPLAY'] = os.environ.get('PMC_DISPLAY', ':272')
os.environ.setdefault('GALLIUM_DRIVER', 'llvmpipe'); os.environ.setdefault('GALLIUM_OVERRIDE_CPU_CAPS', 'avx')
os.environ.setdefault('M64P_GFX', '/usr/lib/x86_64-linux-gnu/mupen64plus/mupen64plus-video-glide64mk2.so')
os.environ.setdefault('M64P_DATA', '/usr/share/games/mupen64plus')
SS = '@PM64_SCRATCH@/'
PM = SS + 'pmcore/'
SH = os.environ.get('PMC_SHM', '/dev/shm/pmcore2/')
os.makedirs(SH, exist_ok=True); os.makedirs(PM + 'work/run', exist_ok=True)
os.chdir(PM + 'work/run')
sys.path.insert(0, SS + 'laki_wallclip/tools')
import wl
from wl import *          # Emu, warp, player, npcs, PLAYER, PLAYER_DATA, LAKI, MUSH, ...
PID = os.getpid()
GS_FRAMECOUNTER = 0x134
_EMU = [None]
def emu():
    if _EMU[0] is None:
        _EMU[0] = Emu(ROM, SH + 'e%d' % PID)
        for i in range(30): _EMU[0].step(0, 0, 0, 2)
    return _EMU[0]
def boot(m, ent, story=51, flags=()):
    """same as icestair2/islib2.boot and pwclip/pwlib.boot"""
    e = emu()
    def pre(ee):
        for pid in (1, 2, 3, 4, 6, 7, 8, 9): ee.w8(PLAYER_DATA + 0x14 + 8 * pid, 1)
        for i in range(10): ee.w16(PLAYER_DATA + 0x1B4 + 2 * i, MUSH)
        for f in flags: f(ee)
    warp(e, m, ent, story=story, partner=LAKI, boots=2, pre=pre)
    for i in range(60): e.step(0, 0, 0, 2)
    for i in range(900):
        if e.s8(PLAYER + 0x15) == 0 and e.s16(GAME_MODE) == GM_WORLD: break
        e.step(0, 0, 0, 2)
    for i in range(30): e.step(0, 0, 0, 2)
    return e
def fc(e): return e.u16(e.u32(GAME_STATUS_PTR) + GS_FRAMECOUNTER)
def ram_bytes(e, lo=0x80000000, hi=0x80800000):
    """big-endian N64 byte image of [lo, hi) (the harness stores rdram as host-endian 32-bit words)"""
    import numpy as np
    o = (lo & 0x7FFFFF) >> 2
    a = np.ctypeslib.as_array(e.ram)[o:o + ((hi - lo) >> 2)]
    return a.astype('>u4').tobytes()
import atexit
@atexit.register
def _cleanup():
    shutil.rmtree(SH + 'e%d' % PID, ignore_errors=True)
