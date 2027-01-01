# pm64-prover

A bit-exact, host-native core of Paper Mario (N64, **JP 1.0**) overworld physics, plus an exhaustive search and a
certificate-checked interval prover on top of it. The goal is the one ratnes has for the NES: settle "can this clip
happen?" by exhaustive search and machine-checked bounds instead of guess and check.

This repository has **no ROM, savestates, game data or emulator builds**. The core is the
[pmret/papermario](https://github.com/pmret/papermario) decomp's own C (fetched by `setup.sh`), compiled for x86-64.

## What's here

| Path | What it is |
|---|---|
| `DESIGN.md` | how the core works: the lifted state, the frame driver, what is validated against the emulator |
| `ROADMAP.md` | phases, the trust base, next steps |
| `SEARCH.md` | Phase 2: exhaustive BFS over stick classes, dedup, results |
| `proof/PROOFS.md` | Phase 3: interval abstract interpretation, prover/checker certificates, what is and isn't proved |
| `proof/BOX_REAL_ENTRY.md` | kzn_18 Boss Antechamber box o434: the escape tested from a real entry |
| `progress.md` | the running log |
| `host/` | frame driver, globals, stubs, generated id headers |
| `build/` | `build.sh` (builds `pmcore.so`), compiler wrappers, file lists |
| `search/` | `pmsearch.c` (BFS engine), game glue, search drivers and result summaries |
| `proof/` | `engine.cpp` (interval build of 20 decomp functions, copied verbatim by `extract.py`), `prover.cpp` (untrusted), `checker.cpp` (trusted), lemma tables, job scripts, cert summaries |
| `tools/` | ctypes binding, recorder, validator, generators |
| `patches/decomp_include.diff` | the 4 host patches to decomp headers (32-bit `s32`/`u32` on LP64, etc.) |

## Setup

```sh
./setup.sh                 # clones the decomp at the pinned commit next to this checkout (../decomp/pm)
# or: PM_DECOMP=/path/to/papermario ./setup.sh
build/build.sh             # -> build/pmcore.so
cd proof && g++ -O2 -std=gnu++17 -w -I. engine.cpp checker.cpp ../build/os_sins.o ../build/os_coss.o -lm -o checker
#            (same for prover.cpp)
```

`setup.sh` rebuilds `decomp_include/`, fills in the path placeholders in the scripts (`@PM64_PROVER@`, and optionally
`PM64_SCRATCH` / `PM64_HARNESS`), and regenerates `proof/gen/verbatim.inc`. It edits the scripts in place, so run it
once per checkout.

A fresh checkout built this way gives byte-identical `.text` and `.rodata` to the build the results were produced with,
and its checker re-proves the stored certificates.

## What you need to supply yourself

- **A JP 1.0 ROM and mupen64plus** for anything that compares against the game: `tools/emulib.py` drives a headless
  mupen64plus harness (`emu.py`, `harness.so`) that is not part of this repo (`PM64_HARNESS`).
- **Room collision worlds** for the prover (`proof/data/<room>_world.txt`): dumped from a core loaded with a recording of
  that room via `proof/dumpworld.c`. They are game data and are not committed.
- **Recordings** (the emulator RAM images the core is validated against): re-created with `tools/record.py` and
  `work/rerecord*.sh`; not committed.
- The large certificates (`proof/cert*/*.cert`, up to 26 MB) are not committed either; their check summaries are
  (`proof/cert*/*.txt`). Re-create them with the `proof/job*.sh` scripts.

## Status in one paragraph

The core matches the emulator bit for bit on every compared field on all validation routes (up to events outside its
scope). Phase 2's exhaustive search reproduced the Ice Staircase Skip and Peach Warp clip windows. Phase 3 has
machine-checked lemmas for the kzn_18 box o434 (standing frames; low-speed mounts except a small east strip), but not
the full "never leaves the box" proof. An escape exists only from teleported start states; from a real entry, Laki's
follow path is reset and no escape was found. See `proof/PROOFS.md` and `proof/BOX_REAL_ENTRY.md`.
