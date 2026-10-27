#include "reimpl/stubs.h"
#include "utils/logger.h"

#include <errno.h>
#include <string.h>

static int should_log(const char *name, const char **seen, int *n, int max) {
#ifdef DQV_TRACE_STUBS
    (void)name; (void)seen; (void)n; (void)max;
    return 1;
#else
    for (int i = 0; i < *n; i++)
        if (seen[i] == name) return 0;
    if (*n < max) seen[(*n)++] = name;
    return 1;
#endif
}

static void stub_log(const char *name, void *from) {
    static const char *seen[256];
    static int n;
    if (should_log(name, seen, &n, 256))
        l_warn("UNIMPLEMENTED %s (called from %p)", name, from);
}

#define STUB_DEF(name, val) \
    long long name##_stub(void) { stub_log(#name, __builtin_return_address(0)); errno = ENOSYS; return (val); }
STUB_LIST(STUB_DEF)
#undef STUB_DEF

const char *gai_strerror_soloader(int code) {
    (void)code;
    return "name resolution is not supported";
}
