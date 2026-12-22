/* Standard output and standard error as one call per buffer, which is what `sysl.putbytes` and
 * `sysl.eputbytes` write through on a machine with a C library under it.
 *
 * **It is C because `stdout` is a macro.** Darwin's `<stdio.h>` defines it to `__stdoutp`, glibc and
 * musl to their own names, so no `extern` written in sysl reaches the stream by one spelling
 * everywhere.
 *
 * **Standard output stays in stdio's buffer rather than going to `write(1, ...)`**, because it is
 * shared: a package's C calling `printf`, or anything else that writes through `FILE *stdout`, lands in
 * that buffer, and a raw descriptor write would overtake whatever it still held. One queue is what
 * makes the order a program printed in the order it comes out in.
 *
 * **What leaves the buffer is written here rather than by stdio**, because stdio cannot be trusted with
 * a descriptor in non-blocking mode. The mode belongs to the open file description, so a shell or a
 * parent process sharing it can turn it on under a program that never asked. A pipe that is full then
 * answers `EAGAIN`, which stdio takes for a failure of the stream, and what becomes of the bytes
 * differs:
 *
 *   - Darwin keeps the buffer, but `fwrite` answers that it took none of a piece it has already copied
 *     there, so a caller that tries again prints it twice;
 *   - glibc and musl empty the buffer, having written part of it or none.
 *
 * Neither can be mended after the fact, so stdio is never asked to write while there is something it
 * could lose: the bytes it holds and the new ones go out together in one `writev`, an `EAGAIN` waits in
 * `poll` until the descriptor takes more, and the buffer is marked empty afterwards. The buffer is
 * reached through the fields `putc`'s own macro uses, in the platform's `<stdio.h>`. The descriptor's
 * mode is left alone. A real error -- a closed reader, a full disk -- is handed back to stdio, which
 * meets it on the bytes that are left and reports it as it always has.
 *
 * Selected by the `__hosted__` directory it sits in, so a freestanding target -- whose `putchar` is
 * whatever its board supplies, and which has no `FILE` -- compiles none of it.
 */

#include <stddef.h>
#include <stdio.h>

#if defined(_WIN32) || defined(__wasi__)

/* No descriptor here is put in non-blocking mode behind a program's back, so stdio does the writing. */

#if defined(_WIN32)
#include <io.h>
#define write _write
#else
#include <unistd.h>
#endif

size_t sysl_stdout_write(const unsigned char *p, size_t n) {
    return fwrite(p, 1, n, stdout);
}

int sysl_stdout_flush(void) {
    return fflush(stdout);
}

int sysl_flush_all(void) {
    return fflush(NULL);
}

void sysl_stderr_write(const unsigned char *p, size_t n) {
    size_t at = 0;

    while (at < n) {
        size_t left = n - at;
        long k = (long)write(2, p + at, left > (1 << 30) ? (1 << 30) : (unsigned)left);

        if (k <= 0) return;

        at += (size_t)k;
    }
}

#else

#include <errno.h>
#include <poll.h>
#include <string.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <unistd.h>

/* The most one buffer of a `writev` asks for: a total past `INT_MAX` is refused on Darwin. */
#define MOST ((size_t)1 << 30)

/* Waits until `fd` can take bytes, or has something to say about why it never will -- a reader that
 * closed is reported by the next write. `again` is set where the last wait was answered and the write
 * after it still took nothing: a descriptor `poll` cannot judge must not turn this into a spin. */
static void wait_writable(int fd, int again) {
    struct pollfd p = {.fd = fd, .events = POLLOUT};
    int k;

    if (again) poll(NULL, 0, 1);

    do k = poll(&p, 1, -1);
    while (k < 0 && errno == EINTR);
}

/* Writes the `an` bytes at `a` and then the `bn` at `b`, waiting wherever the descriptor is full.
 * Answers how many went, which is short only for a real error. */
static size_t send_all(int fd, const unsigned char *a, size_t an, const unsigned char *b, size_t bn) {
    size_t sent = 0;
    int again = 0;

    while (sent < an + bn) {
        struct iovec v[2];
        int parts = 0;

        if (sent < an) {
            size_t left = an - sent;

            v[parts].iov_base = (void *)(a + sent);
            v[parts++].iov_len = left > MOST ? MOST : left;
        }

        size_t from = sent > an ? sent - an : 0;

        if (bn > from && (sent >= an || an - sent <= MOST)) {
            size_t left = bn - from;

            v[parts].iov_base = (void *)(b + from);
            v[parts++].iov_len = left >= MOST ? MOST - 1 : left;
        }

        ssize_t k = writev(fd, v, parts);

        if (k > 0) {
            sent += (size_t)k;
            again = 0;
        } else if (k < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            wait_writable(fd, again);
            again = 1;
        } else if (k == 0 || errno != EINTR) {
            break;
        }
    }

    return sent;
}

