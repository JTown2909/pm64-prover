"""leafmap.py CERT x0 x1 z0 z1 [y0 y1]: walk a (possibly truncated) certificate's split tree without verifying and
count leaves per 5x5 unit square of the leaf centre (prover diagnostic only; not part of any proof)."""
import sys, collections
def main():
    f = open(sys.argv[1]); f.readline(); f.readline()
    pos = f.tell(); l3 = f.readline()
    if not l3.startswith('rayenum'): f.seek(pos)
    a = [float(v) for v in sys.argv[2:]] + ([] if len(sys.argv) > 6 else [25.0, 70.0])
    cnt = collections.Counter(); stack = [tuple(a[:6])]; n = 0
    for l in f:
        t = l.split()
        if not stack or not t: break
        c = stack.pop()
        try:
            if t[0] == 'S':
                d = int(t[1]); v = float.fromhex(t[2])
                if d > 2: stack.append(c); stack.append(c); continue
                lo = list(c); hi = list(c); lo[2*d+1] = v; hi[2*d] = v
                stack.append(tuple(hi)); stack.append(tuple(lo))
            elif t[0] in ('L', 'M', 'E', 'F'):
                n += 1; cnt[(int((c[0]+c[1])/2//5*5), int((c[2]+c[3])/2//5*5))] += 1
        except Exception: break
    print('leaves', n)
    for k, v in cnt.most_common(int(sys.argv[8]) if len(sys.argv) > 8 else 12): print(k, v)
main()
