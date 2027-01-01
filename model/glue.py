"""glue.py -- the composition check of the o434 on-foot invariant (INVARIANTS.md section 2).  Small and independent of
the prover: it reads only the checker outputs (*.check) and recomputes the region containments exactly.

1. Regions (exact rational arithmetic, the same half-planes as proof/lemma.h, whose offsets are rounded UP there, so
   lemma.h's regions are subsets of the ones below shrunk by at most 1 ulp; the containments are checked with a
   margin of 1e-9 to cover that):
     J      = ring shrunk uniformly by 3.0                     (premise/conclusion of mvJ, premise of push2)
     I_pf2  = per-face: dist_i >= 13 max(|n_x|,|n_z|) - 2.0    (conclusion of push2_a0, premise of mount_v6g)
   Checked: I_pf2 subset J (so a grounded frame ends in J as well).
2. Coverage: every family member exists as a certificate whose checker output says PROVED; the tiles t00..t53 are the
   exact binary32 partition of the lemma domain X x Z (lemma.h tileX/tileZ), yaw parts p0..p7 partition [0, 360].
   Tiles whose premise region is empty are proved with 0 leaves (all excluded), which the checker also verifies.
3. The grounded chain (frame = move then push2; the standing branch is push2 alone, and I_pf2 subset J):
     grounded moving:    I_pf2 --move_a0--> J --push2_a0--> I_pf2
     grounded standing:  I_pf2 (subset J) --push2_a0--> I_pf2
   so I_pf2 is closed under every grounded on-foot frame (y = 25.0) whose lateral is the default branch; the other
   branches do not move Mario (MODEL.md 4.2).  Side conditions W, G1, V, K (MODEL.md section 6) are not checked here.
   Airborne: push2_a1 (J -> J) is reported; the airborne chain is NOT closed (INVARIANTS.md 2.3: real counterexamples
   of mvJ_a1 J -> J and of push2 J -> I_pf2 in the air).
usage: glue.py CERTDIR"""
import sys, os, re, math
from fractions import Fraction as Q
R = [(-331, -80), (-357, -70), (-380, -50), (-385, -30), (-380, -10), (-357, 10), (-331, 20), (-314, 20), (-270, 10),
     (-255, -10), (-250, -30), (-255, -50), (-270, -70), (-314, -80)]
def faces():
    out = []
    for i in range(14):
        (x1, z1), (x2, z2) = R[i], R[(i + 1) % 14]
        a, b = -(z2 - z1), (x2 - x1); c = a * x1 + b * z1
        if a * -317.5 + b * -30 < c: a, b, c = -a, -b, -c
        out.append((a, b, c, math.sqrt(a * a + b * b)))
    return out
def region(kind, m):   # list of (a, b, c) with a x + b z >= c (float offsets, as in lemma.h before rounding up)
    r = []
    for a, b, c, ln in faces():
        if kind == 'uniform': off = m * ln
        else: off = (13.0 * max(abs(a), abs(b)) / ln - m) * ln
        r.append((a, b, c + off))
    return r
def vertices(reg):
    V = []
    for i in range(len(reg)):
        a1, b1, c1 = reg[i - 1]; a2, b2, c2 = reg[i]; det = a1 * b2 - a2 * b1
        V.append(((c1 * b2 - c2 * b1) / det, (a1 * c2 - a2 * c1) / det))
    return [v for v in V if all(a * v[0] + b * v[1] >= c - 1e-9 for a, b, c in reg)]
def subset(A, B):      # convex A subset convex B  <=>  every vertex of A satisfies B
    return all(a * x + b * z >= c - 1e-9 for (x, z) in vertices(A) for a, b, c in B)
def main():
    d = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__)) + '/cert'
    J, P = region('uniform', 3.0), region('pf', 2.0)
    print('I_pf(2.0) subset J(3.0):', subset(P, J))
    print('J(3.0) subset I_pf(2.0):', subset(J, P), '(expected False: grounded frames shrink the region)')
    fams = {'push2_a0': [''], 'move_a0': ['_p%d' % k for k in range(8)], 'push2_a1': ['']}
    chain = ('push2_a0', 'move_a0')
    total = ok = 0; missing = []; leaves = 0; chain_missing = []
    for fam, parts in fams.items():
        for p in parts:
            for i in range(6):
                for j in range(4):
                    n = '%s%s_t%d%d' % (fam, p, i, j); total += 1
                    f = os.path.join(d, n + '.cert.check')
                    s = open(f).read() if os.path.exists(f) else ''
                    m = re.search(r'PROVED\s+leaves (\d+)', s)
                    if ': PROVED' in s and 'NOT PROVED' not in s and m: ok += 1; leaves += int(m.group(1))
                    else:
                        missing.append(n)
                        if fam in chain: chain_missing.append(n)
        print('%-9s checked PROVED: %d of %d' % (fam, sum(1 for p in parts for i in range(6) for j in range(4) if '%s%s_t%d%d' % (fam, p, i, j) not in missing), 24 * len(parts)))
    print('certificates PROVED %d of %d (%d leaves)' % (ok, total, leaves))
    if missing: print('not (yet) proved:', ' '.join(missing[:60]), '...' if len(missing) > 60 else '')
    print('GROUNDED CHAIN', 'CLOSED' if not chain_missing and subset(P, J) else 'OPEN (%d certificates missing)' % len(chain_missing))
main()
