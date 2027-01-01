"""ctypes binding for the pmcore lifted core (build/pmcore.so) + helpers to read emulator recordings.
    c = Core(); c.load(img, collision=True); c.step(buttons, sx, sy); c.save() / c.restore(blob)
img = 8 MB big-endian RDRAM image (bytes / bytearray / numpy uint8)."""
import ctypes as C, json, os, pickle, zlib, struct
import numpy as np
PM = '@PM64_PROVER@/'
SH = os.environ.get('PMC_SHM', '/dev/shm/pmcore2/')
JP = json.load(open(PM + 'work/jp_addrs.json'))
# addresses not recoverable from layout alone (verified on the emulator, see progress.md)
EXTRA_ADDRS = {
    # lakilester.c overlay BSS: overlay vram 0x802BD100 + ROM size 0x2D90 (splat: 0x328FF0..0x32BD80); declaration order
    'world_lakilester_PutAwayState': 0x802BFE90, 'world_lakilester_LockingPlayerInput': 0x802BFE94,
    'world_lakilester_PlayerCollisionDisabled': 0x802BFE98, 'world_lakilester_MountState': 0x802BFE9C,
    'world_lakilester_UpdatePushingWall': 0x802BFEA0, 'world_lakilester_AbilityState': 0x802BFEA4,
    'world_lakilester_PlayerBounceOffset': 0x802BFEA8, 'world_lakilester_MoveSoundsTime': 0x802BFEAC,
    'world_lakilester_MovePitchAdjustment': 0x802BFEB0, 'world_lakilester_MountingDeltaY': 0x802BFEB4,
    'world_lakilester_CurrentGroundPitch': 0x802BFEB8, 'world_lakilester_D_802BFF2C': 0x802BFEBC,
    'world_lakilester_TweesterPhysicsData': 0x802BFEC0,
    'gCurrentCameraID': 0x800773E0,  # symbol_addrs.txt (defined in host/globals.c, so not in the layout objects)
    # sprite.c BSS (JP): found in RAM by CurPlayerAnimInfo[0] = {componentList, trueAnimation, notify}; same order as US
    # (PlayerSprites[13] 0x80113098, CurPlayerSpriteIndex, MaxPlayerSpriteComponents, unused, CurPlayerAnimInfo[3])
    # action overlay BSS: JP = US address (HammerHit found at 0x802B6E90 by pattern search during a hammer, kzn_comm 234-249)
    'D_802B6E90': 0x802B6E90, 'D_802B6790': 0x802B6790, 'D_802B6794': 0x802B6794, 'D_802B6798': 0x802B6798, 'D_802B679C': 0x802B679C,
    'D_802B6770_E27C80': 0x802B6770,
    'CurPlayerSpriteIndex': 0x801130CC, 'MaxPlayerSpriteComponents': 0x801130D0, 'CurPlayerAnimInfo': 0x801130D8,
}
def harness_to_n64_buttons(v):
    """mupen64plus input-plugin BUTTONS.Value (R_DPAD=1 ... L_TRIG=0x2000) -> N64 OSContPad.button (A=0x8000 ...):
    the two bytes are swapped"""
    return ((v & 0xFF) << 8) | ((v >> 8) & 0xFF)
