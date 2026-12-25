// ms_report.c
#include "ms_report.h"
#include <stdio.h>
#include <stdlib.h>

uint64_t ms_violation_count = 0;

static const char* err_name(ms_err_t k) {
    switch (k) {
        case MS_UAF:         return "use-after-free";
        case MS_DOUBLE_FREE: return "double-free";
        case MS_LEAK:        return "memory-leak";
        case MS_NULL_DEREF:  return "null-pointer-deref";
        case MS_OOB:         return "out-of-bounds";
        case MS_UNINIT_PTR:  return "uninit-pointer-use";
        case MS_INVALID_FREE: return "invalid-free";
    }
    return "unknown";
}

void ms_report(ms_err_t kind, const char* loc, const char* detail) {
    ms_violation_count++;
    fprintf(stderr, "[memsafe] %s at %s%s%s\n",
            err_name(kind), loc ? loc : "?",
            detail ? " : " : "", detail ? detail : "");
    if (!getenv("MSAFE_NO_ABORT")) {
        fflush(stderr);
        abort();
    }
}
