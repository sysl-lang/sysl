/* A pseudo-terminal pair, and a terminal's size set: what `sysl.posix.tty`'s `open_pty` and
 * `set_window_size` stand on. Each function answers 0 or an `errno`, and the sysl side reads it.
 *
 * **It is C for the reason `size.c` is**: `TIOCSWINSZ`, `TIOCPTYGNAME` and `struct winsize` are each
 * platform's own, `ioctl` and `fcntl` are variadic, and the way a secondary's name is read differs per
 * C library -- glibc, musl and Bionic have `ptsname_r`, Darwin answers it through an `ioctl`. */

/* `posix_openpt`, `grantpt`, `unlockpt` and `ptsname_r` are declared to a glibc or musl program only
 * under `_GNU_SOURCE` (the first three need X/Open, the last is GNU's own). */
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

/* `fd` made close-on-exec: a pair a program opened is not every child's to inherit. Only the child a
 * terminal is handed to gets the secondary, as its standard streams. */
static int sealed(int fd) {
    int flags = fcntl(fd, F_GETFD);

    if (flags < 0 || fcntl(fd, F_SETFD, flags | FD_CLOEXEC) != 0) return errno;

    return 0;
}

/* The secondary's name for controller `fd`, written into `name` (`room` bytes) with its length in
 * `*len`; 0 or an `errno`. `ERANGE` for a name that does not fit. */
static int secondary_name(int fd, char *name, size_t room, size_t *len) {
#if defined(__APPLE__) && defined(TIOCPTYGNAME)
    /* Darwin's `ptsname` writes a static buffer, and `ptsname_r` is newer than the systems this runs
     * on; the ioctl underneath both is the thread-safe one. Its buffer is 128 bytes by contract. */
    char held[128];

    if (ioctl(fd, TIOCPTYGNAME, held) != 0) return errno;
#elif defined(__linux__)
    char held[128];
    int e = ptsname_r(fd, held, sizeof held);

    /* glibc answers the error; older Bionic answers -1 and sets `errno`. */
    if (e != 0) return e > 0 ? e : errno;
#else
    /* Anywhere else only `ptsname` is certain, and its buffer is static; the copy is taken at once. */
    const char *found = ptsname(fd);

    if (!found) return errno;

    char held[128];
    size_t n = strlen(found);

    if (n >= sizeof held) return ERANGE;

    memcpy(held, found, n + 1);
#endif
    size_t n_held = strlen(held);

    if (n_held > room) return ERANGE;

    memcpy(name, held, n_held);
    *len = n_held;
    return 0;
}

/* A new pseudo-terminal: `*controller` is the side a terminal emulator holds, `*secondary` the
 * terminal a program runs on, opened by `name` (its `*len` bytes written into `name`'s `room`). Both
 * are close-on-exec and neither becomes this program's controlling terminal. On a failure nothing is
 * left open. */
int sysl_tty_open_pty(int *controller, int *secondary, char *name, size_t room, size_t *len) {
#if defined(TIOCSWINSZ)
    int c = posix_openpt(O_RDWR | O_NOCTTY);

    if (c < 0) return errno;

    char path[128];
    size_t n = 0;
    int e = sealed(c);

    if (e == 0 && grantpt(c) != 0) e = errno;
    if (e == 0 && unlockpt(c) != 0) e = errno;
    if (e == 0) e = secondary_name(c, path, sizeof path - 1, &n);

    int s = -1;

    if (e == 0) {
        path[n] = '\0';
        s = open(path, O_RDWR | O_NOCTTY | O_CLOEXEC);

        if (s < 0) e = errno;
    }

    if (e == 0 && n > room) e = ERANGE;

    if (e != 0) {
        if (s >= 0) close(s);

        close(c);
        return e;
    }

    memcpy(name, path, n);
    *len = n;
    *controller = c;
    *secondary = s;
    return 0;
#else
    (void) controller;
    (void) secondary;
    (void) name;
    (void) room;
    (void) len;
    return ENOSYS;
#endif
}

/* The terminal at `fd` told it is `rows` by `cols` cells. The pixel size it held is kept: nothing here
 * knows it, and a program that set one did so on purpose. The kernel sends `SIGWINCH` to the
 * terminal's foreground group when the size changes. */
int sysl_tty_set_window_size(int fd, int rows, int cols) {
#if defined(TIOCSWINSZ)
    struct winsize ws;

    if (ioctl(fd, TIOCGWINSZ, &ws) != 0) return errno;

    ws.ws_row = (unsigned short) rows;
    ws.ws_col = (unsigned short) cols;

    if (ioctl(fd, TIOCSWINSZ, &ws) != 0) return errno;

    return 0;
#else
    (void) fd;
    (void) rows;
    (void) cols;
    return ENOSYS;
#endif
}
