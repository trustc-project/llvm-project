// ms_types.h — unified metadata types for the memsafe runtime.
// Common storage; temporal & spatial modules read/write their own fields.
// Phase 1: one hash-table node per address (holds both per-pointer meta and
// per-object state). Phase 3 will split into an O(1) mmap shadow.
#ifndef MS_TYPES_H
#define MS_TYPES_H
#include <stdint.h>
#include <stddef.h>

// Per-pointer metadata, propagated with the pointer value.
//   base/size : [spatial] the referenced object's extent
//   key       : [temporal] allocation key carried from derivation
//   known     : this pointer value has propagated metadata
typedef struct ms_meta {
    void*     base;
    uintptr_t size;
    uint64_t  key;
    uint8_t   known;
} ms_meta_t;

// Per-object allocation state (keyed by object base).
//   cur_key : current key; bumped on free (invalidates all stale pointers)
//   live    : 1 = allocated, 0 = freed
//   is_heap : tracked for leak reporting (malloc/calloc/realloc); stack/global = 0
typedef struct ms_obj {
    uint64_t  cur_key;
    uintptr_t size;
    uint8_t   live;
    uint8_t   is_heap;
} ms_obj_t;

#endif