# Excluded from the canonical state (DESIGN.md 'Canonical state'): oracle inputs / external state (camera, controller
# mirror of the current frame is kept: it is part of the state the next frame reads), scratch outputs that are always
# written before being read, render-only fields, global ids, RNG (never read by modeled code paths)
CANON_EXCLUDE = ['gCameras', 'gRandSeed', 'D_800F7B4C', 'wPartnerCurrentScriptID', 'NpcHitQuery',
                 'gCollisionRay', 'gCollisionPoint', 'gCollisionNormal', 'PrevTimeInAir', 'LandedTimeInAir',
                 'gPlayerData.frameCounter', 'gPlayerData.partnerUsedTime',
                 'D_8010C9B0', 'PlayerYInterpUpdateDelay',   # camera-only (phys_adjust_cam_on_landing / camera yinterpRate)
                 # gGameStatus: per-frame input copies (written by update_input before any read), RNG, and the counters
                 # handled in pmc_canon (frameCounter parity while blinking, prevButtons masked to live buttons)
                 'gGameStatus.frameCounter', 'gGameStatus.nextRNG', 'gGameStatus.stickX', 'gGameStatus.stickY',
                 'gGameStatus.curButtons', 'gGameStatus.pressedButtons', 'gGameStatus.heldButtons', 'gGameStatus.prevButtons',
                 'gGameStatus.holdRepeatCounter', 'gGameStatus.holdDelayCounter',
                 'gGameStatus.backgroundXOffset',   # background scroll (render; written by the background system, never read by the core)
                 # dead input state (phase 2 liveness, DESIGN.md): raw pad (rewritten before update_input reads it),
                 # stick retrigger state (feeds only the stick 'button' bits, which no compiled code tests),
                 # per-frame copies (rewritten unconditionally at the start of _use_partner_ability / update_player_input
                 # before any read), and the input history buffers (never read)
                 'ContPadData', 'StickExtremeX', 'StickExtremeY', 'StickRetriggerStateX', 'StickRetriggerStateY',
                 'gPlayerStatus.stickAxis', 'gPlayerStatus.curButtons', 'gPlayerStatus.pressedButtons', 'gPlayerStatus.heldButtons',
                 'gPlayerStatus.stickXBuffer', 'gPlayerStatus.stickYBuffer', 'gPlayerStatus.inputBufPos',
                 'gPartnerStatus.stickX', 'gPartnerStatus.stickY', 'gPartnerStatus.curButtons', 'gPartnerStatus.pressedButtons',
                 'gPartnerStatus.heldButtons',
                 # sprite system: render-only outputs (read only by spr_component_update_finish / draw, which feed nothing back)
                 'CurPlayerSpriteIndex', 'sprComp*curRaster', 'sprComp*curPalette', 'sprComp*posOffset', 'sprComp*compPos',
                 'sprComp*rot.', 'sprComp*scale.', 'sprComp*imgfxIdx']
class pmc_field(C.Structure):
    _fields_ = [('name', C.c_char_p), ('host_off', C.c_int), ('n64_off', C.c_int), ('size', C.c_int), ('kind', C.c_int)]
