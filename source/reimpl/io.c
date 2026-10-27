/*
 * Copyright (C) 2021      Andy Nguyen
 * Copyright (C) 2022      Rinnegatamante
 * Copyright (C) 2022-2024 Volodymyr Atamanenko
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

#include "reimpl/io.h"

#include <string.h>
#include <sys/stat.h>
#include <sys/unistd.h>
#include <stdlib.h>
#include <dirent.h>
#include <stdarg.h>
#include <errno.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/clib.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <wchar.h>

#include <libc_bridge/libc_bridge.h>
#include <falso_ndk/FalsoNDK.h>

#include "config.h"
#include "utils/logger.h"
#include "reimpl/vsig.h"
#include "utils/utils.h"

char __sF_fake[3 * BIONIC_FILE_SIZE];

int io_is_std_stream(const void *f) {
    return (const char *)f >= __sF_fake && (const char *)f < __sF_fake + sizeof(__sF_fake);
}

/* ------------------------------------------------------------------------------------------ */
/* Path mapping                                                                                */
/* ------------------------------------------------------------------------------------------ */

static int has_device_prefix(const char *p) {
    static const char *const dev[] = { "ux0:", "ur0:", "app0:", "uma0:", "grw0:", "imc0:", "os0:", "vs0:", "sa0:", "savedata0:", "pd0:", "gro0:", NULL };
    for (int i = 0; dev[i]; i++)
        if (strncmp(p, dev[i], strlen(dev[i])) == 0) return 1;
    return 0;
}

/* collapse "//", "/./", "/../" in an absolute path (in place) */
static void collapse_path(char *p) {
    char *w = p, *r = p;
    while (*r) {
        if (r[0] == '/' && r[1] == '/') { r++; continue; }
        if (r[0] == '/' && r[1] == '.' && (r[2] == '/' || r[2] == 0)) { r += 2; continue; }
        if (r[0] == '/' && r[1] == '.' && r[2] == '.' && (r[3] == '/' || r[3] == 0)) {
            r += 3;
            while (w > p && *--w != '/') ;
            continue;
        }
        *w++ = *r++;
    }
    if (w == p) *w++ = '/';
    *w = 0;
}

static int ends_with(const char *s, const char *suffix) {
    size_t a = strlen(s), b = strlen(suffix);
    return a >= b && strcmp(s + a - b, suffix) == 0;
}

/* "pfx" or "pfx/..." (whole path components only) */
static int path_has_prefix(const char *p, const char *pfx) {
    size_t l = strlen(pfx);
    return strncmp(p, pfx, l) == 0 && (p[l] == 0 || p[l] == '/');
}

/*
 * Android path -> Vita path. Mapping rules:
 *   /proc/cpuinfo, /proc/meminfo, /dev/urandom   -> files shipped in the VPK (app0:)
 *   *.obb                                        -> OBB_PATH   (Unity reads it as a zip)
 *   *.apk                                        -> APK_PATH   (Unity reads it as a zip)
 *   /data/data/<pkg>[/files|/cache|..]            -> DATA_PATH (files/, cache/ are real dirs there)
 *   other absolute paths                         -> ROOT_PATH + path
 */
const char *io_map_path(const char *in, char *out, size_t n) {
    if (!in) { out[0] = 0; return out; }
    if (has_device_prefix(in) || in[0] != '/') {
        snprintf(out, n, "%s", in);
        return out;
    }

    if (strcmp(in, "/proc/cpuinfo") == 0) { snprintf(out, n, "app0:/cpuinfo"); return out; }
    if (strcmp(in, "/proc/meminfo") == 0) { snprintf(out, n, "app0:/meminfo"); return out; }
    if (strncmp(in, "/sys/devices/system/cpu/", 24) == 0 &&
        (strcmp(in + 24, "present") == 0 || strcmp(in + 24, "possible") == 0 || strcmp(in + 24, "online") == 0)) {
        snprintf(out, n, "app0:/cpu_present"); return out;
    }
    if (strcmp(in, "/proc/self/maps") == 0) { snprintf(out, n, "%s", MAPS_PATH); return out; }
    if (strcmp(in, "/dev/urandom") == 0 || strcmp(in, "/dev/random") == 0) { snprintf(out, n, "app0:/urandom"); return out; }

    char tmp[PATH_MAX];
    snprintf(tmp, sizeof(tmp), "%s", in);
    collapse_path(tmp);

    /* the APK / OBB Android paths (ANDROID_APK_PATH / ANDROID_OBB_PATH in config.h) -> real files */
    if (ends_with(tmp, ".obb")) { snprintf(out, n, "%s", OBB_PATH); return out; }
    if (ends_with(tmp, ".apk")) { snprintf(out, n, "%s", APK_PATH); return out; }

    /* app-private dir /data/data/<pkg>[/...] -> DATA_PATH: files/ (persistentDataPath, saves) and
     * cache/ are real directories there. */
    static const char app_pfx[] = "/data/data/" ANDROID_PACKAGE;
    if (path_has_prefix(tmp, app_pfx)) {
        snprintf(out, n, "%s%s", DATA_PATH, tmp + sizeof(app_pfx) - 1 + (tmp[sizeof(app_pfx) - 1] == '/'));
        goto trim;
    }

    snprintf(out, n, "%s%s", ROOT_PATH, tmp);
trim:
    /* Vita's sceIo dislikes trailing slashes */
    size_t l = strlen(out);
    while (l > 1 && out[l - 1] == '/' && out[l - 2] != ':') out[--l] = 0;
    return out;
}

