// pmsearch: exact breadth-first search over the pmcore lifted core (Phase 2).
//
// One process per worker (fork), shared disk-backed state store:
//   arena.bin  append-only records: canonical bytes and core save blob, each XOR'd with the first root's and
//              zero-run-length encoded
//   index.bin  per state id: record offset, second hash, parent id, input, depth, flags
//   table.bin  open-addressing hash set (256 locked sub-tables) on a 128-bit hash of the canonical bytes; a hit on
//              both hashes is confirmed by a full byte compare of the canonical state (exact dedup)
//   front.bin  frontier id arrays (current, next)
// Input alphabet per frame: buttons (list) x stick classes.  Stick classes are the processed (post-deadzone) values
// of every raw stick in [-R, R]^2 (update_input reads the raw pad only through the 4-unit deadzone map, input.c:84-113;
// pms_verify_raw checks this by result).  Per (state, button) the core is first stepped with the neutral class under
// hardware watchpoints on every per-frame copy of the stick (gPlayerStatus.stickAxis, gPartnerStatus.stickX/Y);
// if no instruction outside the two copy functions (update_player_input, _use_partner_ability) touches them, the
// stick was not read and every class yields the same successor (confirmed by stepping a second, full-tilt class and
// comparing canonical bytes).  Otherwise every class is stepped.  Successors are merged only by canonical bytes.
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <ucontext.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <sys/syscall.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <linux/perf_event.h>
#include <linux/hw_breakpoint.h>
#include <linux/falloc.h>
#include <time.h>
#include <xmmintrin.h>

// ---- pmcore / game side
extern void pmc_step(unsigned buttons, int sx, int sy);
extern void pmc_save(char*); extern void pmc_restore(char*);
extern long pmc_state_size(void);
extern long pmc_canon(unsigned char*);
extern int pmc_flags(void); extern void pmc_clear_flags(void);
extern int pmc_goal_trigger;
extern int pmc_cam_check(void);
extern int pmc_upi_zeroed, pmc_pab_zeroed, pmc_upi_calls;
extern void* pms_stickaxis_addr(void); extern int pms_stickaxis_len(void);
extern void* pms_pstick_addr(void); extern int pms_pstick_len(void);
extern int pms_goal(int type, const float* p);
extern void pms_summary(float* f, int* i);

#define MAXG 16
typedef struct {
    int nworkers, max_depth, stick_range, nbuttons;
    unsigned buttons[8];
    long max_states;           // capacity (ids)
    long max_arena;            // bytes (canonical records)
    long max_blob;             // bytes per layer blob buffer (x2) and for keep.bin
    double time_limit;         // seconds (checked between depths)
    int ngoals; int goal_type[MAXG]; float goal_p[MAXG][8];
    int verify_merge;
    int nallowed; unsigned long allowed_lo[8], allowed_hi[8];
    int depth_alpha[256];      // per depth (1-based index d-1): 0 full alphabet, 1 neutral only (no buttons, stick 0)
    int ncustom; int custom[4096][3];   // custom alphabet (alpha kind 2): (buttons, raw x, raw y)
    int use_watch;             // 1: stick-insensitivity shortcut (watchpoints); 0: always enumerate every class
    int depth_btnmask[256];    // per depth: bit i set = button i of the list is used (0 = all)
    int log_edges;             // 1: every transition (parent id, input, child id) -> edges_<depth>_<worker>.bin
    char dir[512];
} pms_cfg;

enum { F_GOAL = 1, F_OOM_STUB = 2, F_OOM_FPU = 4, F_OOM_CAM = 8, F_ROOT = 16, F_GAP = 32 };

typedef struct { uint64_t off, h2, boff; uint32_t parent, input; uint16_t depth, flags; uint16_t goal; uint16_t bwhere; } rec_t; // 40 B
// bwhere: 0 blob dropped, 1 keep.bin (roots, goals, out-of-model), 2 + b: layer blob buffer b (valid while in the frontier)
typedef struct { uint64_t h1; uint32_t id1; uint32_t pad; } slot_t;
#define NSUB 256
typedef struct {
    volatile int lock[NSUB];
    volatile long nstates, arena_off, cur_pos, next_n, cur_n, blob_off[2], keep_off;
    volatile long steps, expanded, sens_pairs, insens_pairs, merge_mismatch, hcoll, dup;
    volatile long new_states, new_goal, new_oom, oom_events[4], goal_events;
    volatile long full_store, fast_insens;
    volatile int err;
    volatile long goal_first[MAXG + 66];   // first state id per goal key: 1..64 trigger index+1, 65+g predicate g
} ctl_t;

