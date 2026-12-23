/* The handler `sysl.signal.watch` installs, and the dispositions around it: what `sysl.signal.hosted`
 * answers `sysl.signal.sys`'s hooks with on a POSIX host. Each function here answers 0 or an `errno`
 * (`sysl_sig_posix_arrivals` a count), and the hook beside it negates that.
 *
 * It is C because a signal handler has to be: it runs between two instructions of whatever the
 * program was doing, and all it does -- add one to a count with a lock-free atomic and, on Linux,
 * `write` to the descriptors listening for the signal -- is what C and POSIX promise is safe there.
 * `struct sigaction`'s layout and `SA_RESTART` differ between the C libraries too, and are named once
 * here rather than transcribed.
 *
 * It sits under `__posix__` so that it is absent on a target with no signals, which is what lets the
 * module go on being compiled for every target.
 */

#include <errno.h>
#include <signal.h>
#include <stdatomic.h>
#include <string.h>
#include <sys/types.h>

/* One past the highest signal number any C library this builds for has: 64 on Linux, 31 on a BSD. */
#define SYSL_SIG_LIMIT 65

static atomic_long sysl_sig_counts[SYSL_SIG_LIMIT];
static struct sigaction sysl_sig_before[SYSL_SIG_LIMIT];
static int sysl_sig_kept[SYSL_SIG_LIMIT];

/* Called by the handler, so async-signal-safe: wakes the signal's listeners where nothing else does. */
static void sysl_sig_listen_heard(int sig);

/* The whole of what runs when a watched signal arrives. */
static void sysl_sig_count(int sig) {
    if (sig > 0 && sig < SYSL_SIG_LIMIT) {
        atomic_fetch_add_explicit(&sysl_sig_counts[sig], 1, memory_order_relaxed);
        sysl_sig_listen_heard(sig);
    }
}

int sysl_sig_posix_watch(int sig) {
    if (sig <= 0 || sig >= SYSL_SIG_LIMIT) return EINVAL;

    struct sigaction now;
    struct sigaction was;

    memset(&now, 0, sizeof now);
    now.sa_handler = sysl_sig_count;
    now.sa_flags = SA_RESTART;
    sigemptyset(&now.sa_mask);

    if (sigaction(sig, &now, &was) != 0) return errno;

    /* Asked again for a signal it already counts, `was` is this handler: the first one is kept. */
    if (!sysl_sig_kept[sig]) {
        sysl_sig_before[sig] = was;
        sysl_sig_kept[sig] = 1;
    }

    return 0;
}

long sysl_sig_posix_arrivals(int sig) {
    if (sig <= 0 || sig >= SYSL_SIG_LIMIT) return -EINVAL;

    return atomic_load_explicit(&sysl_sig_counts[sig], memory_order_acquire);
}

/* `how` is `sysl.signal.sys`'s: 0 the default action, 1 ignored, 2 what `watch` replaced. */
int sysl_sig_posix_disposition(int sig, int how) {
    if (sig <= 0 || sig >= SYSL_SIG_LIMIT) return EINVAL;

    if (how == 2) {
        if (!sysl_sig_kept[sig]) return 0;
        if (sigaction(sig, &sysl_sig_before[sig], NULL) != 0) return errno;

        sysl_sig_kept[sig] = 0;
        return 0;
    }

    struct sigaction now;

    memset(&now, 0, sizeof now);
    now.sa_handler = how == 1 ? SIG_IGN : SIG_DFL;
    sigemptyset(&now.sa_mask);

    return sigaction(sig, &now, NULL) != 0 ? errno : 0;
}

int sysl_sig_posix_send(long pid, int sig) {
    if ((pid_t)pid != pid) return ESRCH;

    return kill((pid_t)pid, sig) != 0 ? errno : 0;
}

static void sysl_sig_listen_raised(int sig);

int sysl_sig_posix_raise(int sig) {
    if (raise(sig) != 0) return errno;

    sysl_sig_listen_raised(sig);
    return 0;
}

/* `sysl.signal.listen`: a descriptor that turns readable when a signal arrives, for a readiness poller
 * to watch. Each function answers a descriptor, a count or zero, or an `errno` negated; `sysl.signal`
 * calls every one of them, and `raise`, with its own lock held.
 *
 * **On kqueue it is a kqueue of its own holding an `EVFILT_SIGNAL`.** That filter records every
 * delivery to the process -- alongside whatever the disposition then does, which is why the counting
 * handler is installed beside it: the filter alone would not stop a `TERM` ending the program. A kqueue
 * is itself a descriptor another kqueue or epoll can watch, readable while it holds an event, and
 * retrieving the event clears it.
 *
 * Darwin's filter sees only a signal sent to the *process*: `raise` sends one to the calling thread,
 * which the handler counts and the filter never hears of. So each listener's kqueue also holds an
 * `EVFILT_USER` named by the signal, and `sysl_sig_posix_raise` triggers it in every listener of the
 * signal it raised -- from ordinary code, after the handler has run, never from inside the handler. A
 * `pthread_kill` from code that is not this module's is counted and taken, but wakes nobody.
 *
 * **A take compares the handler's count too**, since that is what a thread-directed arrival leaves:
 * `seen[0]` is the count at the last take, and `seen[1]` is one when the descriptor reported an arrival
 * whose handler had not yet run -- it can run on another thread a moment after the filter fired -- so
 * the count moving for it later is not reported again. The count is read before the descriptor is
 * emptied: an arrival the count shows has always reached the filter by then.
 *
 * **On Linux it is an `eventfd` the counting handler writes to**, one for each listener, so an arrival
 * is heard whichever thread it is delivered to and no thread's signal mask is touched. (A `signalfd`
 * sees only a signal every thread has blocked, which a library cannot arrange for a whole program.)
 * The descriptor's own counter is the arrivals not yet taken: a take reads it, which empties it in the
 * same step, so `seen` is not used. */

