ROOTS = [90, 120, 160, 200, 240, 280, 320, 360, 400, 471, 501, 531, 561, 591, 621, 651, 681, 711]
BTN = [0, 0x8000, 0x4000, 0x2000, 0x0004, 0x0010]   # none A B Z C-down R (N64 OSContPad bits)
ring = json.load(open('@PM64_SCRATCH@/pwclip/box_o434.json'))['ring']
def margin(x, z):
    m = 1e9; cx, cz = -317.5, -30
    for i in range(len(ring)):
        (x1, z1), (x2, z2) = ring[i], ring[(i + 1) % len(ring)]
        a, b = -(z2 - z1), (x2 - x1); cc = a * x1 + b * z1
        if a * cx + b * cz < cc: a, b, cc = -a, -b, -cc
        m = min(m, (a * x + b * z - cc) / math.hypot(a, b))
    return m
def gen_traj(nfr):
    root = random.choice(ROOTS)
    ins = []; b = 0; sx = sy = 0
    for k in range(nfr):
        if random.random() < 0.15: sx, sy = random.choice([(0, 0), (random.randint(-80, 80), random.randint(-80, 80)), (random.choice([-80, 80]), random.choice([-80, 80]))])
        b = random.choice(BTN) if random.random() < 0.3 else (b if random.random() < 0.5 else 0)
        ins += [b, sx, sy]
    return root, ins
