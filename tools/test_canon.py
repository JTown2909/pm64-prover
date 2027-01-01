"""Check by result that the fields excluded from the canonical state as dead (DESIGN.md, Canonical state) do not
influence the future: on every k-th frame of a route, randomise all of them (in the host state), step the recorded
input for the next T frames, and compare canonical bytes with the unperturbed run after every frame."""
import sys, os, random, ctypes as C
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pmcore import *
tag = sys.argv[1]; every = int(sys.argv[2]) if len(sys.argv) > 2 else 5; T = int(sys.argv[3]) if len(sys.argv) > 3 else 4
DEAD = ['StickExtremeX', 'StickExtremeY', 'StickRetriggerStateX', 'StickRetriggerStateY', 'ContPadData',
        'gPlayerStatus.stickAxis', 'gPlayerStatus.curButtons', 'gPlayerStatus.pressedButtons', 'gPlayerStatus.heldButtons',
        'gPlayerStatus.stickXBuffer', 'gPlayerStatus.stickYBuffer', 'gPlayerStatus.inputBufPos',
        'gPartnerStatus.stickX', 'gPartnerStatus.stickY', 'gPartnerStatus.curButtons', 'gPartnerStatus.pressedButtons',
        'gPartnerStatus.heldButtons', 'gGameStatus.stickX', 'gGameStatus.stickY', 'gGameStatus.curButtons',
        'gGameStatus.pressedButtons', 'gGameStatus.heldButtons', 'gGameStatus.holdRepeatCounter', 'gGameStatus.holdDelayCounter',
        'gPlayerData.frameCounter', 'gPlayerData.partnerUsedTime', 'CurPlayerSpriteIndex',
        'sprComp*curRaster', 'sprComp*curPalette', 'sprComp*posOffset', 'sprComp*compPos', 'sprComp*rot.', 'sprComp*scale.']
R = Rec(tag); c = Core(); im = R.image(0); c.load(im, True); c.setup_partner(im); c.canon_setup()
targets = []
for v in range(c.nvars):
    vname = c.names[v]; fp = c.lib.pmc_fields(v); host = c.lib.pmc_var_ptr(vname.encode())
    addr, cnt, sz, noc = C.c_uint(), C.c_int(), C.c_int(), C.c_int(); c.lib.pmc_var_info(v, C.byref(addr), C.byref(cnt), C.byref(sz), C.byref(noc))
    if not addr.value or not host: continue
    i = 0; fl = []
    while fp[i].name is not None: fl.append((fp[i].name.decode(), fp[i].host_off, fp[i].size, fp[i].kind)); i += 1
    hsz = [x for x in [None]][0]
    for k in range(cnt.value):
        for (fn, hoff, size, kind) in fl:
            name = vname + ('[%d]' % k if cnt.value > 1 else '') + ('.' + fn if fn else '')
            hit = False
            for d in DEAD:
                if '*' in d:
                    vp, fpre = d.split('*'); hit |= vname.startswith(vp) and fn.startswith(fpre)
                else: hit |= name.startswith(d)
            if hit and kind in (0, 2): targets.append((name, v, k, hoff, size))
# element stride on the host: from pmc_state layout we need sizeof(T): read from two consecutive elements' addresses
def host_elem(v, k):
    base = c.lib.pmc_var_ptr(c.names[v].encode())
    if k == 0: return base
    # host stride = pmc_state_size contribution / count is not exported; use the VARS host_size via pmc_var_host_size
    return base + k * c.lib.pmc_var_host_size(v)
c.lib.pmc_var_host_size.restype = C.c_int
print('perturbed fields:', len(targets))
rng = random.Random(1); s0 = c.save(); cur = s0; bad = 0; checks = 0
for k in range(R.n - 1 - T):
    c.restore(cur)
    if k % every == 0:
        ref = []
        st = c.save()
        for j in range(T):
            b, x, y = R.inputs[k + j]; c.step(harness_to_n64_buttons(b), x, y); ref.append(c.canon())
        c.restore(st)
        for (name, v, e, hoff, size) in targets:
            a = host_elem(v, e) + hoff
            if name.endswith('inputBufPos'): val = rng.randrange(10).to_bytes(size, 'little')      # valid domain: buffer index 0..9
            elif name.endswith('curRaster'): val = (-1).to_bytes(size, 'little', signed=True)    # valid domain: raster index or -1
            else: val = bytes(rng.randrange(256) for _ in range(size))
            C.memmove(a, val, size)
        for j in range(T):
            b, x, y = R.inputs[k + j]; c.step(harness_to_n64_buttons(b), x, y)
            checks += 1
            if c.canon() != ref[j]:
                bad += 1
                # find the culprit: perturb one field at a time
                culprits = []
                for t in targets:
                    c.restore(st); name, v, e, hoff, size = t; a = host_elem(v, e) + hoff
                    val = rng.randrange(10).to_bytes(size, 'little') if name.endswith('inputBufPos') else (-1).to_bytes(size, 'little', signed=True) if name.endswith('curRaster') else bytes(rng.randrange(256) for _ in range(size))
                    C.memmove(a, val, size)
                    okk = True
                    for jj in range(T):
                        b2, x2, y2 = R.inputs[k + jj]; c.step(harness_to_n64_buttons(b2), x2, y2)
                        if c.canon() != ref[jj]: okk = False; break
                    if not okk: culprits.append(name)
                print('frame', k, '+', j + 1, 'canonical state differs; culprits:', culprits[:8])
                break
        c.restore(st)
    b, x, y = R.inputs[k]; c.step(harness_to_n64_buttons(b), x, y); cur = c.save()
print(tag, 'checks', checks, 'mismatches', bad)