#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__GLIBC__)

enum { UNBUFFERED, BY_LINE, BY_BLOCK };

/* A stream's buffer: where it starts, how many bytes are waiting in it, and how many it holds. */
struct held {
    unsigned char *base;
    size_t len;
    size_t size;
    int mode;
};

#if defined(__GLIBC__)

#include <stdio_ext.h>

/* How many more bytes the buffer takes before stdio would write; none or fewer by line, unbuffered,
 * before the first write, and on a wide stream, which refuses bytes. */
static ptrdiff_t room(FILE *f) {
    return f->_mode > 0 ? 0 : f->_IO_write_end - f->_IO_write_ptr;
}

static void put(FILE *f, const unsigned char *p, size_t n) {
    memcpy(f->_IO_write_ptr, p, n);
    f->_IO_write_ptr += n;
}

static int look(FILE *f, struct held *h) {
    /* A wide stream, or one that was last read, is left to stdio. */
    if (f->_mode > 0 || f->_IO_read_end != f->_IO_write_base) return 0;

    h->base = (unsigned char *)f->_IO_write_base;
    h->len = (size_t)(f->_IO_write_ptr - f->_IO_write_base);
    h->size = (size_t)(f->_IO_buf_end - f->_IO_write_base);
    h->mode = __fbufsize(f) <= 1 ? UNBUFFERED : __flbf(f) ? BY_LINE : BY_BLOCK;
    return f->_IO_buf_base != NULL;
}

/* A wide stream counts as set up, so that it goes on to `look` and is never offered a byte. */
static int is_set_up(FILE *f) {
    return f->_mode > 0 || f->_IO_write_base != NULL;
}

/* The first `n` waiting bytes have been written, and the rest move to the front. */
static void take(FILE *f, struct held *h, size_t n) {
    memmove(h->base, h->base + n, h->len - n);
    f->_IO_write_ptr -= n;
}

/* The position glibc remembers for the descriptor is forgotten, so it asks the system when it next
 * needs one. */
static void moved(FILE *f, size_t n) {
    if (n > 0) f->_offset = -1;
}

static void forget(FILE *f) {
    __fpurge(f);
}

#else

static ptrdiff_t room(FILE *f) {
    return f->_w;
}

static void put(FILE *f, const unsigned char *p, size_t n) {
    memcpy(f->_p, p, n);
    f->_p += n;
    f->_w -= (int)n;
}

static int look(FILE *f, struct held *h) {
    if (!(f->_flags & __SWR) || f->_bf._base == NULL) return 0;

    h->base = f->_bf._base;
    h->len = (size_t)(f->_p - f->_bf._base);
    h->size = (size_t)f->_bf._size;
    h->mode = f->_flags & __SNBF ? UNBUFFERED : f->_flags & __SLBF ? BY_LINE : BY_BLOCK;
    return 1;
}

static int is_set_up(FILE *f) {
    return f->_bf._base != NULL;
}

/* The first `n` waiting bytes have been written, and the rest move to the front. `_w` is the room left
 * in a block, and counts down from zero by line, which is what `putc` reads it as. */
static void take(FILE *f, struct held *h, size_t n) {
    size_t left = h->len - n;

    memmove(h->base, h->base + n, left);
    f->_p = h->base + left;
    f->_w = h->mode == BY_BLOCK ? (int)(h->size - left) : h->mode == BY_LINE ? -(int)left : 0;
}

/* The position the stream remembers for its descriptor, where it is keeping one. */
static void moved(FILE *f, size_t n) {
    if (f->_flags & __SOFF) f->_offset += (fpos_t)n;
}

static void forget(FILE *f) {
    fpurge(f);
}

#endif

/* The bytes that do not simply join the buffer: what is waiting and as much of these as stdio would
 * have written go out, and the rest waits. The stream is locked. */
