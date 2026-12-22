// What `sysl.fs.hosted` asks of C because only a header can answer it. Every function here makes one
// call and hands back that call's own answer; the `errno` a failure leaves is read on the sysl side,
// straight afterwards.
//
// Everything used here is in wasi-libc as well as in the POSIX C libraries, which is why the file sits
// under `__hosted__` rather than `__posix__`. Windows is hosted too and has none of it, so the file is
// empty there and the hooks are left for whatever answers them on that system.
#if !defined(_WIN32)

// glibc and musl declare `statx`, the only Linux call that answers a birth time, only to
// `_GNU_SOURCE`; it has to be said before the first header.
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE 1
#endif

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

// `sysl.fs.sys`'s open flags, which are that interface's own numbers.
enum {
    SYSL_FS_OPEN_READ = 1,
    SYSL_FS_OPEN_WRITE = 2,
    SYSL_FS_OPEN_CREATE = 4,
    SYSL_FS_OPEN_TRUNCATE = 8,
    SYSL_FS_OPEN_APPEND = 16,
    SYSL_FS_OPEN_UNCACHED = 32,
    SYSL_FS_OPEN_EXCLUSIVE = 64,
    SYSL_FS_OPEN_SYNC = 128,
    SYSL_FS_OPEN_DSYNC = 256,
    SYSL_FS_OPEN_NOFOLLOW = 512
};

// A C library with no `O_DSYNC` gets `O_SYNC`, which promises everything `O_DSYNC` does and more.
#if !defined(O_DSYNC) && defined(O_SYNC)
#define O_DSYNC O_SYNC
#endif

// glibc shows `O_DIRECT` only to `_GNU_SOURCE`, under its own name `__O_DIRECT` otherwise.
#if defined(__linux__) && !defined(O_DIRECT) && defined(__O_DIRECT)
#define O_DIRECT __O_DIRECT
#endif

// The interface's flags turned into this C library's `O_*`, whose values differ between the C
// libraries -- `O_CREAT` is 0x200 on Darwin and 0x40 on Linux -- and are only written down in a header.
static int sysl_fs_host_how(unsigned flags) {
    int how;

    if ((flags & SYSL_FS_OPEN_READ) && (flags & SYSL_FS_OPEN_WRITE)) how = O_RDWR;
    else if (flags & SYSL_FS_OPEN_WRITE) how = O_WRONLY;
    else how = O_RDONLY;

    if (flags & SYSL_FS_OPEN_CREATE) how |= O_CREAT;
    if (flags & SYSL_FS_OPEN_TRUNCATE) how |= O_TRUNC;
    if (flags & SYSL_FS_OPEN_APPEND) how |= O_APPEND;
#ifdef O_DIRECT
    if (flags & SYSL_FS_OPEN_UNCACHED) how |= O_DIRECT;
#endif
    if (flags & SYSL_FS_OPEN_EXCLUSIVE) how |= O_EXCL;
#ifdef O_SYNC
    if (flags & SYSL_FS_OPEN_SYNC) how |= O_SYNC;
#endif
#ifdef O_DSYNC
    if (flags & SYSL_FS_OPEN_DSYNC) how |= O_DSYNC;
#endif
#ifdef O_NOFOLLOW
    if (flags & SYSL_FS_OPEN_NOFOLLOW) how |= O_NOFOLLOW;
#endif

    return how;
}