#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || \
    defined(__DragonFly__)

#include <fcntl.h>
#include <stdlib.h>
#include <sys/event.h>
#include <sys/time.h>
#include <unistd.h>

/* Every live listener's kqueue and its signal, for `raise` to trigger. */
static int *sysl_sig_listen_fds;
static int *sysl_sig_listen_sigs;
static size_t sysl_sig_listen_n;
static size_t sysl_sig_listen_cap;

/* The filter hears the signal itself. */
static void sysl_sig_listen_heard(int sig) {
    (void) sig;
}

static int sysl_kq_apply(int kq, struct kevent *ch, int n) {
    for (;;) {
        if (kevent(kq, ch, n, NULL, 0, NULL) == 0) return 0;
        if (errno != EINTR) return errno;
    }
}

int sysl_sig_posix_listen(int sig) {
    if (sig <= 0 || sig >= SYSL_SIG_LIMIT) return -EINVAL;

    if (sysl_sig_listen_n == sysl_sig_listen_cap) {
        size_t cap = sysl_sig_listen_cap == 0 ? 8 : sysl_sig_listen_cap * 2;
        int *fds = realloc(sysl_sig_listen_fds, cap * sizeof *fds);

        if (fds == NULL) return -ENOMEM;
        sysl_sig_listen_fds = fds;

        int *sigs = realloc(sysl_sig_listen_sigs, cap * sizeof *sigs);

        if (sigs == NULL) return -ENOMEM;
        sysl_sig_listen_sigs = sigs;
        sysl_sig_listen_cap = cap;
    }

    int kq = kqueue();

    if (kq < 0) return -errno;

    fcntl(kq, F_SETFD, FD_CLOEXEC);

    struct kevent ch[2];

    EV_SET(&ch[0], (uintptr_t) sig, EVFILT_SIGNAL, EV_ADD | EV_ENABLE, 0, 0, NULL);
    EV_SET(&ch[1], (uintptr_t) sig, EVFILT_USER, EV_ADD | EV_ENABLE | EV_CLEAR, 0, 0, NULL);

    int e = sysl_kq_apply(kq, ch, 2);

    if (e != 0) {
        close(kq);
        return -e;
    }

    sysl_sig_listen_fds[sysl_sig_listen_n] = kq;
    sysl_sig_listen_sigs[sysl_sig_listen_n] = sig;
    sysl_sig_listen_n++;
    return kq;
}

static void sysl_sig_listen_raised(int sig) {
    for (size_t i = 0; i < sysl_sig_listen_n; i++) {
        if (sysl_sig_listen_sigs[i] != sig) continue;

        struct kevent ch;

        EV_SET(&ch, (uintptr_t) sig, EVFILT_USER, 0, NOTE_TRIGGER, 0, NULL);
        (void) sysl_kq_apply(sysl_sig_listen_fds[i], &ch, 1);
    }
}

long sysl_sig_posix_listen_take(int fd, int sig, long long *seen) {
    if (sig <= 0 || sig >= SYSL_SIG_LIMIT) return -EINVAL;

    long long now = atomic_load_explicit(&sysl_sig_counts[sig], memory_order_acquire);
    struct kevent got[2];
    struct timespec zero = {0, 0};
    int n;

    for (;;) {
        n = kevent(fd, NULL, 0, got, 2, &zero);

        if (n >= 0) break;
        if (errno != EINTR) return -errno;
    }

    long long delta = now - seen[0];
    long long owed = seen[1] + (n > 0 ? 1 : 0);

    if (owed > 1) owed = 1;

    long long matched = delta < owed ? delta : owed;

    seen[0] = now;
    seen[1] = owed - matched;

    return n > 0 || delta > matched ? 1 : 0;
}

int sysl_sig_posix_listen_close(int fd, int sig) {
    (void) sig;

    for (size_t i = 0; i < sysl_sig_listen_n; i++) {
        if (sysl_sig_listen_fds[i] != fd) continue;

        sysl_sig_listen_n--;
        sysl_sig_listen_fds[i] = sysl_sig_listen_fds[sysl_sig_listen_n];
        sysl_sig_listen_sigs[i] = sysl_sig_listen_sigs[sysl_sig_listen_n];
        break;
    }

    return close(fd) == 0 ? 0 : -errno;
}

