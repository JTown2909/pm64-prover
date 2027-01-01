#pragma once
typedef struct { const char* name; int host_off, n64_off, size, kind; } pmc_field;
enum { PMC_SCALAR = 0, PMC_PTR = 1, PMC_FLOAT = 2, PMC_OPAQUE = 3 };