// `open` with the interface's flags. A descriptor, or -1 with `errno` set.
//
// An uncached open is `O_DIRECT` where the C library has it (Linux). Darwin has no such flag: the
// same effect is `fcntl(F_NOCACHE)` on the descriptor afterwards. A C library with neither refuses
// the open with `ENOTSUP` rather than quietly handing back a cached file.
//
// A flag this C library has no `O_*` for is refused the same way, with `ENOSYS` ("not supported on
// this target"), never an open that quietly drops it: a program asking not to follow a link, or for
// its writes to be durable, must not be handed a file that does neither.
int sysl_fs_host_open(const char *path, unsigned flags, unsigned mode) {
#if !defined(O_DIRECT) && !defined(F_NOCACHE)
    if (flags & SYSL_FS_OPEN_UNCACHED) {
        errno = ENOTSUP;
        return -1;
    }
#endif
#if !defined(O_SYNC)
    if (flags & (SYSL_FS_OPEN_SYNC | SYSL_FS_OPEN_DSYNC)) {
        errno = ENOSYS;
        return -1;
    }
#endif
#if !defined(O_NOFOLLOW)
    if (flags & SYSL_FS_OPEN_NOFOLLOW) {
        errno = ENOSYS;
        return -1;
    }
#endif

    /* Close-on-exec, so a child started by `sysl.process` does not inherit the file. */
    int fd = open(path, sysl_fs_host_how(flags) | O_CLOEXEC, (mode_t) mode);

#if !defined(O_DIRECT) && defined(F_NOCACHE)
    if (fd >= 0 && (flags & SYSL_FS_OPEN_UNCACHED) && fcntl(fd, F_NOCACHE, 1) != 0) {
        int why = errno;

        close(fd);
        errno = why;
        return -1;
    }
#endif

    return fd;
}

// What `File.sync_data` asks: the file's contents on the device, and the metadata only where reading
// them back needs it. `fdatasync` on Linux; elsewhere, where the C library has no cheaper call, plain
// `fsync` -- which on Darwin hands the data to the drive without forcing the drive's own cache.
int sysl_fs_host_sync_data(int fd) {
#if defined(__linux__) || defined(__wasi__)
    return fdatasync(fd);
#else
    return fsync(fd);
#endif
}

// What `File.full_sync` asks: the bytes on the platter or the flash, whatever the drive's write cache
// holds. Darwin's `fsync` stops at the drive, so it takes `fcntl(F_FULLFSYNC)`; a filesystem that does
// not know that request (some network and FUSE ones) answers `ENOTSUP` or `EINVAL`, and `fsync` is
// then the strongest call there is. Elsewhere `fsync` already is the full one.
int sysl_fs_host_full_sync(int fd) {
#ifdef F_FULLFSYNC
    if (fcntl(fd, F_FULLFSYNC) == 0) return 0;
    if (errno != ENOTSUP && errno != EINVAL && errno != ENOTTY) return -1;
#endif
    return fsync(fd);
}

// What `File.non_blocking` asks: `O_NONBLOCK`, whose value only a header says, set or cleared among the
// flags the open file already has. `ENOTSUP` where the C library has no such mode.
int sysl_fs_host_non_blocking(int fd, int on) {
#if defined(O_NONBLOCK) && defined(F_SETFL)
    int flags = fcntl(fd, F_GETFL);

    if (flags < 0) return -1;

    int want = on ? flags | O_NONBLOCK : flags & ~O_NONBLOCK;

    return want == flags || fcntl(fd, F_SETFL, want) != -1 ? 0 : -1;
#else
    (void) fd;
    (void) on;
    errno = ENOTSUP;
    return -1;
#endif
}

// The five calls that take or answer an `off_t`, whose width is the platform's: 64 bits on every
// 64-bit host and on wasm32, 32 on a 32-bit Linux. The sysl side always speaks 64.
long long sysl_fs_host_lseek(int fd, long long offset, int whence) {
    return (long long) lseek(fd, (off_t) offset, whence);
}

long long sysl_fs_host_pread(int fd, void *into, size_t room, long long offset) {
    return (long long) pread(fd, into, room, (off_t) offset);
}

long long sysl_fs_host_pwrite(int fd, const void *from, size_t len, long long offset) {
    return (long long) pwrite(fd, from, len, (off_t) offset);
}

int sysl_fs_host_ftruncate(int fd, long long length) {
    return ftruncate(fd, (off_t) length);
}

int sysl_fs_host_truncate(const char *path, long long length) {
    return truncate(path, (off_t) length);
}

// `sysl.fs.sys.stat_created`: the bit of `Stat.has` saying a birth time was filled in.
enum { SYSL_FS_STAT_CREATED = 1 };

