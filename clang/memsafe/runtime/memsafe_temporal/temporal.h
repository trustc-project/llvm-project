// temporal.h — temporal memory-safety module (independent of spatial).
// Handles: allocation lifecycle + lock-and-key (UAF), double-free, leak, null-deref.
#ifndef TEMPORAL_H
#define TEMPORAL_H
#include <stdint.h>

// NOTE: allocation registration (seeding base/size/key) is shared infrastructure
// and lives in the top-level API (ms_alloc / ms_alloc_stack) so it happens
// regardless of which module is enabled. This module only adds the temporal
// *checks* on top of that registered state.

// free(p): invalidate the object's key. Reports double-free if already freed.
// free(NULL) is a legal no-op.
void ms_t_free(void* p, const char* loc);

// Check an access through basePtr. Returns 1 if a violation was reported.
// (null-deref / UAF; uninit-pointer flagged in sound mode)
int  ms_t_check_access(void* basePtr, const char* loc);

// At program exit: report live heap objects as leaks.
void ms_t_finalize(void);

#endif
