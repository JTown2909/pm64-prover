"""Python side of the pmsearch exact BFS (search/pmsearch.c).  Usage:
    c = Core(); load + setup_partner + canon_setup (see start_from_rec)
    s = Search(c, dir, depth=N, buttons=[...], R=80, goals=[...]); s.add_root(); s.run(); s.report()"""
import sys, os, json, time, struct, subprocess, ctypes as C
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pmcore import *
SO = PM + 'search/pmsearch.so'
MAXG = 16
class Cfg(C.Structure):
    _fields_ = [('nworkers', C.c_int), ('max_depth', C.c_int), ('stick_range', C.c_int), ('nbuttons', C.c_int),
                ('buttons', C.c_uint * 8), ('max_states', C.c_long), ('max_arena', C.c_long), ('max_blob', C.c_long), ('time_limit', C.c_double),
                ('ngoals', C.c_int), ('goal_type', C.c_int * MAXG), ('goal_p', (C.c_float * 8) * MAXG), ('verify_merge', C.c_int),
                ('nallowed', C.c_int), ('allowed_lo', C.c_ulong * 8), ('allowed_hi', C.c_ulong * 8),
                ('depth_alpha', C.c_int * 256), ('ncustom', C.c_int), ('custom', (C.c_int * 3) * 4096), ('use_watch', C.c_int), ('depth_btnmask', C.c_int * 256), ('log_edges', C.c_int),
                ('dir', C.c_char * 512)]
# N64 OSContPad.button bits
BTN = dict(none=0, A=0x8000, B=0x4000, Z=0x2000, CD=0x0004, R=0x0010, CL=0x0002)
BNAME = {v: k for k, v in BTN.items()}
def allowed_ranges(lib):
    """[lo, hi] host address ranges of the two functions allowed to touch the stick copies (update_player_input,
    _use_partner_ability), from the ELF symbol table (nm -S) + the load base"""
    out = subprocess.run(['nm', '-S', '--defined-only', PM + 'build/pmcore.so'], capture_output=True, text=True).stdout
    sym = {}
    for l in out.split('\n'):
        p = l.split()
        if len(p) == 4: sym[p[3]] = (int(p[0], 16), int(p[1], 16))
    base = C.cast(lib.pmc_step, C.c_void_p).value - sym['pmc_step'][0]
    return [(base + sym[n][0], base + sym[n][0] + sym[n][1] - 1) for n in ('pmc_real_update_player_input', '_use_partner_ability')]