// What `stat` knows, as the sixteen numbers of `sysl.fs.sys.Stat` in its order.
//
// `struct stat` is the transcription `sysl.fs` refuses: every field's offset, and several fields'
// widths, differ between the platforms, and being wrong about one reads the wrong bytes rather than
// failing. The timestamps are seconds and nanoseconds separately, because the *member* holding them
// is what the platforms disagree about -- `st_mtimespec` against `st_mtim` -- while `struct
// timespec` itself is standard.
//
// **A birth time is Darwin's alone among what `struct stat` holds** (`st_birthtimespec`), and Darwin
// answers it zero for a filesystem that keeps none, so zero is read as "unknown" rather than as 1970.
// Linux has no birth time in `struct stat` at all; it comes from `statx`, below.
static void sysl_fs_host_fill(const struct stat *st, long long *out) {
    out[0]  = (long long) st->st_size;
    out[1]  = (long long) st->st_mode;
    out[2]  = (long long) st->st_nlink;
    out[3]  = (long long) st->st_uid;
    out[4]  = (long long) st->st_gid;
    out[5]  = (long long) st->st_ino;
    out[6]  = (long long) st->st_dev;

#ifdef __APPLE__
    out[7]  = (long long) st->st_mtimespec.tv_sec;
    out[8]  = (long long) st->st_mtimespec.tv_nsec;
    out[9]  = (long long) st->st_atimespec.tv_sec;
    out[10] = (long long) st->st_atimespec.tv_nsec;
    out[11] = (long long) st->st_ctimespec.tv_sec;
    out[12] = (long long) st->st_ctimespec.tv_nsec;
#else
    out[7]  = (long long) st->st_mtim.tv_sec;
    out[8]  = (long long) st->st_mtim.tv_nsec;
    out[9]  = (long long) st->st_atim.tv_sec;
    out[10] = (long long) st->st_atim.tv_nsec;
    out[11] = (long long) st->st_ctim.tv_sec;
    out[12] = (long long) st->st_ctim.tv_nsec;
#endif

    out[13] = 0;
    out[14] = 0;
    out[15] = 0;

#ifdef __APPLE__
    if (st->st_birthtimespec.tv_sec != 0 || st->st_birthtimespec.tv_nsec != 0) {
        out[13] = (long long) st->st_birthtimespec.tv_sec;
        out[14] = (long long) st->st_birthtimespec.tv_nsec;
        out[15] = SYSL_FS_STAT_CREATED;
    }
#endif
}

// **On Linux every reading is one `statx`** (4.11; glibc 2.28, musl 1.2.5, Bionic API 30), so the
// birth time comes in the same call as everything else and is about the same file. A filesystem that
// keeps none leaves `STATX_BTIME` out of the answer's mask, and the time is then left unknown. A
// kernel without the call answers `ENOSYS`, and a container whose seccomp filter predates it `EPERM`;
// either is answered by `stat`, without a birth time, as a C library without `statx` is.
//
// The kernel's `STATX_*` names can be in scope where the C library declares no `statx` -- glibc
// before 2.28 shows them through the kernel headers, and Bionic below API 30 declares the call only
// for the level that has it -- so the library's own version is asked as well. musl defines the
// names beside the call (1.2.5), so for musl the name is the answer.
#if defined(__linux__) && defined(STATX_BTIME) && defined(AT_STATX_SYNC_AS_STAT)
#if defined(__GLIBC__) && (__GLIBC__ < 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ < 28))
#elif defined(__ANDROID__) && __ANDROID_API__ < 30
#else
#define SYSL_FS_HOST_STATX 1
#endif
#endif

#if defined(SYSL_FS_HOST_STATX)
#include <sys/sysmacros.h>