#elif defined(__linux__)

#include <stdint.h>
#include <stdlib.h>
#include <sys/eventfd.h>
#include <time.h>
#include <unistd.h>

/* A live listener. The handler walks these lists with no lock, on any thread, at any moment -- so a node
 * is linked in whole, and one unlinked is freed, and its descriptor closed, only once no handler can
 * still be holding it: `sysl_sig_handling` counts the handlers now inside a walk. Without that wait a
 * handler could write its eight bytes to whatever file was given the number next. The lists change only
 * under `sysl.signal`'s lock.
 *
 * A listener is the process's that made it, `owner`: a `fork`ed child has its parent's descriptors, and a
 * signal to the child is not an arrival in the parent. */
struct sysl_sig_listener {
    int fd;
    pid_t owner;
    struct sysl_sig_listener *_Atomic next;
};

static struct sysl_sig_listener *_Atomic sysl_sig_listeners[SYSL_SIG_LIMIT];
static atomic_int sysl_sig_handling;

/* The process `sysl_sig_handling` counts for. A forked child's copy may include a handler on a thread the
 * child does not have, which would never leave: the count starts again there. */
static pid_t sysl_sig_counted;

static void sysl_sig_count_here(void) {
    pid_t self = getpid();

    if (sysl_sig_counted == self) return;

    atomic_store(&sysl_sig_handling, 0);
    sysl_sig_counted = self;
}

/* Every call here is async-signal-safe, and `errno` is left as the interrupted code had it. The write
 * cannot block, and fails only at a full counter, which is readable already. */
static void sysl_sig_listen_heard(int sig) {
    int before = errno;

    atomic_fetch_add(&sysl_sig_handling, 1);

    struct sysl_sig_listener *l = atomic_load(&sysl_sig_listeners[sig]);

    if (l != NULL) {
        const uint64_t one = 1;
        pid_t self = getpid();

        for (; l != NULL; l = atomic_load(&l->next)) {
            if (l->owner != self) continue;

            ssize_t n = write(l->fd, &one, sizeof one);

            (void) n;
        }
    }

    atomic_fetch_sub(&sysl_sig_handling, 1);
    errno = before;
}

/* The handler has run in the raising thread, and written, before `raise` returns. */
static void sysl_sig_listen_raised(int sig) {
    (void) sig;
}

int sysl_sig_posix_listen(int sig) {
    if (sig <= 0 || sig >= SYSL_SIG_LIMIT) return -EINVAL;

    sysl_sig_count_here();

    struct sysl_sig_listener *l = malloc(sizeof *l);

    if (l == NULL) return -ENOMEM;

    int fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);

    if (fd < 0) {
        int e = errno;

        free(l);
        return -e;
    }

    l->fd = fd;
    l->owner = getpid();
    atomic_init(&l->next, atomic_load(&sysl_sig_listeners[sig]));
    atomic_store(&sysl_sig_listeners[sig], l);
    return fd;
}

long sysl_sig_posix_listen_take(int fd, int sig, long long *seen) {
    (void) seen;

    if (sig <= 0 || sig >= SYSL_SIG_LIMIT) return -EINVAL;

    uint64_t arrivals;

    for (;;) {
        if (read(fd, &arrivals, sizeof arrivals) == (ssize_t) sizeof arrivals) return 1;
        if (errno == EAGAIN || errno == EWOULDBLOCK) return 0;
        if (errno != EINTR) return -errno;
    }
}

int sysl_sig_posix_listen_close(int fd, int sig) {
    if (sig <= 0 || sig >= SYSL_SIG_LIMIT) return -EINVAL;

    sysl_sig_count_here();

    struct sysl_sig_listener *_Atomic *at = &sysl_sig_listeners[sig];
    struct sysl_sig_listener *l;

    while ((l = atomic_load(at)) != NULL && l->fd != fd) at = &l->next;

    if (l == NULL) return -EBADF;

    atomic_store(at, atomic_load(&l->next));

    while (atomic_load(&sysl_sig_handling) > 0) {
        struct timespec pause = {0, 20000};

        (void) nanosleep(&pause, NULL);
    }

    free(l);
    return close(fd) == 0 ? 0 : -errno;
}

#else

static void sysl_sig_listen_heard(int sig) {
    (void) sig;
}

static void sysl_sig_listen_raised(int sig) {
    (void) sig;
}

int sysl_sig_posix_listen(int sig) {
    (void) sig;
    return -ENOSYS;
}

long sysl_sig_posix_listen_take(int fd, int sig, long long *seen) {
    (void) fd, (void) sig, (void) seen;
    return -ENOSYS;
}

int sysl_sig_posix_listen_close(int fd, int sig) {
    (void) fd, (void) sig;
    return -ENOSYS;
}

#endif