static size_t spill(FILE *f, const unsigned char *p, size_t n) {
    struct held h;
    int fd = fileno(f);

    /* A stream over no descriptor -- one C put in `stdout`'s place -- is its own writer's business. */
    if (fd < 0) return fwrite(p, 1, n, f);

    /* The buffer, and whether it is kept by line or by block, are chosen at the first write. This one
     * makes stdio choose, and is then forgotten: it is no newline, so nothing leaves. */
    if (!is_set_up(f)) {
        if (putc_unlocked('.', f) == EOF) return 0;

        forget(f);
    }

    if (!look(f, &h)) return fwrite(p, 1, n, f);

    size_t out = n;

    if (h.mode == BY_BLOCK) {
        if (h.len + n <= h.size) return fwrite(p, 1, n, f);

        /* Whole buffers, as stdio writes them. */
        out = (h.len + n) / h.size * h.size - h.len;
    } else if (h.mode == BY_LINE) {
        while (out > 0 && p[out - 1] != '\n') out--;

        if (out == 0 && h.len + n < h.size) return fwrite(p, 1, n, f);

        if (out == 0 || n - out >= h.size) out = n;
    }

    size_t sent = send_all(fd, h.base, h.len, p, out);
    size_t old = sent < h.len ? sent : h.len;

    moved(f, sent);
    take(f, &h, old);

    /* What waits for the next write. After a real error this is where stdio meets it. */
    size_t done = sent - old;

    return done < n ? done + fwrite(p + done, 1, n - done, f) : done;
}

/* Writes out what is waiting; what a real error leaves is still there for `fflush` to report. */
static void drain(FILE *f) {
    struct held h;
    int fd = fileno(f);

    if (fd < 0 || !is_set_up(f) || !look(f, &h) || h.len == 0) return;

    size_t sent = send_all(fd, h.base, h.len, NULL, 0);

    moved(f, sent);
    take(f, &h, sent);
}

#else

/* A C library whose `FILE` is closed to its callers: musl and Bionic. What is waiting cannot be read
 * back, so the descriptor is waited on before stdio writes it. The buffer is no longer than
 * `PIPE_BUF`, and a pipe that is writable takes that many bytes whole; anything longer is written here,
 * once the buffer is empty. */

#include <limits.h>
#include <stdio_ext.h>

static ptrdiff_t room(FILE *f) {
    return __flbf(f) ? 0 : (ptrdiff_t)__fbufsize(f) - (ptrdiff_t)__fpending(f);
}

static void put(FILE *f, const unsigned char *p, size_t n) {
    fwrite(p, 1, n, f);
}

static void drain(FILE *f) {
    int fd = fileno(f);

    if (fd < 0 || __fpending(f) == 0) return;

    wait_writable(fd, 0);
    fflush(f);
}

static size_t spill(FILE *f, const unsigned char *p, size_t n) {
    int fd = fileno(f);

    if (fd < 0) return fwrite(p, 1, n, f);

    if (__fpending(f) + n <= PIPE_BUF) {
        wait_writable(fd, 0);
        return fwrite(p, 1, n, f);
    }

    drain(f);

    size_t done = send_all(fd, p, n, NULL, 0);

    return done < n ? done + fwrite(p + done, 1, n - done, f) : done;
}

#endif

/* Prints `n` bytes on standard output: into the buffer where they fit, and otherwise out with what is
 * there. Answers how many were taken, which is short only when the stream has failed; the caller loops
 * on a short answer and stops on none. The lock is `putc`'s own, held for the wait too, so a second
 * thread's bytes follow these rather than landing among them. */
size_t sysl_stdout_write(const unsigned char *p, size_t n) {
    FILE *f = stdout;

    if (n == 0) return 0;

    flockfile(f);

    if (room(f) >= 0 && n <= (size_t)room(f))
        put(f, p, n);
    else
        n = spill(f, p, n);

    funlockfile(f);
    return n;
}

/* `fflush(stdout)` that loses nothing to a full descriptor. */
int sysl_stdout_flush(void) {
    FILE *f = stdout;

    flockfile(f);
    drain(f);

    int k = fflush(f);

    funlockfile(f);
    return k;
}

/* `fflush(NULL)` that loses nothing of standard output to a full descriptor. */
int sysl_flush_all(void) {
    int k = sysl_stdout_flush();
    int why = errno;

    if (fflush(NULL) != 0) return EOF;

    errno = why;
    return k;
}

/* The flush at the end of the program, ahead of stdio's own. A destructor runs after every `atexit`
 * handler, so what those print is written too. */
__attribute__((destructor)) static void at_exit(void) {
    flockfile(stdout);
    drain(stdout);
    funlockfile(stdout);
}

/* Writes `n` bytes to standard error, which has no buffer in front of it: they have left when this
 * returns. A real error ends it, there being nowhere left to report that to. */
void sysl_stderr_write(const unsigned char *p, size_t n) {
    send_all(2, p, n, NULL, 0);
}

#endif
