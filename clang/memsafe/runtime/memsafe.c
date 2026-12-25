// memsafe.c — top-level API: dispatches to the temporal and/or spatial modules.
// Each module can be compiled out via -DMEMSAFE_ENABLE_TEMPORAL / _SPATIAL.
#include "memsafe_api.h"
#include "ms_shadow.h"
#include "ms_report.h"
#include "temporal.h"
#include "spatial.h"
#include <string.h>   // strlen (best-effort fallback for untracked strings)

// Shared registration: seed BOTH the per-pointer metadata (base/size/key, used
// by spatial bounds + temporal-carried key) AND the per-object state (cur_key/
// live/is_heap, used by temporal UAF/double-free/leak). Unconditional, so each
// module's checks work independently of the other being enabled.
static void ms_register(void* base, uintptr_t size, int is_heap) {
    if (!base) return;
    uint64_t k = ms_next_key();
    ms_node_t* n = ms_shadow_get_or_create(base);
    n->base = base; n->size = size; n->key = k; n->known = 1;   /* ms_meta */
    n->cur_key = k; n->live = 1; n->is_heap = (uint8_t)is_heap; /* ms_obj  */
    n->forgotten = 0;   // fresh registration clears any stale forget mark (addr reuse)
}

void* ms_alloc(void* base, uintptr_t size, char* loc) {
    (void)loc;
    ms_register(base, size, /*is_heap*/ 1);
    return base;
}

void ms_alloc_stack(void* base, uintptr_t size, char* loc) {
    (void)loc;
    ms_register(base, size, /*is_heap*/ 0);
}

void ms_free(void* p, char* loc) {
#ifdef MEMSAFE_ENABLE_TEMPORAL
    ms_t_free(p, loc);
#else
    (void)p; (void)loc;
#endif
}

// trustc_safety.th forget(): ownership is deliberately abandoned without
// freeing. The block genuinely stays allocated, but the leak was expressed
// intentionally — exclude it from the exit leak scan (the TC static layer
// likewise accepts forget as legal consumption). UAF/double-free tracking on
// the block is unaffected.
void ms_forget(void* p) {
    if (!p) return;
    ms_node_t* n = ms_shadow_lookup(p);
    if (n && n->known)
        n->forgotten = 1;
}

void ms_load(void* basePtr, intptr_t off, uintptr_t accessSz, char* loc) {
#ifdef MEMSAFE_ENABLE_TEMPORAL
    if (ms_t_check_access(basePtr, loc)) return;
#endif
#ifdef MEMSAFE_ENABLE_SPATIAL
    ms_s_check_access(basePtr, off, accessSz, loc);
#else
    (void)off; (void)accessSz; (void)loc;
#endif
}

void ms_store(void* basePtr, intptr_t off, uintptr_t accessSz, char* loc) {
    ms_load(basePtr, off, accessSz, loc);   // identical checks
}

void ms_copy(void* dst, void* src, char* loc) {
    (void)loc;
    if (!dst || !src) return;
    ms_node_t* s = ms_shadow_lookup(src);
    if (!s || !s->known) return;
    ms_node_t* d = ms_shadow_get_or_create(dst);
    d->base = s->base; d->size = s->size; d->key = s->key; d->known = 1;
}

void ms_arith(void* res, void* basePtr, intptr_t off, char* loc) {
    (void)off; (void)loc;
    if (!res || !basePtr) return;
    ms_node_t* s = ms_shadow_lookup(basePtr);
    if (!s || !s->known) return;
    ms_node_t* d = ms_shadow_get_or_create(res);
    d->base = s->base; d->size = s->size; d->key = s->key; d->known = 1;
    // (the C-level value of `res` is computed by the instrumented program; we only
    //  carry the metadata, whose base/size are unchanged by pointer arithmetic.)
}

void ms_finalize(void) {
#ifdef MEMSAFE_ENABLE_TEMPORAL
    ms_t_finalize();
#endif
}

// Variable-level initialization tracking.
// ms_mark_init(&p) is injected after every pointer assignment/declaration-with-init.
// ms_check_uninit(&p, loc) is injected before every deref of a pointer variable.
// Together they catch `int *p; *p;` (never assigned) without false-positiving on
// untracked-but-valid pointers (from casts, function returns, globals).
void ms_mark_init(void* varAddr) {
    if (!varAddr) return;
    ms_node_t* n = ms_shadow_get_or_create(varAddr);
    n->is_init = 1;
}

void ms_check_uninit(void* varAddr, char* loc) {
    if (!varAddr) return;
    ms_node_t* n = ms_shadow_lookup(varAddr);
    if (!n || !n->is_init)
        ms_report(MS_UNINIT_PTR, loc, NULL);
}

// ---- String-extent checks for libc string functions --------------------------
// Bounded length within a registered extent. Returns:
//   >= 0 : length up to the NUL (which lies inside the extent)
//   -1   : pointer untracked (caller may trust libc strlen)
//   -2   : no NUL within the extent (unterminated -> would read OOB)
static long ms_bounded_len(const char* s) {
    ms_node_t* n = ms_shadow_lookup((void*)s);
    if (!n || !n->known) return -1;
    const char* base = (const char*)n->base;
    const char* end  = base + n->size;
    if (s < base || s >= end) return -1;     // outside its own extent: leave to spatial
    const char* p = s;
    while (p < end && *p != '\0') p++;
    return (p < end) ? (long)(p - s) : -2;
}

// strlen/strcmp/strchr/strstr/...: `s` must be NUL-terminated within its extent,
// otherwise the function would walk past the allocation.
void ms_check_str(const char* s, const char* loc) {
    if (!s) { ms_report(MS_NULL_DEREF, loc, NULL); return; }
    if (ms_bounded_len(s) == -2)
        ms_report(MS_OOB, loc, NULL);
}

// strcpy(dst, src): src must be terminated; dst must hold strlen(src)+1.
void ms_check_strcpy(char* dst, const char* src, const char* loc) {
    if (!dst || !src) { ms_report(MS_NULL_DEREF, loc, NULL); return; }
    long sl = ms_bounded_len(src);
    if (sl == -2) { ms_report(MS_OOB, loc, NULL); return; }   // src unterminated
    if (sl < 0) sl = (long)strlen(src);                       // untracked src: trust libc
    ms_node_t* dn = ms_shadow_lookup((void*)dst);
    if (!dn || !dn->known) return;
    if (dst < (char*)dn->base || dst >= (char*)dn->base + dn->size) return;
    if ((uintptr_t)(sl + 1) > dn->size) ms_report(MS_OOB, loc, NULL);
}

// strcat(dst, src): dst must hold strlen(dst)+strlen(src)+1.
void ms_check_strcat(char* dst, const char* src, const char* loc) {
    if (!dst || !src) { ms_report(MS_NULL_DEREF, loc, NULL); return; }
    long sl = ms_bounded_len(src);
    if (sl == -2) { ms_report(MS_OOB, loc, NULL); return; }
    if (sl < 0) sl = (long)strlen(src);
    ms_node_t* dn = ms_shadow_lookup((void*)dst);
    if (!dn || !dn->known) return;
    if (dst < (char*)dn->base || dst >= (char*)dn->base + dn->size) return;
    long dl = ms_bounded_len(dst);
    if (dl == -2) { ms_report(MS_OOB, loc, NULL); return; }
    if (dl < 0) dl = (long)strlen(dst);
    if ((uintptr_t)(dl + sl + 1) > dn->size) ms_report(MS_OOB, loc, NULL);
}
