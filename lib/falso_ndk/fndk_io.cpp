#include "fndk_io.h"
#include "PseudoEpoll.h"
#include "polling/pseudo_pipe.h"
#include "polling/pseudo_eventfd.h"
#include <unistd.h>

extern "C" {

int fndk_pipe(int pipefd[2]) {
    return pseudo_pipe(pipefd);
}

ssize_t fndk_read(int fd, void *buf, size_t count) {
    return pseudo_read(fd, buf, count);
}

ssize_t fndk_write(int fd, const void *buf, size_t count) {
    return pseudo_write(fd, buf, count);
}

int fndk_close(int fd) {
    // Pseudo pipes / eventfds are not real descriptors; their pool slots are
    // kept alive for the lifetime of the process.
    if (is_pipe(fd) || is_eventfd(fd))
        return 0;
    return close(fd);
}

}
