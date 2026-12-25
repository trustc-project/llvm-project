#ifdef __GNUC__
#define TC_LIKELY(x) __builtin_expect(!!(x), 1)
#define TC_UNLIKELY(x) __builtin_expect(!!(x), 0)
#else
#define TC_LIKELY(x) (x)
#define TC_UNLIKELY(x) (x)
#endif