// Zero, -1 with `errno` set, or 1 where `statx` is not there to ask and the caller asks `stat`.
static int sysl_fs_host_statx(int dir, const char *path, int flags, long long *out) {
    struct statx sx;

    if (statx(dir, path, flags | AT_STATX_SYNC_AS_STAT, STATX_BASIC_STATS | STATX_BTIME, &sx) != 0)
        return (errno == ENOSYS || errno == EPERM) ? 1 : -1;

    out[0]  = (long long) sx.stx_size;
    out[1]  = (long long) sx.stx_mode;
    out[2]  = (long long) sx.stx_nlink;
    out[3]  = (long long) sx.stx_uid;
    out[4]  = (long long) sx.stx_gid;
    out[5]  = (long long) sx.stx_ino;
    /* The encoding `stat` answers `st_dev` in, so a reading from either compares equal. */
    out[6]  = (long long) makedev(sx.stx_dev_major, sx.stx_dev_minor);
    out[7]  = (long long) sx.stx_mtime.tv_sec;
    out[8]  = (long long) sx.stx_mtime.tv_nsec;
    out[9]  = (long long) sx.stx_atime.tv_sec;
    out[10] = (long long) sx.stx_atime.tv_nsec;
    out[11] = (long long) sx.stx_ctime.tv_sec;
    out[12] = (long long) sx.stx_ctime.tv_nsec;
    out[13] = 0;
    out[14] = 0;
    out[15] = 0;

    if (sx.stx_mask & STATX_BTIME) {
        out[13] = (long long) sx.stx_btime.tv_sec;
        out[14] = (long long) sx.stx_btime.tv_nsec;
        out[15] = SYSL_FS_STAT_CREATED;
    }
    return 0;
}
#endif

// `follow` picks between `stat` and `lstat`: what a path names, or the path itself.
int sysl_fs_host_stat(const char *path, int follow, long long *out) {
#if defined(SYSL_FS_HOST_STATX)
    int asked = sysl_fs_host_statx(AT_FDCWD, path, follow ? 0 : AT_SYMLINK_NOFOLLOW, out);

    if (asked <= 0) return asked;
#endif
    struct stat st;

    if ((follow ? stat(path, &st) : lstat(path, &st)) != 0) return -1;

    sysl_fs_host_fill(&st, out);
    return 0;
}

int sysl_fs_host_fstat(int fd, long long *out) {
#if defined(SYSL_FS_HOST_STATX)
    int asked = sysl_fs_host_statx(fd, "", AT_EMPTY_PATH, out);

    if (asked <= 0) return asked;
#endif
    struct stat st;

    if (fstat(fd, &st) != 0) return -1;

    sysl_fs_host_fill(&st, out);
    return 0;
}

// The name of the next entry in a directory stream, or NULL at the end of it -- and NULL after a
// failure too, which is why `errno` is zeroed first: only a number left behind tells the two apart.
// `struct dirent` is laid out differently on every platform, and the name is the one field a caller
// wants.
const char *sysl_fs_host_readdir(void *stream) {
    errno = 0;

    struct dirent *entry = readdir((DIR *) stream);

    return entry ? entry->d_name : (const char *) 0;
}

// -- beneath a directory ------------------------------------------------------------------------------
//
// What `sysl.fs.Dir` stands on: a path resolved inside one directory descriptor, with a symbolic link
// at ANY component refused (`ELOOP`) and a way out of the directory refused (`EXDEV`). The kernel does
// the refusing, in the same call that opens, so nothing can be swapped between a check and the use.
//
// - **Linux**: `openat2` with `RESOLVE_BENEATH | RESOLVE_NO_SYMLINKS` (5.6). glibc has no wrapper, so
//   it is the raw system call; a kernel without it answers `ENOSYS`, which the sysl side hears as "not
//   supported on this target" -- never as a fallback that would not confine.
// - **Darwin**: `openat` with `O_NOFOLLOW_ANY` (macOS 11), and `O_RESOLVE_BENEATH` where the SDK has
//   it. Darwin answers `ENOTCAPABLE` for an escape, which is turned into Linux's `EXDEV` here so the
//   sysl side knows one number.
// - **Anything else** answers `ENOSYS` from every call below.
//
// `sysl.fs` has already refused an absolute path and collapsed every `.` and `..` component away (a
// `..` climbing above `dir` refused) before it gets here, so no path reaching these holds either.

#if defined(__linux__)
#include <sys/syscall.h>
#if defined(SYS_openat2) && defined(__has_include)
#if __has_include(<linux/openat2.h>)
#include <linux/openat2.h>
#define SYSL_FS_HOST_OPENAT2 1
#endif
#endif
#endif

