"""Read a finished pmsearch run directory without the library: index.bin (rec_t, 40 bytes per state id)."""
import numpy as np, os
REC = np.dtype([('off', '<u8'), ('h2', '<u8'), ('boff', '<u8'), ('parent', '<u4'), ('input', '<u4'), ('depth', '<u2'),
                ('flags', '<u2'), ('goal', '<u2'), ('bwhere', '<u2')])
F_GOAL, F_OOM_STUB, F_OOM_FPU, F_OOM_CAM, F_ROOT, F_GAP = 1, 2, 4, 8, 16, 32
def load_index(d, n):
    m = np.memmap(os.path.join(d, 'index.bin'), dtype=REC, mode='r')
    return np.array(m[1:n + 1])      # ids 1..n at rows 0..n-1
def decode(v):
    b = v & 0xFFFF; x = (v >> 16) & 0xFF; y = (v >> 24) & 0xFF
    return (int(b), int(x) - 256 if x > 127 else int(x), int(y) - 256 if y > 127 else int(y))
def path(idx, i):
    seq = []
    while True:
        r = idx[i - 1]
        if r['flags'] & F_ROOT: break
        seq.append(decode(int(r['input']))); i = int(r['parent'])
    return seq[::-1]
def first_input(idx):
    """for every state: id of its depth-1 ancestor (vectorised by depth)"""
    n = len(idx); anc = np.zeros(n + 1, dtype=np.int64)
    order = np.argsort(idx['depth'], kind='stable')
    for j in order:
        i = j + 1; r = idx[j]
        if r['flags'] & F_ROOT: anc[i] = 0
        elif r['depth'] == 1: anc[i] = i
        else: anc[i] = anc[r['parent']]
    return anc
