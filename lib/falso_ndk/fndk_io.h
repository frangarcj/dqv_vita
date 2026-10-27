#pragma once
/*
 * [Non-Standard] fd-level wrappers that route pipe()/read()/write()/close()
 * calls coming from the Android .so (native_app_glue uses pipes) either to
 * FalsoNDK's pseudo pipes/eventfds or to the real syscalls.
 */
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
int     fndk_pipe(int pipefd[2]);
ssize_t fndk_read(int fd, void *buf, size_t count);
ssize_t fndk_write(int fd, const void *buf, size_t count);
int     fndk_close(int fd);
#ifdef __cplusplus
}
#endif
