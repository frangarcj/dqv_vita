/**
 * @file  mem.h
 * @brief mmap family + misc memory helpers for the .so files.
 */
#ifndef SOLOADER_MEM_H
#define SOLOADER_MEM_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <sys/types.h>

#define BIONIC_MAP_FAILED ((void *)-1)

void *sceClibMemclr(void *dst, size_t len);

/* bionic Linux ABI flags/prots */
#define BIONIC_PROT_READ   1
#define BIONIC_PROT_WRITE  2
#define BIONIC_PROT_EXEC   4
#define BIONIC_MAP_SHARED    0x01
#define BIONIC_MAP_PRIVATE   0x02
#define BIONIC_MAP_FIXED     0x10
#define BIONIC_MAP_ANONYMOUS 0x20

void *mmap_soloader(void *addr, size_t length, int prot, int flags, int fd, off_t offs);
int munmap_soloader(void *addr, size_t length);
int mprotect_soloader(void *addr, size_t len, int prot);
void *mremap_soloader(void *old, size_t old_size, size_t new_size, int flags, ...);
void *malloc_soloader(size_t size);
void free_soloader(void *p);
void *memalign_soloader(size_t align, size_t size);
void *calloc_soloader(size_t n, size_t size);
void *realloc_soloader(void *p, size_t size);
int madvise_soloader(void *addr, size_t len, int advice);

#ifdef __cplusplus
};
#endif

#endif // SOLOADER_MEM_H
