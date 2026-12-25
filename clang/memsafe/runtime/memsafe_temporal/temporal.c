// temporal.c — temporal memory-safety logic (lock-and-key).
// Registration of allocations is shared (top-level API); this module performs
// the temporal checks: free invalidation, UAF, double-free, leak.
#include "temporal.h"
#include "ms_shadow.h"
#include "ms_report.h"
#include <stdint.h>

void ms_t_free(void* p, const char* loc) {
    if (!p) return;                 // free(NULL) is a legal no-op
    ms_node_t* n = ms_shadow_lookup(p);
    void* base = (n && n->known) ? n->base : p;
    ms_node_t* obj = ms_shadow_lookup(base);
    if (!obj) {
        // Never registered as a tracked allocation → freeing a non-heap pointer
        ms_report(MS_INVALID_FREE, loc, NULL);
        return;
    }
    if (!obj->live) {
        ms_report(MS_DOUBLE_FREE, loc, NULL);
        return;
    }
    if (!obj->is_heap) {
        // Registered but not from malloc (stack/global array) → invalid free
        ms_report(MS_INVALID_FREE, loc, NULL);
        return;
    }
    obj->live = 0;
    obj->cur_key = ms_next_key();   // invalidate every pointer still carrying the old key
}

int ms_t_check_access(void* basePtr, const char* loc) {
    if (!basePtr) {
        ms_report(MS_NULL_DEREF, loc, NULL);
        return 1;
    }
    ms_node_t* n = ms_shadow_lookup(basePtr);
    if (!n || !n->known) {
        // Untracked pointer (from cast, function return, global, etc.).
        // Skip temporal check — uninit detection is handled separately
        // by ms_check_uninit at the variable level.
        return 0;
    }
    ms_node_t* obj = ms_shadow_lookup(n->base);
    if (obj && obj->cur_key != n->key) {
        ms_report(MS_UAF, loc, NULL);
        return 1;
    }
    return 0;
}

static void leak_scan(ms_node_t* n, void* user) {
    (void)user;
    if (n->is_heap && n->live && !n->forgotten)
        ms_report(MS_LEAK, "finalize", NULL);
}

void ms_t_finalize(void) {
    ms_shadow_foreach(leak_scan, NULL);
}
