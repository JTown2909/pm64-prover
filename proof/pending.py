"""List the pending (not yet finished with exit 0) sub-tiles / sub-sub-tiles of a tiled family."""
import sys, os, glob
D = os.path.dirname(os.path.abspath(__file__)) + '/cert8/'; fam = sys.argv[1]
def ok(n):
    p = D + n + '.log'
    return os.path.exists(p) and open(p).read().rstrip().endswith('exit 0') and ('FAILED 0' in open(p).read())
out = []
for i in range(6):
    for j in range(4):
        t = '%s_t%d%d' % (fam, i, j)
        if ok(t): continue
        for a in range(5):
            for b in range(5):
                s = '%s_s%d%d' % (t, a, b)
                if ok(s): continue
                qs = ['%s_q%d%d' % (s, c, d) for c in range(5) for d in range(5)]
                if any(os.path.exists(D + q + '.log') for q in qs): out += [q for q in qs if not ok(q)]
                else: out.append(s)
print('\n'.join(out))
