"""Recover JP 1.0 RAM addresses of the decomp globals the core uses.
Per-file .data/.bss layout comes from a 32-bit (o32-like: 4-byte pointers, -malign-double, ABI alignment,
definition order, tentative definitions as COMMON) host compile of the same decomp file (build/o32/*.o).
Each (file, section) is anchored by: JP symbol_addrs.txt names, bss/*.c ordering files, or a unique byte-pattern
match of the file's initialized data in the JP RAM image.  US-address names (D_XXXXXXXX) are used as a consistency
check on the relative layout. Output: work/jp_addrs.json"""
import subprocess, re, json, sys, zlib, os
from elftools.elf.elffile import ELFFile
P = '@PM64_PROVER@/'
D = P + '../decomp/pm/'
jpsym = {}
for l in open(D + 'ver/jp/symbol_addrs.txt'):
    m = re.match(r'\s*(\w+)\s*=\s*0x([0-9A-Fa-f]+)', l)
    if m: jpsym[m.group(1)] = int(m.group(2), 16)
ram = zlib.decompress(open(sys.argv[1] if len(sys.argv) > 1 else os.environ.get('PMC_SHM', '/dev/shm/pmcore2/') + 'ice.ram0', 'rb').read())
def objsyms(path):
    out = []
    with open(path, 'rb') as f:
        elf = ELFFile(f)
        secs = {i: s for i, s in enumerate(elf.iter_sections())}
        st = elf.get_section_by_name('.symtab')
        for s in st.iter_symbols():
            if s['st_info']['type'] != 'STT_OBJECT': continue
            sh = s['st_shndx']
            if sh == 'SHN_COMMON': out.append((s.name, 'COMMON', 0, s['st_size'], None)); continue
            if not isinstance(sh, int): continue
            sec = secs[sh].name
            if not (sec.startswith('.data') or sec.startswith('.bss') or sec.startswith('.rodata')): continue
            data = None
            if sec.startswith('.data') or sec.startswith('.rodata'):
                d = secs[sh].data(); data = d[s['st_value']:s['st_value'] + s['st_size']]
            out.append((s.name, sec, s['st_value'], s['st_size'], data))
    return out
# US->JP deltas measured on sections that have JP anchors (see report): engine1 .data +0x190 (partners, actions),
# engine1 .bss +0x1C0 (engine1_pre/post_bss), main -0x20
US_REGIONS = [(0x800F7000, 0x800F9000, 0x190, 'engine1 data'), (0x8010C900, 0x80110000, 0x1C0, 'engine1 bss'),
              (0x80070000, 0x800B5000, -0x20, 'main')]
res, unresolved, report = {}, [], []
files = open(P + 'build/files.txt').read().split() + open(P + 'build/bssfiles.txt').read().split() + ['world/surfaces', 'input']
bss_files = set(open(P + 'build/bssfiles.txt').read().split())
for f in files:
    syms = objsyms(P + 'build/o32/' + f.replace('/', '_') + '.o')
    bysec = {}
    for s in syms: bysec.setdefault(s[1], []).append(s)
    for sec, lst in bysec.items():
        if sec == 'COMMON' or sec.startswith('.rodata'): continue
        if sec.startswith('.bss'):
            # KMC GCC emits function-local statics (name.N) before the file-scope BSS variables (checked on
            # partners.c: _use_partner_ability's PartnerCommand sits just below PartnerCommandState)
            loc = sorted([x for x in lst if '.' in x[0]], key=lambda x: x[2]); glb = sorted([x for x in lst if '.' not in x[0]], key=lambda x: x[2])
            if loc and glb:
                g0 = glb[0][2]; o = 0; lst2 = []
                for x in loc: lst2.append((x[0], x[1], o, x[3], x[4])); o += (x[3] + 3) & ~3
                lst = lst2 + [(x[0], x[1], x[2] - g0 + o, x[3], x[4]) for x in glb]
        anchors = []
        for (n, _, off, sz, data) in lst:
            if n in jpsym: anchors.append(('jpsym', n, jpsym[n] - off))
        if sec.startswith('.data'):
            for (n, _, off, sz, data) in lst:
                if sz < 12 or not data or data.count(0) > sz * 3 // 4: continue
                pat = b''.join(data[i:i + 4][::-1] for i in range(0, sz - sz % 4, 4))
                hits = [m.start() for m in re.finditer(re.escape(pat), ram[:0x400000])]
                if len(hits) == 1: anchors.append(('pattern', n, 0x80000000 + hits[0] - off))
        if not anchors:
            # US-address names + the US->JP delta of the surrounding region (from sections anchored above)
            for (n, _, off, sz, data) in lst:
                m = re.fullmatch(r'D_(80[0-9A-F]{6})', n)
                if m:
                    us = int(m.group(1), 16)
                    for lo, hi, dl, why in US_REGIONS:
                        if lo <= us < hi: anchors.append(('us+delta(%s)' % why, n, us + dl - off)); break
        bases = sorted(set(a[2] for a in anchors))
        if not bases:
            for (n, _, off, sz, data) in lst: unresolved.append((f, sec, n))
            continue
        if len(bases) > 1: report.append(('CONFLICT', f, sec, [(a[0], a[1], hex(a[2])) for a in anchors]))
        # choose the base with most anchors
        best = max(bases, key=lambda b: sum(1 for a in anchors if a[2] == b))
        # US-name consistency: D_XXXXXXXX relative offsets
        us = [(int(n[2:10], 16) - off, n) for (n, _, off, sz, d) in lst if re.fullmatch(r'D_80[0-9A-F]{6}', n)]
        if len(set(u[0] for u in us)) > 1: report.append(('US-INCONSISTENT', f, sec, us))
        for (n, _, off, sz, data) in lst:
            if f in bss_files or n not in res:
                res[n] = dict(addr=best + off, size=sz, file=f, sec=sec, how=[(a[0], a[1]) for a in anchors if a[2] == best][:2])
        report.append(('OK', f, sec, hex(best), [(a[0], a[1]) for a in anchors if a[2] == best][:3], 'US delta' if not us else hex(best - us[0][0])))
json.dump(res, open(P + 'work/jp_addrs.json', 'w'), indent=0)
for r in report: print(*r)
print('unresolved:', len(unresolved)); 
for u in unresolved: print('  ', *u)
