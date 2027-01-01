#!/bin/bash
# host compile of a decomp file
LC_ALL=C gcc -c -w -Werror=implicit-function-declaration -Werror=int-conversion -Werror=incompatible-pointer-types -O2 -std=gnu11 -g -fno-strict-aliasing -ffp-contract=off -fno-fast-math -msse2 -mfpmath=sse -fno-builtin -funsigned-char -fno-zero-initialized-in-bss -fcommon -DVERSION_JP -DVERSION=jp -D_LANGUAGE_C -D_FINALROM -DF3DEX_GBI_2 -D_MIPS_SZLONG=32 -DPMCORE_HOST -include @PM64_PROVER@/host/prelude.h -I@PM64_PROVER@/host/inc -I@PM64_PROVER@/decomp_include -I@PM64_PROVER@/../decomp/pm/src "$@"
