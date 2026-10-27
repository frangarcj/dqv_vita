/*
 * Copyright (C) 2021      Andy Nguyen
 * Copyright (C) 2022      Rinnegatamante
 * Copyright (C) 2022-2023 Volodymyr Atamanenko
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

/**
 * @file  sys.h
 * @brief Implementations and wrappers for misc. system functions.
 */

#ifndef SOLOADER_SYS_H
#define SOLOADER_SYS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <sys/time.h>
#include <stdint.h>

#define PAGE_SIZE 4096

clock_t clock_soloader(void);
int clock_gettime_soloader(clockid_t clock_id, struct timespec * tp);
int clock_getres_soloader(clockid_t clock_id, struct timespec * res);

void __assert2_soloader(const char *f, int l, const char *func, const char *msg);
int syscall_soloader(int c, ...);

void __stack_chk_fail_soloader();
void abort_soloader();
void exit_soloader(int status);
void _exit_soloader(int status);

int __atomic_dec(volatile int *ptr);
int __atomic_inc(volatile int *ptr);
int __atomic_swap(int new_value, volatile int *ptr);
int __atomic_cmpxchg(int old_value, int new_value, volatile int* ptr);

extern char **environ_soloader;
char *getenv_soloader(const char * name);
int setenv_soloader(const char * name, const char * value, int overwrite);
int unsetenv_soloader(const char * name);

long sysconf_soloader(int name);
int __system_property_get_soloader(const char *name, char *value);

/* signals (all logged no-ops, TODO(mono)) */
int sigaction_soloader(int signum, const void *act, void *oldact);
void *bsd_signal_soloader(int signum, void *handler);
int sigprocmask_soloader(int how, const void *set, void *oldset);
int sigsuspend_soloader(const void *mask);
int kill_soloader(int pid, int sig);
int tkill_soloader(int tid, int sig);
int raise_soloader(int sig);
int setitimer_soloader(int which, const void *newv, void *oldv);

/* process / identity */
int getpid_soloader(void);
int gettid_soloader(void);
unsigned getuid_soloader(void);
int getresuid_soloader(unsigned *r, unsigned *e, unsigned *s);
int uname_soloader(void *buf);
int gethostname_soloader(char *name, size_t len);
int getrusage_soloader(int who, void *usage);
int prctl_soloader(int option, ...);
char *getcwd_soloader(char *buf, size_t size);

/* time with bionic's struct tm (44 bytes) */
int32_t time_soloader(int32_t *t);
void *localtime_soloader(const int32_t *t);
void *gmtime_soloader(const int32_t *t);

int getpagesize(void);

#ifdef __cplusplus
};
#endif

#endif // SOLOADER_SYS_H