static void ensure_parent_dirs(const char *vita_path) {
    if (strncmp(vita_path, DATA_PATH, strlen(DATA_PATH)) != 0) return;
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof(tmp), "%s", vita_path);
    char *slash = strrchr(tmp, '/');
    if (!slash) return;
    *slash = 0;
    file_mkpath(tmp, 0777);
}

/* Helpers converting newlib <-> bionic structs, shared with the original port. */

#include "reimpl/bits/_struct_converters.c"

/* ------------------------------------------------------------------------------------------ */
/* fd based                                                                                    */
/* ------------------------------------------------------------------------------------------ */

int open_soloader(const char *path_in, int oflag, ...) {
    char path[PATH_MAX];
    io_map_path(path_in, path, sizeof(path));

    mode_t mode = 0666;
    if (oflag & (BIONIC_O_CREAT | BIONIC_O_TMPFILE)) {
        va_list args;
        va_start(args, oflag);
        mode = (mode_t)(va_arg(args, int));
        va_end(args);
        ensure_parent_dirs(path);
    }

    int nflags = oflags_bionic_to_newlib(oflag);
    int ret = open(path, nflags, mode);
    if (ret >= 0) l_debug("open(%s, %x): %i", path, oflag, ret);
    else          l_debug("open(%s, %x): failed", path, oflag);
    return ret;
}

/* FalsoNDK's pseudo pipe/eventfd pools use lwmutexes that only exist after the first pipe(): never
 * touch them (is_pipe() locks) before the game created one. */
static volatile int g_fndk_in_use;

int close_soloader(int fd) {
    static volatile unsigned long long ccalls;
    if (++ccalls % 20000 == 1 && ccalls > 1) l_warn("close(fd=%d) call #%llu caller %p", fd, ccalls, __builtin_return_address(0));
    int ret = g_fndk_in_use ? fndk_close(fd) : close(fd);
    l_debug("close(%i): %i", fd, ret);
    return ret;
}

/* progress meter: total bytes / calls read through read(), logged every 4 MiB */
static volatile uint64_t g_read_total, g_read_calls, g_read_next = 4u << 20;

ssize_t read_soloader(int fd, void *buf, size_t n) {
    VSIG_POLL();
    ssize_t r = g_fndk_in_use ? fndk_read(fd, buf, n) : read(fd, buf, n);
    g_read_calls++;
    if (r > 0) g_read_total += r;
    if (r <= 0 && (g_read_calls % 20000) == 1) l_warn("read(fd=%d, n=%u) = %d errno=%d (call #%llu, caller %p)", fd, (unsigned)n, (int)r, errno, (unsigned long long)g_read_calls, __builtin_return_address(0));
    if (g_read_total >= g_read_next) {
        g_read_next += 4u << 20;
        l_info("read(): %llu MiB in %llu calls so far (last fd=%d n=%u)", (unsigned long long)(g_read_total >> 20), (unsigned long long)g_read_calls, fd, (unsigned)n);
    }
    return r;
}

ssize_t write_soloader(int fd, const void *buf, size_t n) {
    static volatile unsigned long long wcalls;
    if (++wcalls % 20000 == 1 && fd != 1 && fd != 2) l_warn("write(fd=%d, n=%u) call #%llu caller %p", fd, (unsigned)n, wcalls, __builtin_return_address(0));
    if (fd == 1 || fd == 2) {
        sceClibPrintf("%.*s", (int)n, (const char *)buf);
        return n;
    }
    return g_fndk_in_use ? fndk_write(fd, buf, n) : write(fd, buf, n);
}

typedef struct { void *base; size_t len; } iovec_bionic;

