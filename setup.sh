#!/bin/bash
# One-time setup for a fresh checkout:
#  1. fetch the Paper Mario decomp (pmret/papermario) at the commit pmcore was built and validated against,
#  2. rebuild decomp_include/ from its include/ plus the 4 host patches in patches/decomp_include.diff,
#  3. fill in the path placeholders (@PM64_PROVER@, @PM64_SCRATCH@, @PM64_HARNESS@) in the scripts,
#  4. regenerate proof/gen/verbatim.inc (the decomp functions copied verbatim for the interval build).
# Env: PM_DECOMP=<existing decomp checkout> to use one you already have;
#      PM64_SCRATCH=<dir> for the research folders some scripts read (default ../pm64-scratch);
#      PM64_HARNESS=<dir> for the headless mupen64plus harness (emu.py, harness.so) used by tools/emulib.py.
set -e
ROOT=$(cd "$(dirname "$0")" && pwd)
DECOMP_COMMIT=222af07f2ce4250c1eb70f751fefe8a8476fae96
DEC="$ROOT/../decomp/pm"
if [ -n "$PM_DECOMP" ] && [ ! -e "$DEC" ]; then mkdir -p "$ROOT/../decomp"; ln -s "$(cd "$PM_DECOMP" && pwd)" "$DEC"; fi
if [ ! -d "$DEC/src" ]; then
  git clone --filter=blob:none --no-checkout https://github.com/pmret/papermario.git "$DEC"
  git -C "$DEC" checkout -q "$DECOMP_COMMIT"
fi
rm -rf "$ROOT/decomp_include"
cp -r "$DEC/include" "$ROOT/decomp_include"
(cd "$ROOT/decomp_include" && patch -s -p2 < "$ROOT/patches/decomp_include.diff")
SCR=${PM64_SCRATCH:-$ROOT/../pm64-scratch}
HAR=${PM64_HARNESS:-$ROOT/../harness}
grep -rlE '@PM64_(PROVER|SCRATCH|HARNESS)@' "$ROOT" --exclude-dir=.git --exclude=setup.sh --exclude=README.md | \
  xargs -r sed -i -e "s#@PM64_PROVER@#$ROOT#g" -e "s#@PM64_SCRATCH@#$SCR#g" -e "s#@PM64_HARNESS@#$HAR#g"
python3 "$ROOT/proof/extract.py"
echo "setup done: decomp at $DEC, decomp_include rebuilt, paths filled in. Next: build/build.sh"