class Core:
    def __init__(self, so=PM + 'build/pmcore.so', addrs=None, skip=()):
        self.lib = L = C.CDLL(so)
        L.pmc_load.argtypes = [C.c_char_p, C.c_int]; L.pmc_store.argtypes = [C.c_char_p]
        L.pmc_set_addr.argtypes = [C.c_char_p, C.c_uint]; L.pmc_var_name.restype = C.c_char_p
        L.pmc_fields.restype = C.POINTER(pmc_field)
        L.pmc_var_info.argtypes = [C.c_int, C.POINTER(C.c_uint), C.POINTER(C.c_int), C.POINTER(C.c_int), C.POINTER(C.c_int)]
        L.pmc_state_size.restype = C.c_long
        L.pmc_step.argtypes = [C.c_uint, C.c_int, C.c_int]
        L.pmc_set_partner.argtypes = [C.c_int, C.c_int, C.c_int, C.c_float]
        L.pmc_set_partner_evt.argtypes = [C.c_int, C.c_int, C.c_uint]
        L.pmc_var_ptr.argtypes = [C.c_char_p]; L.pmc_var_ptr.restype = C.c_void_p
        L.pmc_stub_info.argtypes = [C.c_int, C.POINTER(C.c_char_p), C.POINTER(C.c_int), C.POINTER(C.c_int)]
        self.nvars = L.pmc_nvars()
        self.names = [L.pmc_var_name(i).decode() for i in range(self.nvars)]
        a = dict((k, v['addr']) for k, v in JP.items()); a.update(EXTRA_ADDRS); a.update(addrs or {})
        self.unaddressed = []
        DYN = ('sprComp0', 'sprComp1', 'sprComp2')   # addresses set by pmc_load from CurPlayerAnimInfo
        for n in self.names:
            if n == 'gGameStatus': L.pmc_set_addr(n.encode(), 1); continue   # resolved from gGameStatusPtr at load
            if n in a and n not in skip: L.pmc_set_addr(n.encode(), a[n])
            elif n not in DYN: self.unaddressed.append(n)
        self.ssize = L.pmc_state_size()
        self._fields = None
    def load(self, img, collision=True):
        img = bytes(img); self._img = img
        r = self.lib.pmc_load(img, 1 if collision else 0)
        return r
    def setup_partner(self, img):
        """partner script state from emulator RAM: Laki = 8; script kind from partnerActionState; Evt.blocked"""
        rd = lambda a: struct.unpack('>I', img[a & 0x7FFFFF:(a & 0x7FFFFF) + 4])[0]
        cur = img[(0x8010F450 + 0x12) & 0x7FFFFF]
        pas = img[0x8010ED70 & 0x7FFFFF]
        evt = rd(JP['wPartnerCurrentScript']['addr'])
        blocked = img[(evt + 0x5) & 0x7FFFFF] if evt else 0          # Evt.blocked (u8 at 0x05)
        fcount = struct.unpack('>f', img[(evt + 0x154) & 0x7FFFFF:(evt + 0x158) & 0x7FFFFF])[0] if evt else 0.0
        first = rd(evt + 348) if evt else 0       # Evt.ptrFirstLine
        # lakilester overlay .data (JP): EVS_ TakeOut 0x802BFDF0, Update 0x802BFE10, UseAbility 0x802BFE2C, PutAway 0x802BFE48
        # the script exists iff it is in the game's script list (gCurrentScriptListPtr, JP 0x802DA890) with the same id
        lst = rd(0x802DA890); live = False
        if evt and lst:
            for i in range(128):
                if rd(lst + 4 * i) == evt and rd(evt + 324) == rd(JP['wPartnerCurrentScriptID']['addr']): live = True; break
        kind = 0 if not live else {0x802BFE10: 1, 0x802BFE2C: 2}.get(first, -1)
        if kind == -1: raise RuntimeError('partner script not modeled: ptrFirstLine %08x' % first)
        op = img[(evt + 2) & 0x7FFFFF] if evt else 0
        blocked = blocked if op == 0x43 else 0   # Call already entered
        self.lib.pmc_set_partner_evt(cur if cur else -1, kind, evt)
        return dict(cur=cur, pas=pas, evt=hex(evt), blocked=blocked, kind=kind, fc=fcount)
    def step(self, b, x, y): self.lib.pmc_step(b & 0xFFFF, x, y)
    def canon_setup(self, excl=None):
        self.lib.pmc_hash.restype = C.c_uint64; self.lib.pmc_canon.restype = C.c_long
        for e in (CANON_EXCLUDE if excl is None else excl): self.lib.pmc_canon_exclude(e.encode())
    def canon(self):
        buf = C.create_string_buffer(1 << 16); n = self.lib.pmc_canon(buf); return buf.raw[:n]
    def hash(self): return self.lib.pmc_hash()
    def save(self):
        buf = C.create_string_buffer(self.ssize); self.lib.pmc_save(buf); return buf.raw
    def restore(self, blob): self.lib.pmc_restore(blob)
    def store(self, img):
        """core state written into a copy of img (N64 image) -> bytes"""
        buf = C.create_string_buffer(bytes(img), len(img)); self.lib.pmc_store(buf); return buf.raw[:len(img)]
    def fields(self):
        """[(varname, fieldname, addr, size, kind)] for all compared fields"""
        if self._fields is None:
            out = []
            for v in range(self.nvars + 1):
                addr, cnt, sz, noc = C.c_uint(), C.c_int(), C.c_int(), C.c_int()
                self.lib.pmc_var_info(v, C.byref(addr), C.byref(cnt), C.byref(sz), C.byref(noc))
                if not addr.value: continue
                name = self.names[v] if v < self.nvars else 'partnerNpc'
                fp = self.lib.pmc_fields(v); fl = []
                i = 0
                while fp[i].name is not None: fl.append((fp[i].name.decode(), fp[i].n64_off, fp[i].size, fp[i].kind)); i += 1
                for k in range(cnt.value):
                    for (fn, off, size, kind) in fl:
                        if kind == 3: continue
                        out.append((name + ('[%d]' % k if cnt.value > 1 else '') + ('.' + fn if fn else ''), addr.value + k * sz.value + off, size, kind))
            self._fields = out
        return self._fields
    def stubs(self):
        out = []
        for i in range(512):
            n, h, f = C.c_char_p(), C.c_int(), C.c_int()
            self.lib.pmc_stub_info(i, C.byref(n), C.byref(h), C.byref(f))
            if h.value: out.append((n.value.decode(), h.value, f.value))
        return out