ssize_t writev_soloader(int fd, const void *iov_, int iovcnt) {
    const iovec_bionic *iov = iov_;
    ssize_t total = 0;
    for (int i = 0; i < iovcnt; i++) {
        ssize_t r = write_soloader(fd, iov[i].base, iov[i].len);
        if (r < 0) return total ? total : r;
        total += r;
        if ((size_t)r < iov[i].len) break;
    }
    return total;
}

int pipe_soloader(int fds[2]) { g_fndk_in_use = 1; return fndk_pipe(fds); }

int dup2_soloader(int oldfd, int newfd) {
    l_warn("dup2(%d, %d): not implemented", oldfd, newfd);
    errno = EBADF;
    return -1;
}

static void strip_trailing_slashes(char *path) {
    size_t n = strlen(path);
    while (n > 1 && path[n - 1] == '/' && path[n - 2] != ':') path[--n] = '\0';
}

int stat_soloader(const char *path_in, stat64_bionic *buf) {
    if (strcmp(path_in, "/system/lib/libOpenSLES.so") == 0) {
        memset(buf, 0, sizeof(*buf));
        buf->st_mode = 0100644;
        return 0;
    }
    char path[PATH_MAX];
    io_map_path(path_in, path, sizeof(path));
    strip_trailing_slashes(path);

    struct stat st;
    int res = stat(path, &st);
    if (res == 0) {
        memset(buf, 0, sizeof(*buf));
        stat_newlib_to_bionic(&st, buf);
    }
    l_debug("stat(%s): %i", path, res);
    return res;
}

int lstat_soloader(const char *path, stat64_bionic *buf) { return stat_soloader(path, buf); }

int fstat_soloader(int fd, stat64_bionic *buf) {
    struct stat st;
    int res = fstat(fd, &st);
    if (res == 0) {
        memset(buf, 0, sizeof(*buf));
        stat_newlib_to_bionic(&st, buf);
    }
    l_debug("fstat(%i): %i", fd, res);
    return res;
}

int access_soloader(const char *path, int mode) {
    stat64_bionic st;
    (void)mode;
    return stat_soloader(path, &st);
}

int mkdir_soloader(const char *path_in, mode_t mode) {
    char path[PATH_MAX];
    io_map_path(path_in, path, sizeof(path));
    strip_trailing_slashes(path);
    ensure_parent_dirs(path);
    int ret = mkdir(path, mode);
    l_debug("mkdir(%s): %i", path, ret);
    return ret;
}

int rmdir_soloader(const char *path_in) {
    char path[PATH_MAX];
    io_map_path(path_in, path, sizeof(path));
    strip_trailing_slashes(path);
    return rmdir(path);
}

int unlink_soloader(const char *path_in) {
    char path[PATH_MAX];
    io_map_path(path_in, path, sizeof(path));
    int ret = unlink(path);
    l_debug("unlink(%s): %i", path, ret);
    return ret;
}

int remove_soloader(const char *path_in) {
    char path[PATH_MAX];
    io_map_path(path_in, path, sizeof(path));
    int ret = remove(path);
    l_debug("remove(%s): %i", path, ret);
    return ret;
}

int rename_soloader(const char *a, const char *b) {
    char pa[PATH_MAX], pb[PATH_MAX];
    io_map_path(a, pa, sizeof(pa));
    io_map_path(b, pb, sizeof(pb));
    ensure_parent_dirs(pb);
    int ret = rename(pa, pb);
    l_debug("rename(%s, %s): %i", pa, pb, ret);
    return ret;
}

int chdir_soloader(const char *path) { l_debug("chdir(%s): ignored", path); return 0; }
int chmod_soloader(const char *path, mode_t mode) { (void)path; (void)mode; return 0; }
int utime_soloader(const char *path, const void *times) { (void)path; (void)times; return 0; }

int truncate_soloader(const char *path, off_t len) {
    l_warn("truncate(%s, %ld): not implemented", path, (long)len);
    errno = ENOSYS;
    return -1;
}

int ftruncate_soloader(int fd, off_t len) {
    l_warn("ftruncate(%d, %ld): not implemented", fd, (long)len);
    errno = ENOSYS;
    return -1;
}

int mkstemp_soloader(char *tmpl) {
    static int counter = 0;
    size_t l = strlen(tmpl);
    if (l < 6 || strcmp(tmpl + l - 6, "XXXXXX") != 0) { errno = EINVAL; return -1; }
    for (int tries = 0; tries < 100; tries++) {
        snprintf(tmpl + l - 6, 7, "%06x", (unsigned)((sceKernelGetProcessTimeLow() + counter++ * 7919) & 0xffffff));
        int fd = open_soloader(tmpl, BIONIC_O_RDWR | BIONIC_O_CREAT | BIONIC_O_EXCL, 0600);
        if (fd >= 0) return fd;
    }
    return -1;
}