#include <string.h>

#if defined(SYSL_FS_HOST_OPENAT2) || (defined(__APPLE__) && defined(O_NOFOLLOW_ANY))
#define SYSL_FS_HOST_BENEATH 1
#endif

// `rel` opened beneath `dir` with the C library's `how`, refusing every link and every escape.
static int sysl_fs_host_beneath(int dir, const char *rel, int how, mode_t mode) {
#if defined(SYSL_FS_HOST_OPENAT2)
    struct open_how wanted;

    memset(&wanted, 0, sizeof wanted);
    wanted.flags = (unsigned long long) (how | O_CLOEXEC);
    /* `openat2` refuses a mode where nothing is created, where `openat` ignores it. */
    if (how & O_CREAT) wanted.mode = (unsigned long long) mode;
    wanted.resolve = RESOLVE_BENEATH | RESOLVE_NO_SYMLINKS;

    return (int) syscall(SYS_openat2, dir, rel, &wanted, sizeof wanted);
#elif defined(SYSL_FS_HOST_BENEATH)
    int confine = O_NOFOLLOW_ANY;
#ifdef O_RESOLVE_BENEATH
    confine |= O_RESOLVE_BENEATH;
#endif
    /* Darwin refuses `O_NOFOLLOW` beside `O_NOFOLLOW_ANY` with `EINVAL`; the second already asks
       everything the first does, so an open asking `nofollow` is answered by it alone. */
    int fd = openat(dir, rel, (how & ~O_NOFOLLOW) | confine | O_CLOEXEC, mode);

#ifdef ENOTCAPABLE
    if (fd < 0 && errno == ENOTCAPABLE) errno = EXDEV;
#endif
    return fd;
#else
    (void) dir; (void) rel; (void) how; (void) mode;
    errno = ENOSYS;
    return -1;
#endif
}

// How a directory is opened only to resolve names inside it. glibc shows `O_PATH` only to
// `_GNU_SOURCE`, under its own name `__O_PATH` otherwise.
#if defined(SYSL_FS_HOST_OPENAT2) && !defined(O_PATH) && defined(__O_PATH)
#define O_PATH __O_PATH
#endif

#if defined(SYSL_FS_HOST_OPENAT2) && defined(O_PATH)
#define SYSL_FS_HOST_SEARCH (O_PATH | O_DIRECTORY)
#elif defined(O_SEARCH)
#define SYSL_FS_HOST_SEARCH O_SEARCH
#else
#define SYSL_FS_HOST_SEARCH (O_RDONLY | O_DIRECTORY)
#endif

// The directory to be confined to: `path` opened as a directory, its last component not followed if
// it is a link (`ELOOP`) and refused if it is not a directory (`ENOTDIR`). The components before it
// are the caller's own path and are followed as any path is -- `/tmp` is a link on macOS.
//
// Darwin answers `ENOTDIR` rather than `ELOOP` for a link to a directory under `O_DIRECTORY`, so that
// one answer is looked at again. The kernel has already refused; the second look only picks the words.
int sysl_fs_host_dir_open(const char *path) {
    int fd = open(path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);

    if (fd < 0 && errno == ENOTDIR) {
        struct stat st;

        errno = (lstat(path, &st) == 0 && S_ISLNK(st.st_mode)) ? ELOOP : ENOTDIR;
    }
    return fd;
}

int sysl_fs_host_open_beneath(int dir, const char *rel, unsigned flags, unsigned mode) {
    return sysl_fs_host_beneath(dir, rel, sysl_fs_host_how(flags), (mode_t) mode);
}