static pms_cfg C;
static ctl_t* K;
static rec_t* IDX; static slot_t* TAB; static unsigned char* AR; static uint32_t* FR[2]; static unsigned char *BL[2], *KEEP; static int BLFD[2];
static long TABCAP, SUBCAP;
static unsigned char *ROOTCANON, *ROOTBLOB; static long CANLEN, BLOBLEN;
static int NCLS; static int (*CLS)[2];       // stick classes (raw representatives)
static int PX = 41, PY = -37;               // probe class (raw; processed 37, -33)
static long *CLSN;                           // raw values merged in each class

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static void lock(volatile int* l) { while (__sync_lock_test_and_set(l, 1)) while (*l) __builtin_ia32_pause(); }
static void unlock(volatile int* l) { __sync_lock_release(l); }

// ---- hashing / encoding
static void hash128(const unsigned char* b, long n, uint64_t* h1, uint64_t* h2) {
    uint64_t a = 0x9E3779B97F4A7C15ULL ^ n, c = 0xC2B2AE3D27D4EB4FULL + n;
    long i = 0;
    for (; i + 8 <= n; i += 8) {
        uint64_t w; memcpy(&w, b + i, 8);
        a ^= w; a *= 0xFF51AFD7ED558CCDULL; a ^= a >> 33;
        c += w * 0x9FB21C651E98DF25ULL; c = (c << 29) | (c >> 35); c *= 0xC4CEB9FE1A85EC53ULL;
    }
    uint64_t w = 0; memcpy(&w, b + i, n - i); a ^= w; a *= 0xFF51AFD7ED558CCDULL; a ^= a >> 29; c ^= w; c *= 0x94D049BB133111EBULL;
    c ^= c >> 31; a ^= a >> 31;
    *h1 = a; *h2 = c;
}
// XOR with ref, then (u16 zeros, u16 literals, literal bytes)*
static long enc(const unsigned char* x, const unsigned char* ref, long n, unsigned char* out) {
    long i = 0, o = 0;
    while (i < n) {
        long z = 0;
        while (i + z + 8 <= n && z < 65000) { uint64_t a, b; memcpy(&a, x + i + z, 8); memcpy(&b, ref + i + z, 8); if (a != b) break; z += 8; }
        while (i + z < n && x[i + z] == ref[i + z] && z < 65535) z++;
        i += z;
        long l = 0; while (i + l < n && l < 65535 && !(x[i + l] == ref[i + l] && (i + l + 1 >= n || x[i + l + 1] == ref[i + l + 1]))) l++;
        out[o++] = z; out[o++] = z >> 8; out[o++] = l; out[o++] = l >> 8;
        for (long k = 0; k < l; k++) out[o++] = x[i + k] ^ ref[i + k];
        i += l;
    }
    return o;
}
static void dec(const unsigned char* in, long len, const unsigned char* ref, long n, unsigned char* x) {
    memcpy(x, ref, n);
    long i = 0, o = 0;
    while (o < len) {
        long z = in[o] | in[o + 1] << 8, l = in[o + 2] | in[o + 3] << 8; o += 4;
        i += z;
        for (long k = 0; k < l; k++) x[i + k] ^= in[o + k];
        o += l; i += l;
    }
}

