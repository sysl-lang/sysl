/* The handler `sysl.signal.watch` installs, and the dispositions around it: what `sysl.signal.hosted`
 * answers `sysl.signal.sys`'s hooks with on a POSIX host. Each function here answers 0 or an `errno`
 * (`sysl_sig_posix_arrivals` a count), and the hook beside it negates that.
 *
 * It is C because a signal handler has to be: it runs between two instructions of whatever the
 * program was doing, and the one thing it does -- add one to a count with a lock-free atomic -- is the
 * one thing C promises is safe there. `struct sigaction`'s layout and `SA_RESTART` differ between the
 * C libraries too, and are named once here rather than transcribed.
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

/* The whole of what runs when a watched signal arrives. */
static void sysl_sig_count(int sig) {
    if (sig > 0 && sig < SYSL_SIG_LIMIT)
        atomic_fetch_add_explicit(&sysl_sig_counts[sig], 1, memory_order_relaxed);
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
 * **On Linux it is a `signalfd`**, which only sees a signal that is blocked, so the signal is blocked in
 * the calling thread -- and in every thread it starts afterwards, which inherit its mask -- for as long
 * as a listener of it lives. A take reads the records out and adds each to the count the handler keeps,
 * so a `Watch` of the same signal sees what the listener took, and then answers whether the count moved
 * since the listener's `seen` -- which also catches a delivery to a thread that never blocked it, whose
 * handler counted it. */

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

#include <pthread.h>
#include <sys/signalfd.h>
#include <unistd.h>

/* How many listeners each signal has: the first blocks it in the calling thread, the last one closed
 * unblocks it. `sysl.signal` calls these under its own lock. */
static int sysl_sig_listeners[SYSL_SIG_LIMIT];

/* A raised signal is pending on the raising thread, which a `signalfd` read from that thread sees. */
static void sysl_sig_listen_raised(int sig) {
    (void) sig;
}

static int sysl_sig_mask(int how, int sig) {
    sigset_t one;

    sigemptyset(&one);
    sigaddset(&one, sig);
    return pthread_sigmask(how, &one, NULL);
}

int sysl_sig_posix_listen(int sig) {
    if (sig <= 0 || sig >= SYSL_SIG_LIMIT) return -EINVAL;

    int e = sysl_sig_mask(SIG_BLOCK, sig);

    if (e != 0) return -e;

    sigset_t one;

    sigemptyset(&one);
    sigaddset(&one, sig);

    int fd = signalfd(-1, &one, SFD_NONBLOCK | SFD_CLOEXEC);

    if (fd < 0) {
        e = errno;
        if (sysl_sig_listeners[sig] == 0) (void) sysl_sig_mask(SIG_UNBLOCK, sig);
        return -e;
    }

    sysl_sig_listeners[sig]++;
    return fd;
}

long sysl_sig_posix_listen_take(int fd, int sig, long long *seen) {
    if (sig <= 0 || sig >= SYSL_SIG_LIMIT) return -EINVAL;

    struct signalfd_siginfo si;

    for (;;) {
        ssize_t n = read(fd, &si, sizeof si);

        if (n == (ssize_t) sizeof si) {
            if (si.ssi_signo > 0 && si.ssi_signo < SYSL_SIG_LIMIT)
                atomic_fetch_add_explicit(&sysl_sig_counts[si.ssi_signo], 1, memory_order_relaxed);
            continue;
        }

        if (n < 0 && errno == EINTR) continue;
        if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) return -errno;
        break;
    }

    long long now = atomic_load_explicit(&sysl_sig_counts[sig], memory_order_acquire);

    if (now == *seen) return 0;

    *seen = now;
    return 1;
}

int sysl_sig_posix_listen_close(int fd, int sig) {
    int e = close(fd) == 0 ? 0 : errno;

    if (sig > 0 && sig < SYSL_SIG_LIMIT && sysl_sig_listeners[sig] > 0 && --sysl_sig_listeners[sig] == 0)
        (void) sysl_sig_mask(SIG_UNBLOCK, sig);

    return -e;
}

#else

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
