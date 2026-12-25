// ms_shadow.h — address-keyed metadata store (Phase 1: chained hash table).
// Common infrastructure; contains NO property logic.
#ifndef MS_SHADOW_H
#define MS_SHADOW_H
#include <stdint.h>
#include "ms_types.h"

// One node per address; carries both ms_meta and ms_obj fields.
typedef struct ms_node {
    void*   addr;          // hash key (a pointer value)
    /* ms_meta */ void* base; uintptr_t size; uint64_t key; uint8_t known;
    /* ms_obj  */ uint64_t cur_key; uint8_t live; uint8_t is_heap;
    uint8_t forgotten;   // [forget] deliberately leaked (bishengc forget()); leak scan skips
    /* init   */ uint8_t is_init;  // [uninit-check] variable at this address was assigned
    struct ms_node* next;
} ms_node_t;

ms_node_t* ms_shadow_lookup(void* addr);           // NULL if absent
ms_node_t* ms_shadow_get_or_create(void* addr);    // create empty node if absent
void       ms_shadow_foreach(void (*fn)(ms_node_t*, void*), void* user);
// Containment lookup: return the smallest registered extent [base, base+size)
// that contains `addr`, or NULL. Lets interior pointers (e.g. p = &a[3], where
// only the allocation base `a` is in the map) resolve to their allocation's
// bounds. Phase 1: linear scan of all known nodes.
ms_node_t* ms_shadow_lookup_containing(void* addr);

// Monotonic allocation-key allocator (shared by registration & temporal free).
uint64_t   ms_next_key(void);

#endif
