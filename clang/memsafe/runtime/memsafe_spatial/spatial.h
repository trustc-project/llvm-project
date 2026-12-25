// spatial.h — spatial memory-safety module (independent of temporal).
// Handles: array / pointer-offset / dynamic-memory out-of-bounds, expressed
// uniformly as an access at (basePtr + off) of accessSz bytes against the
// referenced object's [base, base+size).
#ifndef SPATIAL_H
#define SPATIAL_H
#include <stdint.h>

// Check an access through basePtr at byte offset `off`, size accessSz.
// Returns 1 if an OOB violation was reported.
int ms_s_check_access(void* basePtr, intptr_t off, uintptr_t accessSz, const char* loc);

#endif
