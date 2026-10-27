/* Declarations for misc.c / cxa.c (small bionic ABI helpers). */
#ifndef DQV_MISC_H
#define DQV_MISC_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>
#include <pthread.h>

void __aeabi_memcpy_soloader(void *dst, const void *src, size_t n);
void __aeabi_memmove_soloader(void *dst, const void *src, size_t n);
void __aeabi_memset_soloader(void *dst, size_t n, int c);
int __aeabi_atexit_soloader(void *obj, void (*dtor)(void *), void *dso);

int __fpclassifyf_soloader(float x);
int isnan_soloader(double x);
extern int __page_size_soloader;
extern int __data_start_dummy[4];
int *__get_h_errno_soloader(void);
int getdtablesize_soloader(void);
unsigned long getauxval_soloader(unsigned long type);
unsigned sleep_soloader(unsigned sec);
int usleep_soloader(unsigned usec);
int nanosleep_soloader(const void *req, void *rem);

int sigsetjmp_soloader(void *env, int savemask);
void siglongjmp_soloader(void *env, int val);

void SHA1Init_soloader(void *c);
void SHA1Update_soloader(void *c, const uint8_t *data, unsigned len);
void SHA1Final_soloader(uint8_t digest[20], void *c);

/* cxa.c */
int __cxa_guard_acquire_soloader(volatile uint32_t *g);
void __cxa_guard_release_soloader(volatile uint32_t *g);
void __cxa_guard_abort_soloader(volatile uint32_t *g);
int __cxa_atexit_soloader(void (*f)(void *), void *arg, void *dso);
void __cxa_finalize_soloader(void *dso);
void __cxa_pure_virtual_soloader(void);

/* NDK pieces not provided by FalsoNDK */
void *ANativeWindow_fromSurface_soloader(void *env, void *surface);
void ANativeWindow_acquire_soloader(void *window);
void ANativeWindow_release_soloader(void *window);
void *ANativeActivity_getInputQueue_soloader(void);
int sched_yield_soloader(void);
int epoll_create_soloader(int size);
int epoll_ctl_soloader(int epfd, int op, int fd, void *ev);
int epoll_wait_soloader(int epfd, void *evs, int maxevents, int timeout);
int32_t AInputQueue_getEvent_soloader(void *q, void **ev);
int ALooper_pollAll_soloader(int timeout, int *outFd, int *outEvents, void **outData);
void AInputQueue_attachLooper_soloader(void *queue, void *looper, int ident, void *cb, void *data);
void AInputQueue_detachLooper_soloader(void *queue);
int gettimeofday_soloader(void *tv, void *tz);
void *pthread_getspecific_soloader(pthread_key_t key);

#ifdef __cplusplus
};
#endif

#endif
