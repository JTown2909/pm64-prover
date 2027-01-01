"""manifest.py: verbatim-text and trusted-file manifest for the Phase 4 certificates.
1. Re-extracts every decomp function of proof/extract.py from the decomp sources into a temporary directory (same code,
   OUT redirected) and checks that the result is byte-identical to proof/gen/verbatim.inc and that every SHA-256 in
   proof/gen/verbatim_manifest.json matches.
2. Prints SHA-256 of the trusted files (checker side) so that a certificate check can be tied to exact sources."""
import hashlib, json, os, subprocess, sys, tempfile, shutil
P = '@PM64_PROVER@/proof/'
M = '@PM64_PROVER@/model/'
src = open(P + 'extract.py').read()
d = tempfile.mkdtemp(dir=M + 'tmp')
s2 = src.replace("OUT = os.path.dirname(os.path.abspath(__file__)) + '/gen/'", "OUT = %r" % (d + '/'))
assert s2 != src
open(d + '/extract_tmp.py', 'w').write(s2)
subprocess.run([sys.executable, '-I', d + '/extract_tmp.py'], check=True, capture_output=True)
new = open(d + '/verbatim.inc').read(); old = open(P + 'gen/verbatim.inc').read()
man = json.load(open(P + 'gen/verbatim_manifest.json')); man2 = json.load(open(d + '/verbatim_manifest.json'))
print('verbatim.inc re-extracted from the decomp: %s (%d functions)' % ('IDENTICAL' if new == old else 'DIFFERENT', len(man)))
print('per-function SHA-256 match:', all(a['sha256_emitted'] == b['sha256_emitted'] for a, b in zip(man, man2)) and len(man) == len(man2))
shutil.rmtree(d)
for f in ['ia.h', 'absw.h', 'engine.h', 'engine.cpp', 'run.h', 'lemma.h', 'inv.h', 'inv_steps.h', 'checker4.cpp', 'gen/verbatim.inc', 'gen/consts.h', 'data/kzn18_world.txt']:
    print('%s  %s' % (hashlib.sha256(open(P + f, 'rb').read()).hexdigest(), 'proof/' + f))
for f in ['glue.py', 'src/cworld.c']:
    print('%s  %s' % (hashlib.sha256(open(M + f, 'rb').read()).hexdigest(), 'model/' + f))