ssize_t readlink_soloader(const char *path, char *buf, size_t n) {
    (void)path; (void)buf; (void)n;
    errno = EINVAL;
    return -1;
}

int fsync_soloader(int fd) {
    int ret = fsync(fd);
    l_debug("fsync(%i): %i", fd, ret);
    return ret;
}

int fcntl_soloader(int fd, int cmd, ...) {
    /* F_GETFL=3 F_SETFL=4 F_GETFD=1 F_SETFD=2 F_DUPFD=0 */
    l_debug("fcntl(%i, %i, ...): ignored", fd, cmd);
    return 0;
}

int ioctl_soloader(int fd, int request, ...) {
    l_debug("ioctl(%i, 0x%x, ...): ignored", fd, request);
    return 0;
}

int flock_soloader(int fd, int op) { (void)fd; (void)op; return 0; }

int isatty_soloader(int fd) {
    (void)fd;
    errno = ENOTTY;
    return 0;
}

/* Nothing here has pollable fds except the NDK pseudo pipes: behave like a sleep. */
int select_soloader(int nfds, void *r, void *w, void *e, void *timeout) {
    (void)nfds; (void)r; (void)w; (void)e;
    if (timeout) {
        const int32_t *tv = timeout;     /* bionic timeval: {sec, usec} */
        sceKernelDelayThread((SceUInt)tv[0] * 1000000u + (SceUInt)tv[1]);
    }
    return 0;
}

int poll_soloader(void *fds, unsigned nfds, int timeout) {
    (void)fds; (void)nfds;
    if (timeout > 0) sceKernelDelayThread((SceUInt)timeout * 1000u);
    return 0;
}

/* ------------------------------------------------------------------------------------------ */
/* directories                                                                                 */
/* ------------------------------------------------------------------------------------------ */

DIR *opendir_soloader(const char *name) {
    char path[PATH_MAX];
    io_map_path(name, path, sizeof(path));
    strip_trailing_slashes(path);
    DIR *ret = opendir(path);
    l_debug("opendir(\"%s\"): %p", path, ret);
    return ret;
}

dirent_bionic *readdir_soloader(DIR *dir) {
    static __thread dirent_bionic out;
    struct dirent *ret = readdir(dir);
    if (!ret) return NULL;
    memset(&out, 0, sizeof(out));
    strncpy(out.d_name, ret->d_name, sizeof(out.d_name) - 1);
    out.d_ino = 1;
    out.d_reclen = sizeof(out);
    out.d_type = SCE_S_ISDIR(ret->d_stat.st_mode) ? 4 /* DT_DIR */ : 8 /* DT_REG */;
    return &out;
}

int closedir_soloader(DIR *dir) {
    return closedir(dir);
}

/* ------------------------------------------------------------------------------------------ */
/* FILE*  (SceLibc through libc_bridge; stdin/out/err are the __sF fake)                       */
/* ------------------------------------------------------------------------------------------ */

FILE *fopen_soloader(const char *filename, const char *mode) {
    char path[PATH_MAX];
    io_map_path(filename, path, sizeof(path));
    if (strchr(mode, 'w') || strchr(mode, 'a') || strchr(mode, '+'))
        ensure_parent_dirs(path);

    FILE *ret = sceLibcBridge_fopen(path, mode);
    if (ret) l_debug("fopen(%s, %s): %p", path, mode, ret);
    else     l_debug("fopen(%s, %s): failed", path, mode);
    if (!ret) errno = ENOENT;
    return ret;
}

FILE *fdopen_soloader(int fd, const char *mode) { return sceLibcBridge_fdopen(fd, mode); }

int fclose_soloader(FILE *f) {
    if (io_is_std_stream(f)) return 0;
    return sceLibcBridge_fclose(f);
}

size_t fread_soloader(void *ptr, size_t size, size_t count, FILE *f) {
    if (io_is_std_stream(f)) return 0;
    size_t r = sceLibcBridge_fread(ptr, size, count, f);
#ifdef DQV_TRACE_IO
    l_debug("fread(%p, %u, %u, %p): %u", ptr, (unsigned)size, (unsigned)count, f, (unsigned)r);
#endif
    return r;
}

size_t fwrite_soloader(const void *p, size_t sz, size_t n, FILE *f) {
    if (io_is_std_stream(f)) { sceClibPrintf("%.*s", (int)(sz * n), (const char *)p); return n; }
    return sceLibcBridge_fwrite(p, sz, n, f);
}