class Search:
    def __init__(self, core, d, depth, buttons=('none', 'A', 'B', 'Z', 'CD', 'R'), R=80, goals=(), workers=4,
                 max_states=8_000_000, max_arena=900_000_000, max_blob=300_000_000, time_limit=3600, depth_alpha=None, custom=None, use_watch=1,
                 depth_btnmask=None, log_edges=0):
        self.c = core; self.L = C.CDLL(SO); L = self.L
        L.pms_run.restype = C.c_int; L.pms_stat.restype = C.c_long; L.pms_stat.argtypes = [C.c_int]
        L.pms_rec.argtypes = [C.c_long, C.POINTER(C.c_long)]; L.pms_restore_id.argtypes = [C.c_long]
        L.pms_verify_raw.restype = C.c_long; L.pms_verify_raw.argtypes = [C.POINTER(C.c_long)]
        L.pms_depth_stat.argtypes = [C.c_int, C.POINTER(C.c_long), C.POINTER(C.c_double)]
        L.pms_frontier_n.restype = C.c_long; L.pms_frontier_id.restype = C.c_long; L.pms_frontier_id.argtypes = [C.c_long]
        L.pms_step_checked.restype = C.c_uint; L.pms_step_checked.argtypes = [C.c_uint, C.c_int, C.c_int, C.POINTER(C.c_int), C.POINTER(C.c_int)]
        L.pms_summary.argtypes = [C.POINTER(C.c_float), C.POINTER(C.c_int)]
        cfg = self.cfg = Cfg()
        cfg.nworkers = workers; cfg.max_depth = depth; cfg.stick_range = R
        self.buttons = [BTN[b] if isinstance(b, str) else b for b in buttons]
        cfg.nbuttons = len(self.buttons)
        for i, b in enumerate(self.buttons): cfg.buttons[i] = b
        cfg.max_states = max_states; cfg.max_arena = max_arena; cfg.max_blob = max_blob; cfg.time_limit = time_limit
        self.goals = list(goals); cfg.ngoals = len(self.goals)
        for i, (name, t, p) in enumerate(self.goals):
            cfg.goal_type[i] = t
            for k in range(8): cfg.goal_p[i][k] = p[k] if k < len(p) else 0
        cfg.verify_merge = 1
        ar = allowed_ranges(core.lib); cfg.nallowed = len(ar)
        for i, (lo, hi) in enumerate(ar): cfg.allowed_lo[i] = lo; cfg.allowed_hi[i] = hi
        for i, k in enumerate(depth_alpha or []): cfg.depth_alpha[i] = k
        if custom:
            cfg.ncustom = len(custom)
            for i, (b, x, y) in enumerate(custom): cfg.custom[i][0] = b; cfg.custom[i][1] = x; cfg.custom[i][2] = y
        cfg.use_watch = use_watch
        for i, k in enumerate(depth_btnmask or []): cfg.depth_btnmask[i] = k
        cfg.log_edges = log_edges
        os.makedirs(d, exist_ok=True); cfg.dir = d.encode(); self.dir = d
        L.pms_set_config(C.byref(cfg))
    def add_root(self): return self.L.pms_add_root()
    def verify_raw(self):
        n = C.c_long(); bad = self.L.pms_verify_raw(C.byref(n)); return bad, n.value
    def run(self):
        t0 = time.time(); r = self.L.pms_run(); self.secs = time.time() - t0; return r
    def rec(self, i):
        o = (C.c_long * 5)(); self.L.pms_rec(i, o); return dict(parent=o[0], input=o[1] & 0xFFFFFFFF, depth=o[2], flags=o[3], goal=o[4])
    def path(self, i):
        seq = []
        while True:
            r = self.rec(i)
            if r['flags'] & 16: break
            v = r['input']; b = v & 0xFFFF; x = (v >> 16) & 0xFF; y = (v >> 24) & 0xFF
            seq.append((b, x - 256 if x > 127 else x, y - 256 if y > 127 else y)); i = r['parent']
        return seq[::-1]
    def summary(self, i):
        self.L.pms_restore_id(i); f = (C.c_float * 8)(); n = (C.c_int * 8)(); self.L.pms_summary(f, n)
        return dict(pos=[round(f[0], 3), round(f[1], 3), round(f[2], 3)], partner=[round(f[3], 3), round(f[4], 3), round(f[5], 3)],
                    yaw=round(f[6], 3), action=n[0], pas=n[1], riding=n[2], floor=n[5], tia=n[6])
    def depth_stats(self):
        out = []
        for d in range(self.L.pms_ndepths()):
            v = (C.c_long * 10)(); s = C.c_double(); self.L.pms_depth_stat(d, v, C.byref(s))
            out.append(dict(zip(['depth', 'frontier', 'new_states', 'new_goal', 'new_oom', 'steps', 'expanded', 'sens_pairs',
                                 'insens_pairs', 'dup'], list(v)), secs=round(s.value, 2)))
        return out
    def goal_firsts(self):
        out = {}
        for k in range(1, 65 + MAXG):
            i = self.L.pms_stat(100 + k)
            if i > 0:
                name = ('trigger %d' % (k - 1)) if k <= 64 else self.goals[k - 65][0]
                out[name] = i
        return out
    def stats(self):
        L = self.L
        return dict(states=L.pms_stat(0), arena_bytes=L.pms_stat(1), hash128_collisions=L.pms_stat(2),
                    merge_mismatch=L.pms_stat(3), err=L.pms_stat(4), store_full=L.pms_stat(5), oom_stub=L.pms_stat(6),
                    oom_fpu_invalid=L.pms_stat(7), oom_cam=L.pms_stat(8), watchpoints=L.pms_stat(9), console_gap_denormal_states=L.pms_stat(10), fast_insensitive_items=L.pms_stat(11))
def movie(seq):
    """replayable movie: N64 buttons and raw stick per frame, plus the plugin (mupen64plus BUTTONS) value"""
    return [dict(n64_buttons=b, buttons=BNAME.get(b, hex(b)), plugin_buttons=((b & 0xFF) << 8) | (b >> 8), stick=[x, y]) for (b, x, y) in seq]
def start_from_rec(tag, k):
    """core loaded from emulator frame k of recording tag (static world + triggers + sprites from the same image)"""
    R = Rec(tag); c = Core(); im = R.image(k)
    c.load(im, True); c.setup_partner(im); c.canon_setup()
    return c, R
