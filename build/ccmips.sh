#!/bin/bash
# MIPS o32 compile (clang) of a decomp file: used only to read per-file data/bss layout (sizes, order, alignment)
LC_ALL=C clang --target=mips-linux-gnu -mabi=32 -march=mips2 -msoft-float -fno-pic -mno-abicalls -G0 -c -O1 -w -fno-common -std=gnu11 -DVERSION_JP -DVERSION=jp -D_LANGUAGE_C -D_FINALROM -DF3DEX_GBI_2 -D_MIPS_SZLONG=32 -DPMCORE_HOST -DPMCORE_MIPS_LAYOUT '-Dva_end(x)=((void)0)' -include @PM64_PROVER@/host/prelude.h -I@PM64_PROVER@/host/inc -I@PM64_PROVER@/decomp_include -I@PM64_PROVER@/../decomp/pm/src "$@"
