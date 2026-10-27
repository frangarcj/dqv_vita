/*
 * Copyright (C) 2021      Andy Nguyen
 * Copyright (C) 2022      Rinnegatamante
 * Copyright (C) 2022-2024 Volodymyr Atamanenko
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

/**
 * @file  io.h
 * @brief Wrappers and implementations for the IO functions the game libs import.
 *
 * All path-taking entry points go through io_map_path(): "ux0:..." style paths are untouched,
 * absolute Android paths are redirected into ROOT_PATH (see config.h). That function is the single
 * place the data/OBB agent should extend (APK as zip, OBB, /proc files, ...).
 */

#ifndef SOLOADER_IO_H
#define SOLOADER_IO_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/dirent.h>
#include <sys/syslimits.h>
#include <sys/fcntl.h>

#ifndef PATH_MAX
#define PATH_MAX 1024
#endif

/* bionic ARM `struct stat` (== stat64 layout) */
typedef struct __attribute__((__packed__)) stat64_bionic {
    unsigned long long st_dev;
    unsigned char __pad0[4];
    unsigned long __st_ino;
    unsigned int st_mode;
    unsigned int st_nlink;
    unsigned int st_uid;
    unsigned int st_gid;
    unsigned long long st_rdev;
    unsigned char __pad3[4];
    long long st_size;
    unsigned long st_blksize;
    unsigned long long st_blocks;
    struct { int32_t tv_sec; int32_t tv_nsec; } st_atim;
    struct { int32_t tv_sec; int32_t tv_nsec; } st_mtim;
    struct { int32_t tv_sec; int32_t tv_nsec; } st_ctim;
    unsigned long long st_ino;
} stat64_bionic;

/* bionic ARM `struct dirent` */
typedef struct dirent_bionic {
    uint64_t d_ino;
    int64_t  d_off;
    uint16_t d_reclen;
    uint8_t  d_type;
    char     d_name[256];
} dirent_bionic;

/* Bionic's FILE is 84 bytes; stdin/stdout/stderr are &__sF[0..2]. */
#define BIONIC_FILE_SIZE 84
extern char __sF_fake[3 * BIONIC_FILE_SIZE];
int io_is_std_stream(const void *f);

/* Android path -> Vita path. Returns `out`. */
const char *io_map_path(const char *in, char *out, size_t n);

int open_soloader(const char *path, int oflag, ...);
int close_soloader(int fd);
ssize_t read_soloader(int fd, void *buf, size_t n);
ssize_t write_soloader(int fd, const void *buf, size_t n);
ssize_t writev_soloader(int fd, const void *iov, int iovcnt);
int pipe_soloader(int fds[2]);
int dup2_soloader(int oldfd, int newfd);
int access_soloader(const char *path, int mode);
int stat_soloader(const char *path, stat64_bionic *buf);
int lstat_soloader(const char *path, stat64_bionic *buf);
int fstat_soloader(int fd, stat64_bionic *buf);
int mkdir_soloader(const char *path, mode_t mode);
int rmdir_soloader(const char *path);
int unlink_soloader(const char *path);
int remove_soloader(const char *path);
int rename_soloader(const char *a, const char *b);
int chdir_soloader(const char *path);
int chmod_soloader(const char *path, mode_t mode);
int utime_soloader(const char *path, const void *times);
int truncate_soloader(const char *path, off_t len);
int ftruncate_soloader(int fd, off_t len);
int mkstemp_soloader(char *tmpl);
ssize_t readlink_soloader(const char *path, char *buf, size_t n);
int fsync_soloader(int fd);
int fcntl_soloader(int fd, int cmd, ...);
int ioctl_soloader(int fd, int request, ...);
int flock_soloader(int fd, int op);
int isatty_soloader(int fd);
int select_soloader(int nfds, void *r, void *w, void *e, void *timeout);
int poll_soloader(void *fds, unsigned nfds, int timeout);

DIR *opendir_soloader(const char *name);
dirent_bionic *readdir_soloader(DIR *dir);
int closedir_soloader(DIR *dir);

FILE *fopen_soloader(const char *filename, const char *mode);
FILE *fdopen_soloader(int fd, const char *mode);
int fclose_soloader(FILE *f);
size_t fread_soloader(void *ptr, size_t size, size_t count, FILE *f);
size_t fwrite_soloader(const void *ptr, size_t size, size_t count, FILE *f);
int fseek_soloader(FILE *f, long offset, int whence);
long ftell_soloader(FILE *f);
int fgetpos_soloader(FILE *f, void *pos);
int fsetpos_soloader(FILE *f, const void *pos);
int fgetc_soloader(FILE *f);
int ungetc_soloader(int c, FILE *f);
char *fgets_soloader(char *s, int n, FILE *f);
int fputc_soloader(int c, FILE *f);
int fputs_soloader(const char *s, FILE *f);
int fflush_soloader(FILE *f);
int ferror_soloader(FILE *f);
void clearerr_soloader(FILE *f);
int setvbuf_soloader(FILE *f, char *buf, int mode, size_t size);
int fprintf_soloader(FILE *f, const char *fmt, ...);
int vfprintf_soloader(FILE *f, const char *fmt, va_list ap);
int printf_soloader(const char *fmt, ...);
int vprintf_soloader(const char *fmt, va_list ap);
int puts_soloader(const char *s);
int putchar_soloader(int c);
void perror_soloader(const char *s);
wint_t putwc_soloader(wchar_t c, FILE *f);
wint_t getwc_soloader(FILE *f);
wint_t ungetwc_soloader(wint_t c, FILE *f);
int vasprintf_soloader(char **strp, const char *fmt, va_list ap);
/* fmt.c: printf family accepting %z/%t/%j length modifiers */
const char *fmt_fix(const char *fmt, char *out, size_t n);
int vsnprintf_soloader(char *s, size_t n, const char *fmt, va_list ap);
int vsprintf_soloader(char *s, const char *fmt, va_list ap);
int snprintf_soloader(char *s, size_t n, const char *fmt, ...);
int sprintf_soloader(char *s, const char *fmt, ...);

#ifdef __cplusplus
};
#endif

#endif // SOLOADER_IO_H