// ---- store
static int last_fd;
static void* map_file(const char* name, long size) {
    char p[700]; snprintf(p, sizeof p, "%s/%s", C.dir, name);
    int fd = open(p, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || ftruncate(fd, size) != 0) { perror(p); return 0; }
    void* m = mmap(0, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    last_fd = fd;   // kept open (blob buffers are hole-punched when reused)
    return m == MAP_FAILED ? 0 : m;
}
// insert canonical state (canon, blob) -> id; *isnew set.  Exact: 128-bit hash, then byte compare of the canonical state.
static unsigned char* tmpc;   // per-process scratch for decoding
static long probe_locked(long base, uint64_t h1, uint64_t h2, const unsigned char* canon, long* empty) {
    long s = (h1 >> 8) % SUBCAP;
    for (long probe = 0; probe < SUBCAP; probe++, s = (s + 1) % SUBCAP) {
        slot_t* sl = &TAB[base + s];
        if (!sl->id1) { *empty = base + s; return 0; }
        if (sl->h1 == h1 && IDX[sl->id1].h2 == h2) {
            rec_t* r = &IDX[sl->id1]; uint32_t cl; memcpy(&cl, AR + r->off, 4);
            dec(AR + r->off + 4, cl, ROOTCANON, CANLEN, tmpc);
            if (!memcmp(tmpc, canon, CANLEN)) return sl->id1;
            __sync_fetch_and_add(&K->hcoll, 1);   // true 128-bit collision: keep probing (distinct states)
        }
    }
    *empty = -1; return 0;
}
static unsigned char *g_canon, *g_blob;
static long L_steps, L_dup; static FILE* EDGES;
static unsigned char* encbuf;
static int cur_fr;
static long insert(const unsigned char* canon, const unsigned char* blob, uint32_t parent, uint32_t input, int depth, int flags,
                   int goal, int* isnew) {
    uint64_t h1, h2; hash128(canon, CANLEN, &h1, &h2);
    long sub = h1 >> 56, base = sub * SUBCAP, empty;
    lock(&K->lock[sub]);
    long id = probe_locked(base, h1, h2, canon, &empty);
    unlock(&K->lock[sub]);
    if (id) { *isnew = 0; return id; }
    if (!encbuf) encbuf = malloc(CANLEN * 2 + BLOBLEN * 2 + 64);
    unsigned char* e = encbuf;
    long cl = enc(canon, ROOTCANON, CANLEN, e + 4);
    uint32_t a = cl; memcpy(e, &a, 4);
    long n = 4 + cl;
    if (!blob) { pmc_save((char*)g_blob); blob = g_blob; }   // lazily: only new states are stored
    unsigned char* eb = e + 8 + cl;
    long bl = enc(blob, ROOTBLOB, BLOBLEN, eb + 4); uint32_t b4 = bl; memcpy(eb, &b4, 4); bl += 4;
    int keep = (flags & (F_GOAL | F_OOM_STUB | F_OOM_FPU | F_OOM_CAM | F_ROOT)) != 0;
    int noblob = !keep && depth >= C.max_depth;   // the last layer is never expanded: keep its canonical bytes only
    long off = __sync_fetch_and_add(&K->arena_off, n);   // reserve + copy outside the lock (wasted if a racer wins)
    if (off + n > C.max_arena) { K->full_store = 1; *isnew = -1; return -1; }
    memcpy(AR + off, e, n);
    int bw = noblob ? 0 : keep ? 1 : 2 + (cur_fr ^ 1);
    long boff = 0;
    if (!noblob) {
        volatile long* bo = keep ? &K->keep_off : &K->blob_off[cur_fr ^ 1];
        boff = __sync_fetch_and_add(bo, bl);
        if (boff + bl > C.max_blob) { K->full_store = 1; *isnew = -1; return -1; }
        memcpy((keep ? KEEP : BL[cur_fr ^ 1]) + boff, eb, bl);
    }
    lock(&K->lock[sub]);
    id = probe_locked(base, h1, h2, canon, &empty);      // someone may have inserted it meanwhile
    if (id) { unlock(&K->lock[sub]); *isnew = 0; return id; }
    if (empty < 0) { unlock(&K->lock[sub]); K->full_store = 1; *isnew = -1; return -1; }
    long nid = __sync_fetch_and_add(&K->nstates, 1);
    if (nid >= C.max_states - 1) { unlock(&K->lock[sub]); K->full_store = 1; *isnew = -1; return -1; }
    rec_t* r = &IDX[nid + 1];
    r->off = off; r->h2 = h2; r->boff = boff; r->bwhere = bw; r->parent = parent; r->input = input; r->depth = depth; r->flags = flags; r->goal = goal;
    __sync_synchronize();
    TAB[empty].h1 = h1; TAB[empty].id1 = nid + 1;
    unlock(&K->lock[sub]); *isnew = 1; return nid + 1;
}
static int load_state(long id, unsigned char* blob) {
    rec_t* r = &IDX[id];
    unsigned char* src = r->bwhere == 1 ? KEEP : r->bwhere >= 2 ? BL[r->bwhere - 2] : 0;
    if (!src) return -1;
    uint32_t bl; memcpy(&bl, src + r->boff, 4);
    dec(src + r->boff + 4, bl, ROOTBLOB, BLOBLEN, blob);
    return 0;
}

// ---- hardware watchpoints (stick reads)
static int WFD[4], NW; static volatile int32_t* WADDR[4]; static int WPART[4];
static volatile int g_sens, g_traps; static volatile unsigned long g_badip[16]; static volatile int g_nbad;
static void on_trap(int sig, siginfo_t* si, void* uc) {
    unsigned long ip = ((ucontext_t*)uc)->uc_mcontext.gregs[REG_RIP];
    g_traps++;
    for (int i = 0; i < C.nallowed; i++) if (ip >= C.allowed_lo[i] && ip <= C.allowed_hi[i]) return;
    // an access outside the copy functions.  The watched word holds either the probe class's (nonzero) stick value
    // or 0 (the copy functions zero it when input is disabled; the zeroing condition is decided before the copy, from
    // state only).  Reading / writing 0 is the same for every class; anything else is a use of the stick.
    int w = (int)*(unsigned long*)((char*)si + 24);   // siginfo _sifields._sigfault._perf._data (= attr.sig_data), x86-64 kernel layout
    if (w >= 0 && w < NW) {   // the handler's own read would trap: disable this watchpoint around it
        ioctl(WFD[w], PERF_EVENT_IOC_DISABLE, 0); int32_t v = *WADDR[w]; ioctl(WFD[w], PERF_EVENT_IOC_ENABLE, 0);
        if (v == 0) return;
    }
    g_sens = 1; if (g_nbad < 16) g_badip[g_nbad++] = ip;
}
static int watch_open(void) {
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = on_trap; sa.sa_flags = SA_SIGINFO | SA_RESTART;
    sigaction(SIGTRAP, &sa, 0);
    struct { unsigned long a; int n; } reg[2] = {{(unsigned long)pms_stickaxis_addr(), pms_stickaxis_len()}, {(unsigned long)pms_pstick_addr(), pms_pstick_len()}};
    NW = 0;
    for (int r = 0; r < 2; r++) {
        unsigned long a = reg[r].a, end = a + reg[r].n;
        while (a < end) {
            int len = 4; if (a & 3) return -3;
            // largest aligned power-of-two piece starting at a (may cover a few bytes past end: harmless, only more traps)
            if (NW >= 4) return -1;
            struct perf_event_attr at; memset(&at, 0, sizeof at);
            at.type = PERF_TYPE_BREAKPOINT; at.size = sizeof at; at.bp_type = HW_BREAKPOINT_RW; at.bp_addr = a;
            at.bp_len = len == 8 ? HW_BREAKPOINT_LEN_8 : len == 4 ? HW_BREAKPOINT_LEN_4 : len == 2 ? HW_BREAKPOINT_LEN_2 : HW_BREAKPOINT_LEN_1;
            at.sample_period = 1; at.sigtrap = 1; at.sig_data = NW; at.remove_on_exec = 1; at.exclude_kernel = 1; at.exclude_hv = 1; at.disabled = 1;
            int fd = syscall(__NR_perf_event_open, &at, 0, -1, -1, PERF_FLAG_FD_CLOEXEC);
            if (fd < 0) { fprintf(stderr, "watch_open: perf_event_open(%lx, len %d) failed: %s\n", a, len, strerror(errno)); return -2; }
            WADDR[NW] = (volatile int32_t*)(a & ~3UL); WPART[NW] = r == 1; WFD[NW++] = fd; a += len;
        }
    }
    return NW;
}

static void watch(int on) { for (int i = 0; i < NW; i++) ioctl(WFD[i], on ? PERF_EVENT_IOC_ENABLE : PERF_EVENT_IOC_DISABLE, 0); }
static void watch_partner_only(int on) { for (int i = 0; i < NW; i++) if (WPART[i]) ioctl(WFD[i], on ? PERF_EVENT_IOC_ENABLE : PERF_EVENT_IOC_DISABLE, 0); }

// ---- one successor
static inline unsigned mx_clear(void) { unsigned m = _mm_getcsr(); _mm_setcsr(m & ~0x3F); return m; }
// IE (invalid: NaN from arithmetic, out-of-range float->int) is outside the model: libultra enables the invalid-operation
// exception on the console (FCSR EV) and the x86 conversion result differs.  DE/UE (denormal operand / underflow) and ZE
// (division by zero -> inf) behave the same on the emulator and the core (IEEE, no flush) but the console flushes
// denormals (FCSR FS): such states stay in the model (the core is validated against the emulator) and are counted
// as "console-gap" states (F_GAP).
#define FPU_BAD 0x01
#define FPU_GAP 0x1E

static int succ_flags(int* goal) {
    int fl = 0; *goal = 0;
    if (pmc_flags()) fl |= F_OOM_STUB;
    unsigned m = _mm_getcsr(); if (m & FPU_BAD) fl |= F_OOM_FPU; if (m & FPU_GAP) fl |= F_GAP;
    if (pmc_cam_check()) fl |= F_OOM_CAM;
    if (pmc_goal_trigger) { fl |= F_GOAL; *goal = pmc_goal_trigger; }          // 1..64: trigger index + 1
    else for (int g = 0; g < C.ngoals; g++) if (pms_goal(C.goal_type[g], C.goal_p[g])) { fl |= F_GOAL; *goal = 100 + g; break; }
    return fl;
}
static void handle(long parent, uint32_t input, int depth) {
    int goal; int fl = succ_flags(&goal);
    pmc_canon(g_canon);
    int isnew; long id = insert(g_canon, 0, parent, input, depth, fl, goal, &isnew);
    if (isnew < 0) { K->err = 2; return; }
    if (EDGES) { uint32_t e[3] = {(uint32_t)parent, input, (uint32_t)id}; fwrite(e, 4, 3, EDGES); }
    if (!isnew) { L_dup++; return; }
    __sync_fetch_and_add(&K->new_states, 1);
    if (fl & F_GAP) __sync_fetch_and_add(&K->oom_events[3], 1);
    if (fl & (F_OOM_STUB | F_OOM_FPU | F_OOM_CAM)) {
        __sync_fetch_and_add(&K->new_oom, 1);
        if (fl & F_OOM_STUB) __sync_fetch_and_add(&K->oom_events[0], 1);
        if (fl & F_OOM_FPU) __sync_fetch_and_add(&K->oom_events[1], 1);
        if (fl & F_OOM_CAM) __sync_fetch_and_add(&K->oom_events[2], 1);
        return;   // never expanded, never counted as reachable-in-model
    }
    if (fl & F_GOAL) {
        __sync_fetch_and_add(&K->new_goal, 1);
        int key = goal < 100 ? goal : 65 + goal - 100;
        __sync_bool_compare_and_swap(&K->goal_first[key], 0, id);
        return;   // terminal
    }
    long k = __sync_fetch_and_add(&K->next_n, 1);
    FR[cur_fr ^ 1][k] = id;
}
static uint32_t pack(unsigned b, int x, int y) { return (b & 0xFFFF) | ((x & 0xFF) << 16) | ((uint32_t)(y & 0xFF) << 24); }

static void step1(unsigned b, int x, int y) { pmc_clear_flags(); mx_clear(); pmc_step(b, x, y); L_steps++; }

static void expand(long id, int depth, unsigned char* base, int only_b) {
    if (load_state(id, base)) { K->err = 3; return; }
    int kind = depth - 1 < 256 ? C.depth_alpha[depth - 1] : 0;
    if (kind == 1) { if (only_b > 0) return; pmc_restore((char*)base); step1(0, 0, 0); handle(id, pack(0, 0, 0), depth); return; }
    if (kind == 2) {
        for (int i = 0; i < C.ncustom; i++) {
            if (i % C.nbuttons != only_b) continue;
            pmc_restore((char*)base); step1(C.custom[i][0], C.custom[i][1], C.custom[i][2]);
            handle(id, pack(C.custom[i][0], C.custom[i][1], C.custom[i][2]), depth);
        }
        return;
    }
    static unsigned char* c0 = 0; if (!c0) c0 = malloc(CANLEN + 16);
    int bm = depth - 1 < 256 ? C.depth_btnmask[depth - 1] : 0;
    for (int bi = 0; bi < C.nbuttons; bi++) {
        if (bm && !(bm >> bi & 1)) continue;
        if (bi != only_b) continue;
        unsigned b = C.buttons[bi];
        int sens = 1;
        pmc_restore((char*)base);
        // probe class PX,PY: both processed components nonzero (see on_trap)
        // fast exact path: both per-frame stick copies were zeroed this frame (input locked), so no compiled code can
        // have read a stick-dependent value (the raw pad and gGameStatus.stickX/Y are read only by update_input and the
        // two copy functions; game_input_to_move_vector is reached only from the spinning-flower action, not in the
        // core).  Otherwise: redo the step under watchpoints.
        step1(b, PX, PY);
        if (pmc_upi_calls == 1 && pmc_upi_zeroed && pmc_pab_zeroed) { sens = 0; __sync_fetch_and_add(&K->fast_insens, 1); }
        else if (C.use_watch && NW > 0 && pmc_upi_calls == 1 && pmc_upi_zeroed) {
            // player copy zeroed: only the partner copy can carry the stick; watch just that word
            pmc_restore((char*)base); g_sens = 0; watch_partner_only(1); step1(b, PX, PY); watch_partner_only(0); sens = g_sens;
        } else if (C.use_watch && NW > 0) {
            pmc_restore((char*)base); g_sens = 0; watch(1); step1(b, PX, PY); watch(0); sens = g_sens;
        } else sens = 1;
        handle(id, pack(b, PX, PY), depth);
        if (!sens && C.verify_merge && NCLS > 1) {
            // by result: a second class (neutral) must give the same canonical successor, and a third (full-tilt corner,
            // which also sets the stick 'button' bits) too
            memcpy(c0, g_canon, CANLEN);
            pmc_restore((char*)base); step1(b, CLS[NCLS - 1][0], CLS[NCLS - 1][1]); pmc_canon(g_canon);
            int bad = memcmp(c0, g_canon, CANLEN) != 0;
            if (C.verify_merge > 1) { pmc_restore((char*)base); step1(b, 0, 0); pmc_canon(g_canon); bad |= memcmp(c0, g_canon, CANLEN) != 0; }
            if (bad) { __sync_fetch_and_add(&K->merge_mismatch, 1); sens = 1; }
        }
        if (!sens) { __sync_fetch_and_add(&K->insens_pairs, 1); continue; }
        __sync_fetch_and_add(&K->sens_pairs, 1);
        for (int c = 0; c < NCLS; c++) {
            if (CLS[c][0] == PX && CLS[c][1] == PY) continue;
            pmc_restore((char*)base); step1(b, CLS[c][0], CLS[c][1]);
            handle(id, pack(b, CLS[c][0], CLS[c][1]), depth);
        }
    }
}

static int proc(int r) { if (r > 0) { r -= 4; if (r < 0) r = 0; } if (r < 0) { r += 4; if (r > 0) r = 0; } return r; }
static void build_classes(void) {
    int R = C.stick_range;
    // processed value -> one raw representative (the smallest |raw|), count of raw values per axis
    int n1 = 0; int rep[256], cnt[256];
    for (int p = -128; p < 128; p++) { int c = 0, r0 = 999; for (int r = -R; r <= R; r++) if (proc(r) == p) { c++; if (abs(r) < abs(r0)) r0 = r; } if (c) { rep[n1] = r0; cnt[n1] = c; n1++; } }
    NCLS = n1 * n1; CLS = malloc(sizeof(*CLS) * NCLS); CLSN = malloc(sizeof(long) * NCLS);
    int k = 0;
    for (int i = 0; i < n1; i++) for (int j = 0; j < n1; j++) { CLS[k][0] = rep[i]; CLS[k][1] = rep[j]; CLSN[k] = (long)cnt[i] * cnt[j]; k++; }
    // order: the last class is the full-tilt corner (used as the merge check), already true (rep[n1-1] = R, R)
}
int pms_nclasses(void) { return NCLS; }
void pms_class(int i, int* x, int* y, long* n) { *x = CLS[i][0]; *y = CLS[i][1]; *n = CLSN[i]; }

// ---- verify by result that every raw stick in [-R,R]^2 gives the same successor as its class representative
// (from the current core state, for each configured button).  Returns the number of mismatches.
long pms_verify_raw(long* checked) {
    long n = pmc_state_size(); unsigned char* base = malloc(n); pmc_save((char*)base);
    long cl = pmc_canon(g_canon ? g_canon : (g_canon = malloc(1 << 16))); unsigned char* ref = malloc(cl + 16); unsigned char* cc = malloc(1 << 16);
    long bad = 0; *checked = 0; int R = C.stick_range;
    for (int bi = 0; bi < C.nbuttons; bi++) for (int x = -R; x <= R; x++) {
        int rx = proc(x) == 0 ? 0 : (proc(x) > 0 ? proc(x) + 4 : proc(x) - 4);
        for (int y = -R; y <= R; y++) {
            int ry = proc(y) == 0 ? 0 : (proc(y) > 0 ? proc(y) + 4 : proc(y) - 4);
            pmc_restore((char*)base); pmc_step(C.buttons[bi], rx, ry); pmc_canon(ref);
            pmc_restore((char*)base); pmc_step(C.buttons[bi], x, y); pmc_canon(cc);
            if (memcmp(ref, cc, cl)) bad++;
            (*checked)++;
        }
    }
    pmc_restore((char*)base); free(base); free(ref); free(cc);
    return bad;
}

// ---- driver
static long NROOT, ROOTCAP; static unsigned char* ROOT0; static unsigned char** ROOTENC; static long* ROOTLEN;
void pms_set_config(pms_cfg* c) { C = *c; }
int pms_add_root(void) {   // the current core state becomes a root (stored XOR-RLE encoded against the first root)
    long n = pmc_state_size();
    unsigned char* b = malloc(n); pmc_save((char*)b);
    if (!ROOT0) { ROOT0 = b; }
    if (NROOT >= ROOTCAP) { ROOTCAP = ROOTCAP ? 2 * ROOTCAP : 1024; ROOTENC = realloc(ROOTENC, ROOTCAP * sizeof(void*)); ROOTLEN = realloc(ROOTLEN, ROOTCAP * sizeof(long)); }
    unsigned char* e = malloc(2 * n + 64); long l = enc(b, ROOT0, n, e);
    ROOTENC[NROOT] = realloc(e, l + 1); ROOTLEN[NROOT] = l;
    if (b != ROOT0) free(b);
    return NROOT++;
}
static void root_blob(long i, unsigned char* out) { dec(ROOTENC[i], ROOTLEN[i], ROOT0, pmc_state_size(), out); }
typedef struct { long depth, frontier, new_states, new_goal, new_oom, steps, expanded, sens, insens, dup; double secs; } dstat_t;
static dstat_t DST[1024]; static int NDST;
int pms_ndepths(void) { return NDST; }
void pms_depth_stat(int d, long* out, double* secs) {
    dstat_t* s = &DST[d]; long v[10] = {s->depth, s->frontier, s->new_states, s->new_goal, s->new_oom, s->steps, s->expanded, s->sens, s->insens, s->dup};
    memcpy(out, v, sizeof v); *secs = s->secs;
}
long pms_stat(int k) {
    switch (k) {
        case 0: return K->nstates; case 1: return K->arena_off; case 2: return K->hcoll; case 3: return K->merge_mismatch;
        case 4: return K->err; case 5: return K->full_store; case 6: return K->oom_events[0]; case 7: return K->oom_events[1];
        case 8: return K->oom_events[2]; case 9: return NW; case 10: return K->oom_events[3]; case 11: return K->fast_insens;
    }
    if (k >= 100 && k < 100 + MAXG + 66) return K->goal_first[k - 100];
    return -1;
}
int pms_rec(long id, long* out) {
    if (id < 1 || id > K->nstates) return -1;
    rec_t* r = &IDX[id]; out[0] = r->parent; out[1] = r->input; out[2] = r->depth; out[3] = r->flags; out[4] = r->goal; return 0;
}
// restore state id into the core (for reports / replays)
int pms_restore_id(long id) { if (id < 1 || id > K->nstates) return -1; unsigned char* b = malloc(BLOBLEN); int r = load_state(id, b); if (!r) pmc_restore((char*)b); free(b); return r; }

int pms_run(void) {
    mkdir(C.dir, 0755);
    BLOBLEN = pmc_state_size();
    g_canon = malloc(1 << 16); g_blob = malloc(BLOBLEN); tmpc = malloc(1 << 16);
    pmc_restore((char*)ROOT0); CANLEN = pmc_canon(g_canon);
    ROOTCANON = malloc(CANLEN); memcpy(ROOTCANON, g_canon, CANLEN); ROOTBLOB = malloc(BLOBLEN); memcpy(ROOTBLOB, ROOT0, BLOBLEN);
    build_classes();
    K = mmap(0, sizeof(ctl_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); memset((void*)K, 0, sizeof(ctl_t));
    TABCAP = 1; while (TABCAP < 2 * C.max_states) TABCAP <<= 1; if (TABCAP < NSUB * 64) TABCAP = NSUB * 64; SUBCAP = TABCAP / NSUB;
    IDX = map_file("index.bin", (C.max_states + 1) * sizeof(rec_t));
    TAB = map_file("table.bin", TABCAP * sizeof(slot_t));
    AR = map_file("arena.bin", C.max_arena);
    uint32_t* fr = map_file("front.bin", 2 * C.max_states * sizeof(uint32_t));
    BL[0] = map_file("blob0.bin", C.max_blob); BLFD[0] = last_fd; BL[1] = map_file("blob1.bin", C.max_blob); BLFD[1] = last_fd;
    KEEP = map_file("keep.bin", C.max_blob);
    if (!IDX || !TAB || !AR || !fr || !BL[0] || !BL[1] || !KEEP) return -1;
    FR[0] = fr; FR[1] = fr + C.max_states;
    cur_fr = 0;
    // roots (depth 0)
    unsigned char* rb = malloc(BLOBLEN);
    for (long i = 0; i < NROOT; i++) {
        root_blob(i, rb); pmc_restore((char*)rb); pmc_canon(g_canon);
        int isnew; long id = insert(g_canon, rb, 0, (uint32_t)i, 0, F_ROOT, 0, &isnew);   // input field = root index
        if (isnew == 1) FR[0][K->cur_n++] = id;
    }
    free(rb);
    double t0 = now();
    NDST = 0;
    for (int depth = 1; depth <= C.max_depth && K->cur_n > 0; depth++) {
        double td = now();
        long s0 = K->steps, n0 = K->new_states, g0 = K->new_goal, o0 = K->new_oom, e0 = K->expanded, se0 = K->sens_pairs, in0 = K->insens_pairs, du0 = K->dup;
        K->cur_pos = 0; K->next_n = 0;
        int nw = C.nworkers;
        pid_t pids[64];
        for (int w = 0; w < nw; w++) {
            pid_t p = fork();
            if (p == 0) {
                if (C.use_watch && watch_open() < 0) NW = 0;
                if (C.log_edges) { char ep[700]; snprintf(ep, sizeof ep, "%s/edges_%03d_%d.bin", C.dir, depth, w); EDGES = fopen(ep, "wb"); }
                unsigned char* base = malloc(BLOBLEN);
                long i;
                long nitems = K->cur_n * C.nbuttons;      // work item = (frontier state, button)
                long ch = nitems / (16 * nw); if (ch < 1) ch = 1; if (ch > 8) ch = 8;
                while ((i = __sync_fetch_and_add(&K->cur_pos, ch)) < nitems) {
                    for (long j = i; j < i + ch && j < nitems; j++) {
                        expand(FR[cur_fr][j / C.nbuttons], depth, base, j % C.nbuttons);
                        if (j % C.nbuttons == 0) __sync_fetch_and_add(&K->expanded, 1);
                        if (K->err) { __sync_fetch_and_add(&K->steps, L_steps); _exit(1); }
                    }
                }
                __sync_fetch_and_add(&K->steps, L_steps); __sync_fetch_and_add(&K->dup, L_dup);
                if (EDGES) fclose(EDGES);
                _exit(0);
            }
            pids[w] = p;
        }
        for (int w = 0; w < nw; w++) { int st; waitpid(pids[w], &st, 0); }
        dstat_t* s = &DST[NDST++];
        s->depth = depth; s->frontier = K->cur_n; s->new_states = K->new_states - n0; s->new_goal = K->new_goal - g0;
        s->new_oom = K->new_oom - o0; s->steps = K->steps - s0; s->expanded = K->expanded - e0; s->sens = K->sens_pairs - se0;
        s->insens = K->insens_pairs - in0; s->dup = K->dup - du0; s->secs = now() - td;
        fprintf(stderr, "depth %d: frontier %ld expanded %ld new %ld (goal %ld, oom %ld) steps %ld (%.0f/s) sens %ld insens %ld total %ld arena %.1f MB %.1fs\n",
                depth, s->frontier, s->expanded, s->new_states, s->new_goal, s->new_oom, s->steps, s->steps / (s->secs + 1e-9),
                s->sens, s->insens, K->nstates, K->arena_off / 1048576.0, s->secs);
        if (K->err || K->full_store) break;
        for (long j = 0; j < K->cur_n; j++) { rec_t* r = &IDX[FR[cur_fr][j]]; if (r->bwhere >= 2) r->bwhere = 0; }
        cur_fr ^= 1; K->cur_n = K->next_n; K->blob_off[cur_fr ^ 1] = 0;
        madvise(BL[cur_fr ^ 1], C.max_blob, MADV_DONTNEED);   // free the disk blocks of the recycled buffer
        fallocate(BLFD[cur_fr ^ 1], FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, 0, C.max_blob);
        if (now() - t0 > C.time_limit) break;
    }
    return K->err ? -K->err : NDST;
}
long pms_frontier_n(void) { return K->cur_n; }
long pms_frontier_id(long i) { return FR[cur_fr][i]; }
// one core step from python with the per-step model checks: returns MXCSR exception flags (low 6 bits) | stub flag
// count << 8; *trig = trigger goal (index + 1 or 0), *cam = camera invariant result (0 = holds)
unsigned pms_step_checked(unsigned b, int x, int y, int* trig, int* cam) {
    pmc_clear_flags(); mx_clear(); pmc_step(b, x, y);
    unsigned m = _mm_getcsr() & 0x3F;
    *trig = pmc_goal_trigger; *cam = pmc_cam_check();
    return m | (unsigned)pmc_flags() << 8;
}

int pms_watch_test(void) { int r = watch_open(); fprintf(stderr, "watch_open -> %d (stickAxis %p len %d, partner stick %p len %d)\n", r,
    pms_stickaxis_addr(), pms_stickaxis_len(), pms_pstick_addr(), pms_pstick_len()); return r; }

// debug: one watched step from the current core state; returns traps, sets *sens and the first disallowed IPs
int pms_probe(unsigned b, int x, int y, int* sens, unsigned long* ips) {
    if (NW <= 0 && watch_open() <= 0) return -1;
    g_sens = 0; g_traps = 0; g_nbad = 0; watch(1); pmc_step(b, x, y); watch(0);
    *sens = g_sens; for (int i = 0; i < g_nbad && i < 16; i++) ips[i] = g_badip[i];
    return g_traps;
}
