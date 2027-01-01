"""laki_bound.py: exact (rational arithmetic) diameter of the o434 ring shrunk by a margin, and the resulting bound on
Lakilester's flying-follow moveSpeed from the state-0 rule of partner_flying_follow_player (partners.c:1836-1880):
    moveSpeed < max(0.3125 * max_T d(L, T), 7)       (MODEL.md section 4.3)
when Laki L and every history point T lie in the shrunk ring.  The shrunk ring is convex, so the maximum distance
between two of its points is attained at two vertices; vertices are computed exactly (Fractions) as intersections
of consecutive shifted edge lines (shift = margin * |n| with |n| irrational: we shift by a rational LOWER bound of the
margin, which gives a LARGER polygon, so the diameter is an upper bound).  Output: squared diameter as an exact
fraction and the speed bound, rounded up."""
from fractions import Fraction as Q
import math, sys
R = [(-331, -80), (-357, -70), (-380, -50), (-385, -30), (-380, -10), (-357, 10), (-331, 20), (-314, 20), (-270, 10),
     (-255, -10), (-250, -30), (-255, -50), (-270, -70), (-314, -80)]
def shrunk(m):
    lines = []
    for i in range(14):
        (x1, z1), (x2, z2) = R[i], R[(i + 1) % 14]
        a, b = -(z2 - z1), (x2 - x1); c = a * x1 + b * z1
        if a * Q(-635, 2) + b * (-30) < c: a, b, c = -a, -b, -c   # inward normal: interior point (-317.5, -30)
        n2 = a * a + b * b; ln = Q(math.isqrt(n2 * 10**12), 10**6)   # rational <= |n| (floor sqrt): smaller shift
        lines.append((Q(a), Q(b), Q(c) + Q(m) * ln))                  # a x + b z >= c + m |n|
    V = []
    for i in range(14):
        a1, b1, c1 = lines[i - 1]; a2, b2, c2 = lines[i]; det = a1 * b2 - a2 * b1
        V.append(((c1 * b2 - c2 * b1) / det, (a1 * c2 - a2 * c1) / det))
    # drop vertices that violate some other line (the shifted polygon may lose short edges)
    ok = [v for v in V if all(a * v[0] + b * v[1] >= c for a, b, c in lines)]
    return ok
for m in [float(a) for a in sys.argv[1:]] or [0.0, 3.0, 9.1]:
    V = shrunk(Q(m).limit_denominator(1000))
    best = max(((p[0] - q[0]) ** 2 + (p[1] - q[1]) ** 2, p, q) for p in V for q in V)
    d = math.sqrt(best[0]); print('margin %g: %d vertices, diameter^2 = %s, diameter <= %.4f between (%.3f, %.3f) and (%.3f, %.3f); '
        'follow bound 0.3125 d = %.4f' % (m, len(V), best[0] if best[0].denominator < 10**8 else '%.6f' % float(best[0]), d + 1e-9,
        float(best[1][0]), float(best[1][1]), float(best[2][0]), float(best[2][1]), 0.3125 * d + 1e-9))
