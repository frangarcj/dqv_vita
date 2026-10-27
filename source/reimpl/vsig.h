/*
 * vsig.h -- emulated POSIX signals + thread registry for Mono's Boehm GC (see vsig.c, re/REPORT_MONO.md).
 */
#ifndef SOLOADER_VSIG_H
#define SOLOADER_VSIG_H

#include <pthread.h>
#include <stdint.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Register the calling thread (call first thing in a thread entry: records the stack top while the stack is
 * still shallow). stack_size: size of the stack the thread was created with (0 = unknown, 1 MiB assumed). */
void vsig_register_current(size_t stack_size);
int  vsig_is_gc_thread(void);
void vsig_poll_export(void);
extern volatile int g_vsig_any;
#define VSIG_POLL() do { if (__builtin_expect(g_vsig_any != 0, 0)) vsig_poll_export(); } while (0)

int  pthread_create_vt(pthread_t *th, const pthread_attr_t *attr, size_t stack_size, void *(*start)(void *), void *arg);
int  vsig_get_stack_bounds(pthread_t th, void **base, size_t *size);

/* interruptible blocking primitives (slice at 4 ms when the thread is registered with libgc) */
int  vsig_mutex_lock(pthread_mutex_t *m);
int  vsig_cond_wait(pthread_cond_t *c, pthread_mutex_t *m, const struct timespec *abs);
int  vsig_usleep(unsigned us);
int  vsig_sched_yield(void);
int  vsig_nanosleep(const struct timespec *req, struct timespec *rem);

/* bionic-facing imports */
int   sigaction_soloader(int sig, const void *act, void *oldact);
void *bsd_signal_soloader(int sig, void *handler);
int   sigprocmask_soloader(int how, const void *set, void *old);
int   pthread_sigmask_soloader(int how, const void *set, void *old);
int   sigsuspend_soloader(const void *mask);
int   tkill_soloader(int tid, int sig);
int   pthread_kill_soloader(pthread_t pt, int sig);
int   raise_soloader(int sig);
int   kill_soloader(int pid, int sig);
int   gettid_soloader(void);
int   syscall_soloader(int n, ...);
int   sem_init_soloader(int *s, int pshared, unsigned value);
int   sem_destroy_soloader(int *s);
int   sem_post_soloader(int *s);
int   sem_getvalue_soloader(int *s, int *val);
int   sem_trywait_soloader(int *s);
int   sem_wait_soloader(int *s);
int   sem_timedwait_soloader(int *s, const struct timespec *abs);
int   vsig_install_fault_handlers(void);
void  vsig_dump_threads(const char *why);

#ifdef __cplusplus
}
#endif
#endif
