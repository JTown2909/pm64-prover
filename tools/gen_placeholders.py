"""Iteratively compile the decomp files listed in build/files.txt for the host and create placeholder headers for
generated headers (sprite/anim ids, ld_addrs.h) that the asset build would normally produce.
Placeholder ids are distinct large values; real values for ids that matter are in host/inc/anim_ids_known.h."""
import subprocess, re, os, sys
P = '@PM64_PROVER@/'
D = P + '../decomp/pm/'
INC = P + 'host/inc/'
idsf = P + 'build/ids.txt'
ids = set(open(idsf).read().split()) if os.path.exists(idsf) else set()
files = open(P + 'build/files.txt').read().split()
def regen():
    anim = sorted(i for i in ids if not i.endswith(('_ROM_START', '_ROM_END', '_VRAM')))
    ld = sorted(i for i in ids if i.endswith(('_ROM_START', '_ROM_END', '_VRAM')))
    with open(INC + 'pmcore_ids.h', 'w') as f:
        f.write('// pmcore: placeholder values for generated sprite/anim ids (asset build not available).\n'
                '// Real values (where they matter) are in anim_ids_known.h, included first.\n#pragma once\n#include "anim_ids_known.h"\n')
        for k, i in enumerate(anim):
            f.write('#ifndef %s\n#define %s (0x7F000000 + %d) /* placeholder */\n#endif\n' % (i, i, k))
    with open(INC + 'ld_addrs.h', 'w') as f:
        f.write('// pmcore: linker symbols (ROM/VRAM addresses) are irrelevant on host; dma_copy is stubbed\n#pragma once\n')
        for i in ld: f.write('extern Addr %s;\n' % i)
    open(idsf, 'w').write('\n'.join(sorted(ids)))
for it in range(200):
    changed = False
    for f in files:
        r = subprocess.run([P + 'build/cc.sh', D + 'src/' + f + '.c', '-o', '/dev/null'], capture_output=True, text=True)
        for m in re.finditer(r'fatal error: ([^:]+): No such file', r.stderr):
            h = m.group(1); os.makedirs(os.path.dirname(INC + h) or INC, exist_ok=True)
            open(INC + h, 'w').write('// pmcore placeholder for generated header %s\n#include "pmcore_ids.h"\n' % h); changed = True
        for m in re.finditer(r"'([A-Za-z0-9_]+)' undeclared", r.stderr):
            if m.group(1) not in ids: ids.add(m.group(1)); changed = True
        errs = [l for l in r.stderr.splitlines() if 'error' in l and 'undeclared' not in l and 'fatal' not in l]
        if errs and not changed: print(f, errs[:3])
    regen()
    if not changed: break
print('ids', len(ids))
