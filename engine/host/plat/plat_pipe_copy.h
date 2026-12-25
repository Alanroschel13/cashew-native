// Copies of this process's own memory through a pipe, for ranges process_vm_readv / writev refuse although they are mapped: they pin the pages, and a mapping of device
// memory (VM_PFNMAP: a dma-buf from Android's heap, which guest memory is on Mali's system driver, vka_fd_alias.h) has none to pin, so they answer EFAULT for every byte.
// write(2) and read(2) copy as any access does (copy_from_user / copy_to_user), and an address that is not mapped (readable / writable) is still an error, not a signal.
// The answer is the bytes copied before the first inaccessible one. A pipe a thread at a time, from a few kept open; neither end ever blocks
#pragma once
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <unistd.h>

enum { PPC_PIPES = 6, PPC_CHUNK = 65536 };
static struct { pthread_mutex_t mu; int fd[2]; } ppc_pipes[PPC_PIPES] = {
    {PTHREAD_MUTEX_INITIALIZER, {-1, -1}}, {PTHREAD_MUTEX_INITIALIZER, {-1, -1}}, {PTHREAD_MUTEX_INITIALIZER, {-1, -1}},
    {PTHREAD_MUTEX_INITIALIZER, {-1, -1}}, {PTHREAD_MUTEX_INITIALIZER, {-1, -1}}, {PTHREAD_MUTEX_INITIALIZER, {-1, -1}}};

static size_t plat_pipe_copy(void *dst, const void *src, size_t n) {
    int k = 0; while (k < PPC_PIPES - 1 && pthread_mutex_trylock(&ppc_pipes[k].mu)) k++;
    if (k == PPC_PIPES - 1) pthread_mutex_lock(&ppc_pipes[k].mu);
    int *p = ppc_pipes[k].fd; size_t done = 0; int keep = 1;
    if (p[0] < 0 && pipe2(p, O_CLOEXEC | O_NONBLOCK)) { p[0] = p[1] = -1; keep = 0; }
    while (keep && done < n) {
        const uint8_t *from = (const uint8_t *)src + done; size_t k = n - done < PPC_CHUNK ? n - done : PPC_CHUNK, page = 4096 - ((uintptr_t)from & 4095);
        ssize_t w; do w = write(p[1], from, k); while (w < 0 && errno == EINTR);
        // The kernel fills the pipe a page at a time and drops a page it could not fill: the bytes left before the inaccessible page go on their own
        if (w < 0 && errno == EFAULT && page < k) do w = write(p[1], from, page); while (w < 0 && errno == EINTR);
        if (w <= 0) break;   // the source stops here
        for (size_t got = 0; got < (size_t)w;) {
            ssize_t r; do r = read(p[0], (uint8_t *)dst + done, (size_t)w - got); while (r < 0 && errno == EINTR);
            if (r <= 0) { keep = 0; break; }   // the destination stops here: the pipe still holds bytes, so it goes
            got += (size_t)r; done += (size_t)r;
        }
    }
    if (!keep && p[0] >= 0) { close(p[0]); close(p[1]); p[0] = p[1] = -1; }
    pthread_mutex_unlock(&ppc_pipes[k].mu);
    return done;
}
