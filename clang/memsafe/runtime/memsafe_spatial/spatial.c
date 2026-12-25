// spatial.c — spatial (bounds) memory-safety logic.
#include "spatial.h"
#include "ms_shadow.h"
#include "ms_report.h"
#include <stdint.h>

int ms_s_check_access(void* basePtr, intptr_t off, uintptr_t accessSz, const char* loc) {
    if (!basePtr) return 0;          // null handled by the temporal module
    ms_node_t* n = ms_shadow_lookup(basePtr);
    if (!n || !n->known)
        // Interior pointer: only its allocation base is registered (e.g. p=&a[i],
        // where the map holds `a` but not p). Resolve to the containing extent.
        n = ms_shadow_lookup_containing(basePtr);
    if (!n || !n->known) return 0;   // phase 1: best-effort on untracked pointers
    unsigned char* eff = (unsigned char*)basePtr + off;
    unsigned char* b   = (unsigned char*)n->base;
    if (eff < b || eff + accessSz > b + n->size) {
        ms_report(MS_OOB, loc, NULL);
        return 1;
    }
    return 0;
}
