/*
 * fmt.c -- printf family on top of newlib with the C99 length modifiers bionic understands but the
 * VitaSDK newlib does not: %zu %zd %zx (size_t, 32 bit here), %tu %td (ptrdiff_t), %ju %jd (64 bit).
 * Without this Unity's allocator error ("Trying to allocate: %zuB") prints "zuB" and consumes the wrong
 * va_args. The format is rewritten into a stack buffer only when it contains such a modifier.
 */
#include "reimpl/io.h"

#include <string.h>
#include <stdio.h>
#include <stdarg.h>

const char *fmt_fix(const char *fmt, char *out, size_t n) {
    if (!fmt || !strpbrk(fmt, "ztj")) return fmt;
    size_t o = 0;
    for (const char *p = fmt; *p && o + 4 < n; ) {
        if (*p != '%') { out[o++] = *p++; continue; }
        out[o++] = *p++;
        if (*p == '%') { out[o++] = *p++; continue; }
        /* flags, width, precision */
        while (*p && strchr("-+ #0123456789.*", *p) && o + 4 < n) out[o++] = *p++;
        if (*p == 'z' || *p == 't') { p++; }                       /* 32 bit: same as int/unsigned */
        else if (*p == 'j') { p++; out[o++] = 'l'; out[o++] = 'l'; }
    }
    out[o] = 0;
    return out;
}

#define FIX(f) char fixed_[512]; f = fmt_fix(f, fixed_, sizeof(fixed_))

int vsnprintf_soloader(char *s, size_t n, const char *fmt, va_list ap) { FIX(fmt); return vsnprintf(s, n, fmt, ap); }
int vsprintf_soloader(char *s, const char *fmt, va_list ap) { FIX(fmt); return vsprintf(s, fmt, ap); }

int snprintf_soloader(char *s, size_t n, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    int r = vsnprintf_soloader(s, n, fmt, ap);
    va_end(ap);
    return r;
}

int sprintf_soloader(char *s, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    int r = vsprintf_soloader(s, fmt, ap);
    va_end(ap);
    return r;
}

#ifdef DQV_TRACE_IO
/* zlib debug: report every inflate() that does not return Z_OK and the totals at Z_STREAM_END
 * (compare with the sizes of unzip -v for APK entries). */
#include <zlib.h>
#include "utils/logger.h"
int inflate_soloader(z_streamp strm, int flush) {
    int r = inflate(strm, flush);
    if (r != Z_OK) l_debug("inflate(%p): %d total_in=%lu total_out=%lu msg=%s", strm, r, strm->total_in, strm->total_out, strm->msg ? strm->msg : "-");
    return r;
}
#endif
