// ms_shadow.c — Phase 1 hash-table backed metadata store.
#include "ms_shadow.h"
#include <stdlib.h>

#define MS_BUCKETS (1u << 16)
static ms_node_t* g_buckets[MS_BUCKETS];

static unsigned ms_hash(void* a) {
    return (unsigned)((((uintptr_t)a) >> 3) & (MS_BUCKETS - 1));
}

ms_node_t* ms_shadow_lookup(void* addr) {
    if (!addr) return NULL;
    for (ms_node_t* n = g_buckets[ms_hash(addr)]; n; n = n->next)
        if (n->addr == addr) return n;
    return NULL;
}

ms_node_t* ms_shadow_get_or_create(void* addr) {
    if (!addr) return NULL;
    ms_node_t* n = ms_shadow_lookup(addr);
    if (n) return n;
    n = (ms_node_t*)calloc(1, sizeof(ms_node_t));
    n->addr = addr;
    unsigned h = ms_hash(addr);
    n->next = g_buckets[h];
    g_buckets[h] = n;
    return n;
}

// Containment lookup: smallest registered extent [base, base+size) containing
// `addr`. Derived pointer nodes carry their origin allocation's base/size, so
// scanning all known nodes yields the correct extent; preferring the smallest
// handles nested/sub-object extents. Used to bound-check interior pointers.
ms_node_t* ms_shadow_lookup_containing(void* addr) {
    if (!addr) return NULL;
    ms_node_t* best = NULL;
    uintptr_t bestsz = (uintptr_t)-1;
    for (unsigned i = 0; i < MS_BUCKETS; i++)
        for (ms_node_t* n = g_buckets[i]; n; n = n->next) {
            if (!n->known) continue;
            unsigned char* b = (unsigned char*)n->base;
            if ((unsigned char*)addr >= b && (unsigned char*)addr < b + n->size) {
                if (n->size < bestsz) { bestsz = n->size; best = n; }
            }
        }
    return best;
}

void ms_shadow_foreach(void (*fn)(ms_node_t*, void*), void* user) {
    for (unsigned i = 0; i < MS_BUCKETS; i++)
        for (ms_node_t* n = g_buckets[i]; n; n = n->next)
            fn(n, user);
}

uint64_t ms_next_key(void) {
    static uint64_t k = 0;
    return ++k;   // keys start at 1; 0 = unknown
}