int fseek_soloader(FILE *f, long offset, int whence) {
    if (io_is_std_stream(f)) return -1;
    int r = sceLibcBridge_fseek(f, offset, whence);
#ifdef DQV_TRACE_IO
    l_debug("fseek(%p, %ld, %d): %d", f, offset, whence, r);
#endif
    return r;
}

long ftell_soloader(FILE *f) {
    if (io_is_std_stream(f)) return -1;
    return sceLibcBridge_ftell(f);
}

int fgetpos_soloader(FILE *f, void *pos) {
    long p = ftell_soloader(f);
    if (p < 0) return -1;
    *(long *)pos = p;       /* bionic fpos_t == off_t (32 bit) */
    return 0;
}

int fsetpos_soloader(FILE *f, const void *pos) { return fseek_soloader(f, *(const long *)pos, SEEK_SET); }

int fgetc_soloader(FILE *f) {
    if (io_is_std_stream(f)) return EOF;
    return sceLibcBridge_fgetc(f);
}

int ungetc_soloader(int c, FILE *f) {
    if (io_is_std_stream(f)) return EOF;
    return sceLibcBridge_ungetc(c, f);
}

char *fgets_soloader(char *s, int n, FILE *f) {
    if (io_is_std_stream(f)) return NULL;
    return sceLibcBridge_fgets(s, n, f);
}

int fputc_soloader(int c, FILE *f) {
    if (io_is_std_stream(f)) { sceClibPrintf("%c", c); return c; }
    return sceLibcBridge_fputc(c, f);
}

int fputs_soloader(const char *s, FILE *f) {
    if (io_is_std_stream(f)) { sceClibPrintf("%s", s); return 1; }
    return sceLibcBridge_fputs(s, f);
}

int fflush_soloader(FILE *f) {
    if (!f || io_is_std_stream(f)) return 0;
    return sceLibcBridge_fflush(f);
}

int ferror_soloader(FILE *f) {
    if (io_is_std_stream(f)) return 0;
    return sceLibcBridge_ferror(f);
}

void clearerr_soloader(FILE *f) { (void)f; /* TODO: SceLibc has no clearerr in the bridge */ }

int setvbuf_soloader(FILE *f, char *buf, int mode, size_t size) {
    if (io_is_std_stream(f)) return 0;
    return sceLibcBridge_setvbuf(f, buf, mode, size);
}

int vfprintf_soloader(FILE *f, const char *fmt, va_list ap) {
    char fixed[512]; fmt = fmt_fix(fmt, fixed, sizeof(fixed));
    if (io_is_std_stream(f)) {
        char buf[1024];
        int ret = vsnprintf(buf, sizeof(buf), fmt, ap);
        sceClibPrintf("%s", buf);
        return ret;
    }
    return sceLibcBridge_vfprintf(f, fmt, ap);
}

int fprintf_soloader(FILE *f, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int ret = vfprintf_soloader(f, fmt, ap);
    va_end(ap);
    return ret;
}

int vprintf_soloader(const char *fmt, va_list ap) {
    char fixed[512]; fmt = fmt_fix(fmt, fixed, sizeof(fixed));
    char buf[1024];
    int ret = vsnprintf(buf, sizeof(buf), fmt, ap);
    sceClibPrintf("%s", buf);
    return ret;
}

int printf_soloader(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int ret = vprintf_soloader(fmt, ap);
    va_end(ap);
    return ret;
}

int puts_soloader(const char *s) { sceClibPrintf("%s\n", s); return 1; }
int putchar_soloader(int c) { sceClibPrintf("%c", c); return c; }
void perror_soloader(const char *s) { l_warn("perror: %s: errno=%d", s ? s : "", errno); }

wint_t putwc_soloader(wchar_t c, FILE *f) {
    if (io_is_std_stream(f)) return c;
    return sceLibcBridge_putwc(c, f);
}
wint_t getwc_soloader(FILE *f) { return io_is_std_stream(f) ? WEOF : sceLibcBridge_getwc(f); }
wint_t ungetwc_soloader(wint_t c, FILE *f) { return io_is_std_stream(f) ? WEOF : sceLibcBridge_ungetwc(c, f); }

int vasprintf_soloader(char **strp, const char *fmt, va_list ap) {
    char fixed[512]; fmt = fmt_fix(fmt, fixed, sizeof(fixed));
    va_list ap2;
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap2);
    va_end(ap2);
    if (n < 0) return -1;
    *strp = malloc(n + 1);
    if (!*strp) return -1;
    return vsnprintf(*strp, n + 1, fmt, ap);
}
