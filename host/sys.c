// pmcore: host libc access for the core (kept out of decomp-header translation units)
#include <stdlib.h>
void* pmc_calloc(int n, int sz) { return calloc((size_t)n, (size_t)sz); }
void pmc_free(void* p) { free(p); }
float fabsf(float x) { return __builtin_fabsf(x); }
double fabs(double x) { return __builtin_fabs(x); }
#include <sys/mman.h>
// allocations below 2 GB: the sprite code casts u32 words of SpriteAnimData to pointers (sprite.c:861-864)
void* pmc_alloc32(int sz) {
    void* p = mmap(0, (size_t)sz, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
    return p == MAP_FAILED ? 0 : p;
}
void pmc_free32(void* p, int sz) { if (p) munmap(p, (size_t)sz); }
