// memsafe_api.h — top-level API injected at instrumentation join points.
// This contract is FIXED: Phase 1 implements these with a hash-table store;
// Phase 3 swaps the implementation to an O(1) mmap shadow — injection code
// (and KnitC) does not change.
#ifndef MEMSAFE_API_H
#define MEMSAFE_API_H
#include <stdint.h>

// Allocation / deallocation
void* ms_alloc      (void* base, uintptr_t size, char* loc); // heap object (leak-tracked)
void  ms_alloc_stack(void* base, uintptr_t size, char* loc); // stack/global array (not leak-tracked)
void  ms_free       (void* p, char* loc);
void  ms_forget     (void* p);   // bishengc forget(): deliberate leak, excluded from leak scan

// Memory access checks (basePtr = the pointer/array expression; off = byte offset)
void  ms_load (void* basePtr, intptr_t off, uintptr_t accessSz, char* loc);
void  ms_store(void* basePtr, intptr_t off, uintptr_t accessSz, char* loc);

// Pointer-flow propagation (keeps metadata attached to derived pointers)
void  ms_copy (void* dst, void* src, char* loc);               // q = p
void  ms_arith(void* res, void* basePtr, intptr_t off, char* loc); // q = p +/- n

// Program-exit leak scan
void  ms_finalize(void);

// Variable-level initialization tracking (precise uninit detection)
void  ms_mark_init  (void* varAddr);                 // mark variable as initialized
void  ms_check_uninit(void* varAddr, char* loc);     // check if variable was initialized before use

// String-extent checks for libc string functions (strlen/strcmp/strchr/.../strcpy/strcat).
// Each walks only within the pointer's registered [base, base+size) extent, so the
// checkers themselves never read out of bounds. Untracked pointers are best-effort.
void  ms_check_str   (const char* s, const char* loc);              // s must be NUL-terminated in bounds
void  ms_check_strcpy(char* dst, const char* src, const char* loc); // dst must hold strlen(src)+1
void  ms_check_strcat(char* dst, const char* src, const char* loc); // dst must hold strlen(dst)+strlen(src)+1

#endif
