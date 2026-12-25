// ms_report.h — unified violation reporting.
#ifndef MS_REPORT_H
#define MS_REPORT_H
#include <stdint.h>

typedef enum {
    MS_UAF,
    MS_DOUBLE_FREE,
    MS_LEAK,
    MS_NULL_DEREF,
    MS_OOB,
    MS_UNINIT_PTR,
    MS_INVALID_FREE
} ms_err_t;

extern uint64_t ms_violation_count;   // total violations reported

// Report a violation. By default prints and abort()s (first violation halts).
// Set env MSAFE_NO_ABORT=1 to count and continue (useful for multi-violation runs).
void ms_report(ms_err_t kind, const char* loc, const char* detail);

#endif