def fval(b, kind, size):
    if kind == 2 and size == 4: return struct.unpack('>f', b)[0]
    return int.from_bytes(b, 'big', signed=True)
# GameStatus is shared by every subsystem; only the fields the core owns are compared
GS_KEEP = ('gGameStatus.frameCounter', 'gGameStatus.curButtons[0]', 'gGameStatus.pressedButtons[0]', 'gGameStatus.heldButtons[0]',
           'gGameStatus.prevButtons[0]', 'gGameStatus.stickX[0]', 'gGameStatus.stickY[0]', 'gGameStatus.holdRepeatCounter',
           'gGameStatus.holdDelayCounter', 'gGameStatus.playerPos', 'gGameStatus.playerYaw', 'gGameStatus.playerGroundTraceAngles',
           'gGameStatus.playerGroundTraceNormal', 'gGameStatus.playerTraceNormal')
def diff(core, img_core, img_emu, skip=()):
    out = []
    for (name, a, size, kind) in core.fields():
        if name.startswith('gGameStatus.') and not name.startswith(GS_KEEP): continue
        o = a & 0x7FFFFF
        x, y = img_core[o:o + size], img_emu[o:o + size]
        if x != y and not any(name.startswith(s) for s in skip):
            out.append((name, fval(x, kind, size), fval(y, kind, size), x.hex(), y.hex()))
    return out

class Rec:
    """emulator recording (tools/record.py): frames[k] = full 8 MB image after k game frames (frame 0 = start)"""
    def __init__(self, tag):
        d = pickle.load(open(SH + tag + '.rec', 'rb'))
        self.meta = d['meta']; self.blobs = d['blobs']
        self.ram0 = np.frombuffer(zlib.decompress(open(SH + tag + '.ram0', 'rb').read()), dtype=np.uint8)
        self.inputs = self.meta['inputs']; self.n = len(self.blobs)
        self._cur = None; self._k = -1
        self.regions = [tuple(r) for r in self.meta['regions']]
    def image(self, k):
        if self._k > k or self._cur is None: self._k = -1; self._prev = None
        while self._k < k:
            self._k += 1
            d = np.frombuffer(zlib.decompress(self.blobs[self._k]), dtype=np.uint8)
            self._prev = d.copy() if self._prev is None else (self._prev ^ d)
        img = self.ram0.copy(); o = 0
        for lo, hi in self.regions:
            n = hi - lo; img[(lo & 0x7FFFFF):(lo & 0x7FFFFF) + n] = self._prev[o:o + n]; o += n
        self._cur = img
        return img.tobytes()
