"""Check a tiled lemma family: run the checker on every complete certificate not yet checked (result cached in
<cert>.check), then decide coverage: the family holds on the whole domain iff every tile t_ij has a PROVED tile
certificate or all 25 of its sub-tile certificates (t_ij_sab) are PROVED.  usage: check_family.py FAMILY [checker]"""
import sys, os, subprocess, glob
D = os.path.dirname(os.path.abspath(__file__)); fam = sys.argv[1]; chk = sys.argv[2] if len(sys.argv) > 2 else 'checker17'
def proved(name):
    c = '%s/cert8/%s.cert' % (D, name)
    if not os.path.exists(c): return None
    if 'END' not in open(c).read()[-64:]: return None
    r = c + '.check'
    if not os.path.exists(r) or os.path.getmtime(r) < os.path.getmtime(c):
        out = subprocess.run(['nice', '%s/%s' % (D, chk), '%s/data/kzn18_world.txt' % D, c], capture_output=True, text=True).stdout
        open(r, 'w').write(out)
    return 'PROVED' in open(r).read()
ok_all = True; rep = []
for i in range(6):
    for j in range(4):
        t = '%s_t%d%d' % (fam, i, j)
        p = proved(t)
        if p: rep.append('%s PROVED (tile)' % t); continue
        subs = ['%s_s%d%d' % (t, a, b) for a in range(5) for b in range(5)]
        def sub_ok(s):
            if proved(s): return True
            qs = ['%s_q%d%d' % (s, c, d) for c in range(5) for d in range(5)]
            return all(proved(q) for q in qs) if any(os.path.exists('%s/cert8/%s.cert' % (D, q)) for q in qs) else False
        ps = [sub_ok(s) for s in subs]
        if all(ps): rep.append('%s PROVED (25 sub-tiles)' % t); continue
        ok_all = False
        rep.append('%s NOT covered: tile %s, sub-tiles proved %d/25, missing %s' % (t, p, sum(1 for q in ps if q), [s[-3:] for s, q in zip(subs, ps) if not q][:8]))
print('\n'.join(rep)); print('FAMILY %s: %s' % (fam, 'PROVED ON THE WHOLE DOMAIN' if ok_all else 'NOT COMPLETE'))
