"""Estimate the fraction of a lemma's (x, z) domain area already finished in a partial certificate (DFS order)."""
import sys, struct
def prev(v):
    b = struct.unpack('<i', struct.pack('<f', v))[0]
    if v > 0: b -= 1
    elif v < 0: b += 1
    else: return -1.4e-45
    return struct.unpack('<f', struct.pack('<i', b))[0]
toks = open(sys.argv[1]).read().split()
i = toks.index('mr') + 2
import os
k = int(os.environ.get("PART", "-1"))
X0, X1, Z0, Z1 = (-392.0, -242.0, -88.0, 32.0) if k < 0 else (-392.0 + 37.5 * k, -392.0 + 37.5 * (k + 1), -88.0, 32.0)
total = (X1 - X0) * (Z1 - Z0); done = 0.0
# stack of (box, state) ; walk preorder
stack = [[X0, X1, Z0, Z1, 1.0]]   # weight = fraction of the parent's other dims (ignored: use area only for x/z splits)
def area(b): return (b[1] - b[0]) * (b[3] - b[2]) * b[4]
pending = [stack[0]]
while i < len(toks) and pending:
    t = toks[i]; i += 1
    node = pending.pop()
    if t == 'S':
        try: d = int(toks[i]); v = float.fromhex(toks[i + 1]); i += 2
        except (ValueError, IndexError): break
        a, b = list(node), list(node)
        if d == 0: a[1], b[0] = v, v
        elif d == 1: a[3], b[2] = v, v
        else: a[4] = b[4] = node[4] * 0.5
        pending.append(b); pending.append(a)
    elif t == 'E': i += 1; done += area(node)
    elif t in ('L', 'X', 'F'): done += area(node)
    elif t == 'END': break
print('%s: %.1f%% of the (x,z[,other-halving]) measure done' % (sys.argv[1], 100 * done / total))
