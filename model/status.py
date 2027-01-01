"""status.py: per family, the state of every certificate: PROVED (checker4), NOT PROVED (checker4 rejected),
timed out / aborted (prover), running or not run.  Reads model/cert/*.log and *.check only."""
import os, re, collections
D = os.path.dirname(os.path.abspath(__file__)) + '/cert/'
fams = [('push2_a0', ['']), ('move_a0', ['_p%d' % k for k in range(8)]), ('push2_a1', ['']), ('mvJ_a1', ['_p%d' % k for k in range(8)])]
for fam, parts in fams:
    st = collections.Counter(); lv = 0; M = 0; notes = collections.defaultdict(list)
    for p in parts:
        for i in range(6):
            for j in range(4):
                n = '%s%s_t%d%d' % (fam, p, i, j); lg = D + n + '.log'; ck = D + n + '.cert.check'
                if os.path.exists(ck):
                    s = open(ck).read(); m = re.search(r'PROVED\s+leaves (\d+)', s); mm = re.search(r'seam-split leaves (\d+)', s)
                    if ': PROVED' in s and m: st['proved'] += 1; lv += int(m.group(1)); M += int(mm.group(1)) if mm else 0; continue
                    if 'NOT PROVED' in s: st['rejected'] += 1; notes['rejected'].append(n); continue
                if not os.path.exists(lg): st['not run'] += 1; continue
                s = open(lg).read()
                if 'ABORTED' in s: st['aborted (failed leaves)'] += 1; notes['aborted'].append(n)
                elif 'exit 124' in s: st['timed out'] += 1; notes['timeout'].append('t%d%d' % (i, j) + p)
                elif 'exit 0' in s: st['proved by prover, not yet checked'] += 1
                else: st['running'] += 1
    print('%-9s %s; leaves %d (seam-split %d)' % (fam, dict(st), lv, M))
    for k, v in notes.items(): print('    %s: %s' % (k, ' '.join(sorted(v))))
