"""Ice Staircase respawn windows (validation 3b, first part).  Start: emulator frame 225+119 of ice_resp (frame f is
counted from the clip C-down; neutral stick during the fall, as icemenu t8).  For EVERY raw stick (x, y) in
[-128, 127]^2 and two schedules -- 'both' (stick on frames 120 and 121) and 'f120' (stick on 120, neutral on 121) --
step the core, merge raw sticks by the exact canonical state after frame 121, then run each distinct state neutral to
frame 149 and classify it with icemenu's rule (first frame > 120 with action 10, or action 0/1/2 with no partner
action; OOB = y within 0.5 of -20, x < -187, z > -20; no landing = loops).  Compare with icemenu t8 cell by cell."""
import sys, os, json, time, math, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
from multiprocessing import Pool
F0 = 225
def init():
    global c, L, s119
    c, R = start_from_rec('ice_resp', F0 + 119)
    L = C.CDLL(SO); L.pms_summary.argtypes = [C.POINTER(C.c_float), C.POINTER(C.c_int)]
    L.pms_step_checked.restype = C.c_uint; L.pms_step_checked.argtypes = [C.c_uint, C.c_int, C.c_int, C.POINTER(C.c_int), C.POINTER(C.c_int)]
    s119 = c.save()
def summ():
    f = (C.c_float * 8)(); n = (C.c_int * 8)(); L.pms_summary(f, n); return f, n
def after121(mode, x, y):
    c.restore(s119); c.step(0, x, y)
    if mode == 'both': c.step(0, x, y)
    else: c.step(0, 0, 0)
    return c.canon()
def classify(blob):
    c.restore(blob); land = None; ev = set(); t = C.c_int(); cm = C.c_int()
    # frame 121 state is the start; icemenu checks rows f > 120 (f = 121 included)
    f, n = summ()
    rows = [(121, f[0], f[1], f[2], n[0], n[1])]
    for fr in range(122, 150):
        m = L.pms_step_checked(0, 0, 0, C.byref(t), C.byref(cm))
        if m & 0x01: ev.add('fpu_invalid')
        if m >> 8: ev.add('stub')
        if t.value: ev.add('trigger')
        if cm.value: ev.add('cam')
        f, n = summ(); rows.append((fr, f[0], f[1], f[2], n[0], n[1]))
    for (fr, x, y, z, act, pas) in rows:
        if act == 10 or (act in (0, 1, 2) and pas == 0): land = (fr, x, y, z); break
    if land is None: out = 'no landing'
    elif abs(land[2] + 20) < 0.5 and land[1] < -187 and land[3] > -20: out = 'OOB(%.2f,%.2f)' % (land[1], land[3])
    else: out = 'inbounds(%.1f,%.1f,%.1f)' % (land[1], land[2], land[3])
    return out, land, sorted(ev)
def work(args):
    mode, xs = args
    groups = {}
    for x in xs:
        for y in range(-128, 128):
            k = after121(mode, x, y)
            if k not in groups: groups[k] = [c.save(), []]
            groups[k][1].append((x, y))
    res = []
    for k, (blob, raws) in groups.items():
        out, land, ev = classify(blob)
        res.append((k, out, land, ev, raws))
    return res
if __name__ == '__main__':
    t0 = time.time(); allres = {}
    for mode in ('both', 'f120'):
        chunks = [(mode, list(range(a, min(a + 16, 128)))) for a in range(-128, 128, 16)]
        with Pool(4, initializer=init) as p: parts = p.map(work, chunks)
        # merge across chunks by canonical state (exact)
        merged = {}
        for part in parts:
            for (k, out, land, ev, raws) in part:
                if k in merged:
                    assert merged[k][0] == out, 'same canonical state, different outcome'
                    merged[k][3].extend(raws)
                else: merged[k] = [out, land, ev, list(raws)]
        raw2 = {}
        for k, (out, land, ev, raws) in merged.items():
            for r in raws: raw2[tuple(r)] = (out, ev)
        allres[mode] = dict(distinct_states=len(merged), raw=raw2)
        print(mode, 'raw sticks', len(raw2), 'distinct states after frame 121', len(merged), '%.0fs' % (time.time() - t0), flush=True)
    # compare with icemenu t8 (emulator) cell by cell
    t8 = json.load(open('@PM64_SCRATCH@/icemenu/outcomes.json'))['polar_t8']
    cmp = {}
    def cat(o): return 'O' if o.startswith('OOB') else ('.' if o == 'no landing' else 'i')
    strings = {}
    for key, v in t8.items():
        mode, mag, a = key.split('|')
        if mode not in allres: continue
        rx, ry = v['raw']; mine = allres[mode]['raw'][(rx, ry)][0]
        same = mine == v['outcome']
        cmp.setdefault((mode, mag), [0, 0, []])
        cmp[(mode, mag)][0 if same else 1] += 1
        if not same: cmp[(mode, mag)][2].append((int(a), v['outcome'], mine))
        strings.setdefault((mode, mag), {})[int(a)] = cat(mine)
    for k, (ok, bad, ex) in sorted(cmp.items()):
        print('t8 %s mag %s: %d cells identical outcome string, %d differ %s' % (k[0], k[1], ok, bad, ex[:5]))
    for k, d in sorted(strings.items()):
        print('%s mag %s: %s' % (k[0], k[1], ''.join(d[a] for a in sorted(d))))
    # windows as angle ranges (icemenu raw() rounding), for the report
    def windows(mode, mag, step):
        cells = []
        for a in range(0, 360, step):
            x, y = int(round(mag * math.sin(math.radians(a)))), int(round(mag * math.cos(math.radians(a))))
            cells.append((a, cat(allres[mode]['raw'][(x, y)][0])))
        out = {}; 
        for a, k in cells: out.setdefault(k, []).append(a)
        def rng(l):
            r = []; s = p = l[0]
            for v in l[1:]:
                if v == p + step: p = v; continue
                r.append('%d-%d' % (s, p) if s != p else '%d' % s); s = p = v
            r.append('%d-%d' % (s, p) if s != p else '%d' % s); return r
        return {k: rng(v) for k, v in out.items()}
    W = {'%s|%d' % (m, g): windows(m, g, st) for (m, g, st) in [('both', 70, 1), ('f120', 70, 1), ('both', 40, 2), ('f120', 40, 2)]}
    for k, v in W.items(): print('windows', k, 'OOB:', v.get('O'), 'loop:', v.get('.'))
    summ_all = {}
    for mode in allres:
        cnt = {}
        for r, (o, ev) in allres[mode]['raw'].items(): cnt[cat(o)] = cnt.get(cat(o), 0) + 1
        summ_all[mode] = dict(raw_counts=cnt, distinct_states=allres[mode]['distinct_states'],
                              oob_landings=sorted(set(o for r, (o, ev) in allres[mode]['raw'].items() if o.startswith('OOB'))),
                              events=sorted(set(e for r, (o, ev) in allres[mode]['raw'].items() for e in ev)))
        print(mode, summ_all[mode])
    json.dump(dict(windows=W, summary=summ_all, t8_compare={'%s|%s' % k: v for k, v in cmp.items()},
                   grid={m: {'%d,%d' % r: o for r, (o, ev) in allres[m]['raw'].items()} for m in allres}),
              open('@PM64_PROVER@/work/ice_windows.json', 'w'))
    print('done %.0fs' % (time.time() - t0))