// The directory holding `rel`'s last component, opened beneath `dir`, with `*name` set to that
// component. `rel` is written: trailing slashes go, and the last slash becomes a terminator. Where
// `rel` is one name the answer is `dir` itself and `*owned` is zero, so the caller closes only what
// this opened. -1 with `errno` set where the directories above the name cannot be reached.
#if defined(SYSL_FS_HOST_BENEATH)
static int sysl_fs_host_parent(int dir, char *rel, const char **name, int *owned) {
    size_t n = strlen(rel);

    while (n > 1 && rel[n - 1] == '/') rel[--n] = 0;

    char *slash = strrchr(rel, '/');

    if (slash == (char *) 0) {
        *name = rel;
        *owned = 0;
        return dir;
    }

    *slash = 0;
    *name = slash + 1;
    *owned = 1;
    return sysl_fs_host_beneath(dir, rel, SYSL_FS_HOST_SEARCH, 0);
}
#endif

// What `fstatat` knows about `rel` beneath `dir`, in `sysl.fs.sys.Stat`'s order. The last component is
// described rather than followed, so a link there is reported as a link; one above it is refused.
int sysl_fs_host_stat_beneath(int dir, char *rel, long long *out) {
#if defined(SYSL_FS_HOST_BENEATH)
    const char *name;
    int owned;
    int at = sysl_fs_host_parent(dir, rel, &name, &owned);

    if (at < 0) return -1;

#if defined(SYSL_FS_HOST_STATX)
    int asked = sysl_fs_host_statx(at, name, AT_SYMLINK_NOFOLLOW, out);

    if (asked <= 0) {
        int why = errno;

        if (owned) close(at);
        errno = why;
        return asked;
    }
#endif
    struct stat st;
    int rc = fstatat(at, name, &st, AT_SYMLINK_NOFOLLOW);
    int why = errno;

    if (owned) close(at);
    if (rc != 0) {
        errno = why;
        return -1;
    }

    sysl_fs_host_fill(&st, out);
    return 0;
#else
    (void) dir; (void) rel; (void) out;
    errno = ENOSYS;
    return -1;
#endif
}

// `unlinkat` of `rel` beneath `dir`. The last component is the name removed, so a link there is the
// link removed and never what it points at; a link above it is refused.
int sysl_fs_host_unlink_beneath(int dir, char *rel) {
#if defined(SYSL_FS_HOST_BENEATH)
    const char *name;
    int owned;
    int at = sysl_fs_host_parent(dir, rel, &name, &owned);

    if (at < 0) return -1;

    int rc = unlinkat(at, name, 0);
    int why = errno;

    if (owned) close(at);

    errno = why;
    return rc;
#else
    (void) dir; (void) rel;
    errno = ENOSYS;
    return -1;
#endif
}

// `mkdirat` of `rel` beneath `dir`, born with the permission bits `mode`. A link as the last component
// is something already there (`EEXIST`) and is never followed; a link above it is refused.
int sysl_fs_host_mkdir_beneath(int dir, char *rel, unsigned mode) {
#if defined(SYSL_FS_HOST_BENEATH)
    const char *name;
    int owned;
    int at = sysl_fs_host_parent(dir, rel, &name, &owned);

    if (at < 0) return -1;

    int rc = mkdirat(at, name, (mode_t) mode);
    int why = errno;

    if (owned) close(at);

    errno = why;
    return rc;
#else
    (void) dir; (void) rel; (void) mode;
    errno = ENOSYS;
    return -1;
#endif
}

// `unlinkat` with `AT_REMOVEDIR` of `rel` beneath `dir`: the empty directory there removed. A link as
// the last component is not a directory (`ENOTDIR`) and is never followed; a link above it is refused.
int sysl_fs_host_rmdir_beneath(int dir, char *rel) {
#if defined(SYSL_FS_HOST_BENEATH)
    const char *name;
    int owned;
    int at = sysl_fs_host_parent(dir, rel, &name, &owned);

    if (at < 0) return -1;

    int rc = unlinkat(at, name, AT_REMOVEDIR);
    int why = errno;

    if (owned) close(at);

    errno = why;
    return rc;
#else
    (void) dir; (void) rel;
    errno = ENOSYS;
    return -1;
#endif
}

// -- a rename that never replaces -------------------------------------------------------------------
//
// `from` moved to `to` only where nothing is at `to`, the check and the move one operation in the
// kernel (`EEXIST` where something is there):
//
// - **Darwin**: `renamex_np` with `RENAME_EXCL` (macOS 10.12). It keeps `rename(2)`'s rule that two
//   names of ONE file -- the same path twice, or two hard links -- is success with nothing done, where
//   Linux answers `EEXIST` because something is at the destination. The two are made to agree on
//   Linux's answer: names that `lstat` finds to be one file are `EEXIST` before the call. Between that
//   check and the call nothing can be replaced; the most a race can do is turn a rename that would
//   have done nothing into a refusal.
// - **Linux**: `renameat2` with `RENAME_NOREPLACE` (3.15), as the raw system call because glibc
//   declares its wrapper only to `_GNU_SOURCE` and only from 2.28. A filesystem that cannot do it
//   answers `EINVAL`; a kernel without the call answers `ENOSYS`.
// - **Anything else** answers `ENOSYS` -- never a check followed by a plain `rename`, which is a race
//   that replaces what appears between the two.

/* `renameat` (POSIX) and Darwin's `renamex_np` / `renameatx_np` are declared here. */
#include <stdio.h>

int sysl_fs_host_rename_no_replace(const char *from, const char *to) {
#if defined(__APPLE__) && defined(RENAME_EXCL)
    struct stat a, b;

    if (lstat(from, &a) == 0 && lstat(to, &b) == 0 && a.st_dev == b.st_dev && a.st_ino == b.st_ino) {
        errno = EEXIST;
        return -1;
    }
    return renamex_np(from, to, RENAME_EXCL);
#elif defined(__linux__) && defined(SYS_renameat2)
    return (int) syscall(SYS_renameat2, AT_FDCWD, from, AT_FDCWD, to, 1 /* RENAME_NOREPLACE */);
#else
    (void) from; (void) to;
    errno = ENOSYS;
    return -1;
#endif
}

// `from` moved to `to`, both beneath `dir`: each one's directory opened beneath `dir` as
// `sysl_fs_host_parent` opens it, so a link or an escape above either last component is refused, and
// the move made between the two descriptors. A link as either last component is the link itself,
// moved or replaced, never what it names. `exclusive` asks for the move only where nothing is at
// `to`, by the calls `sysl_fs_host_rename_no_replace` makes, at the two directories: `renameatx_np`
// with `RENAME_EXCL` on Darwin (two names of one file answering `EEXIST`, as there), `renameat2` with
// `RENAME_NOREPLACE` on Linux, `ENOSYS` anywhere else.
int sysl_fs_host_rename_beneath(int dir, char *from, char *to, int exclusive) {
#if defined(SYSL_FS_HOST_BENEATH)
    const char *from_name;
    const char *to_name;
    int from_owned, to_owned;
    int a = sysl_fs_host_parent(dir, from, &from_name, &from_owned);

    if (a < 0) return -1;

    int b = sysl_fs_host_parent(dir, to, &to_name, &to_owned);

    if (b < 0) {
        int why = errno;

        if (from_owned) close(a);
        errno = why;
        return -1;
    }

    int rc;

    if (!exclusive) {
        rc = renameat(a, from_name, b, to_name);
    } else {
#if defined(__APPLE__) && defined(RENAME_EXCL)
        struct stat sa, sb;

        if (fstatat(a, from_name, &sa, AT_SYMLINK_NOFOLLOW) == 0 &&
            fstatat(b, to_name, &sb, AT_SYMLINK_NOFOLLOW) == 0 &&
            sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino) {
            errno = EEXIST;
            rc = -1;
        } else {
            rc = renameatx_np(a, from_name, b, to_name, RENAME_EXCL);
        }
#elif defined(__linux__) && defined(SYS_renameat2)
        rc = (int) syscall(SYS_renameat2, a, from_name, b, to_name, 1 /* RENAME_NOREPLACE */);
#else
        errno = ENOSYS;
        rc = -1;
#endif
    }

    int why = errno;

    if (from_owned) close(a);
    if (to_owned) close(b);

    errno = why;
    return rc;
#else
    (void) dir; (void) from; (void) to; (void) exclusive;
    errno = ENOSYS;
    return -1;
#endif
}

#endif
