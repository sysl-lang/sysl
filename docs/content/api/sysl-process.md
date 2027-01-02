---
title: sysl.process
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.process
summary: "Starting another program and waiting for what it does."
requires: "requires { posix }"
---

**It is `sysl.process` rather than `sysl.posix.process`, and the difference is what the module
*is* rather than how it is built.** Starting a child is the same idea on every hosted system --
a program, its arguments, and how it ended -- and only the mechanism underneath differs, which is
what `__posix__` is for. `sysl.posix` is for bindings that are POSIX and have no equivalent
elsewhere: `sysl.posix.tty` is there because `termios` is what it is, and a Windows console is a
different model rather than the same one spelled differently. `sysl.fs` made this same call and
hides `dirent` the same way.

**It requires `posix` and not `os`, and that is a correction rather than a narrowing.** On a
hosted target the whole of the mechanism is `posix_spawn`, or `fork` and `execve`, and neither
exists outside POSIX. It said `os` until
the WASI row arrived and made the difference visible: preview1 has no way to start a program at
all, and Windows was already the same case with nobody building for it.

**An iPhone or iPad starts no programs.** iOS lets no app start one, become one or copy itself, so on
a device every call here that would -- `run`, `capture`, `start`, `spawn`, `exec`, `fork` -- fails with
"not supported on this target" without trying, and so do `children`, `group_members` and
`resident_bytes` of another process, which no iOS program may ask about. In the simulator, whose
processes are the Mac's, the calls that start a program work, and those three answer as a device does.

**Everything it asks of the machine goes through the hooks of `sysl.process.sys`** -- start a
program, wait for it, signal it, name a file for a captured stream, and read or change which user
and group the program runs as (`identity.sysl`) -- which the library answers
over POSIX on a hosted target and a program answers itself, with an `@export` per hook, on a
target with no C library: a kernel with its own process calls, whose shell can then be written
with this module.

**A child can be held while it runs, and that is as far as management goes.** `run` and `capture`
start one program and wait for it; `start` is `capture` with the wait taken out, answering a
`Child` whose `wait` hands back exactly what `capture` would have. That is what a build tool
running several compilers at once needs -- start them all, then collect them in whatever order
suits it. A `Child` can be sent a signal. A `Spawned` -- what `spawn` and `fork` answer -- also
hands out its pid and can be started in a process group of its own, which is what a shell's job
control needs. Watching and restarting children is *supervision*, and that is not here: a program
that wants it wants a different surface, which can go under `sysl.posix` when something actually
needs it.

**`fork` copies this program into a child**, which ends with `exit_now`. It is how work goes to
another processor when that work needs everything this program has already built.

**A pipeline is `spawn` and `pipe`.** `spawn` starts a program with its three streams wherever the
caller says and neither waits nor captures, answering a `Spawned` whose `wait` answers a `Status`
and reads no file; `pipe` makes the two ends one child writes into and another reads from. Every
stage is started first and every stage waited for after, which is the one order a pipe allows --
and the reason `capture` does not use one.

**The one thing a call that waits cannot do without is a way to stop waiting.** "Runs a program
and waits for it" says nothing about a program that never ends, and a caller with no bound has no
move left: a child stuck on a socket nobody answers, or on a prompt nobody is there to type at,
holds its parent for as long as the machine is up. So `run` and `capture` take a `timeout`, and a
child that outstays it is stopped and reported as `TimedOut` -- the caller names a bound and this
module keeps it.

**Nothing here goes through a shell**, which is why the arguments are a list rather than one
string. `system(3)` would hand the text to `/bin/sh`, and then a filename with a space in it is
two arguments and one with a `;` in it is a second command -- so a caller would have to quote,
and quoting correctly for a shell is a thing nobody does right the second time. `execvp` takes
the vector as it is given, so a path is a path whatever is in it.

## Index

[`available_memory`](#available_memory) [`capture`](#capture) [`children`](#children) [`exec`](#exec) [`exit_now`](#exit_now) [`find_program`](#find_program) [`foreground_group`](#foreground_group) [`foreground_group`](#foreground_group-1) [`fork`](#fork) [`group`](#group) [`group_id`](#group_id) [`group_members`](#group_members) [`group_name`](#group_name) [`hostname`](#hostname) [`new_session`](#new_session) [`open_file_limit`](#open_file_limit) [`pid`](#pid) [`pipe`](#pipe) [`process_group`](#process_group) [`raise_open_file_limit`](#raise_open_file_limit) [`real_group`](#real_group) [`real_user`](#real_user) [`resident_bytes`](#resident_bytes) [`run`](#run) [`set_foreground_group`](#set_foreground_group) [`set_group`](#set_group) [`set_open_file_limit`](#set_open_file_limit) [`set_process_group`](#set_process_group) [`set_user`](#set_user) [`spawn`](#spawn) [`start`](#start) [`total_memory`](#total_memory) [`try_wait_change`](#try_wait_change) [`try_wait_pid`](#try_wait_pid) [`user`](#user) [`user_account`](#user_account) [`user_account`](#user_account-1) [`user_id`](#user_id) [`user_name`](#user_name) [`wait_change`](#wait_change) [`wait_pid`](#wait_pid) [`Account`](#account) [`Change`](#change) [`Child`](#child) [`Children`](#children-1) [`Forked`](#forked) [`Group`](#group-1) [`Limit`](#limit) [`OpenFileLimit`](#openfilelimit) [`Output`](#output) [`Session`](#session) [`Spawned`](#spawned) [`Status`](#status) [`Stdio`](#stdio) [`Usage`](#usage) [`Var`](#var) [Display for Change](#display-for-change) [Display for Child](#display-for-child) [Display for Limit](#display-for-limit) [Display for Spawned](#display-for-spawned) [Display for Status](#display-for-status) [Drop for Child](#drop-for-child) [Drop for Spawned](#drop-for-spawned) [Eq for Change](#eq-for-change) [Eq for Status](#eq-for-status)

## Functions

### `available_memory`

```sysl
available_memory() -> Result[u64, IoError]
```

The memory the machine can hand a program now without swapping, in bytes. Linux reads `MemAvailable`
from `/proc/meminfo`, or `MemFree + Buffers + Cached` on a kernel before 3.14 that has no such line.
It is a moment's answer: it moves as other programs allocate, and is never more than
`total_memory()`.

**On macOS and iOS it is the free pages, the file cache and the purgeable pages.** Memory that
programs hold, idle or not, is not counted. The system may choose to compress programs' idle memory to supply what
is asked for, rather than drop file cache. It limits how often its page counts are computed afresh,
so an answer may be up to a second old, and need not yet show memory the program has just allocated
or freed.

**A target with no way to ask** (`UNSUPPORTED` from its supplier) fails with that error.

### `capture`

```sysl
capture[P: PathLike, A: PathLike = string, D: PathLike = string, E: PathLike = string](program: P, args: []const A = [], dir: D = D.from_path_text(""), env: []const Var[E] = [], stderr: bool = false, timeout: int = 0, inherit_env: bool = true, stdin: Stdio = Inherit, group: Group = Inherit, foreground: bool = false) -> Result[Output, IoError]
```

Run a program, wait for it, and collect what it wrote to its standard output.

For asking a program a question -- what version it is, where something lives, what devices are
attached. The output is collected through a file rather than a pipe, which is not an
implementation detail worth hiding: a pipe has a buffer, and a parent that waits for a child
while the child waits for the parent to drain that buffer is a deadlock that only appears once
the output gets long enough. Nothing here can deadlock, and adding a second stream does not
change that -- two pipes is where the deadlock gets *easier* to reach, and two files is two
files.

**`stderr` is what a tool reporting a failure needs, and it is off by default.** Without it a
program that ran and exited non-zero says only that it failed: the reason was written to a stream
this call let through to the terminal, where a tool cannot read it and a person may not be
looking. Asking for it puts the message in `Output.err` and takes it *off* the terminal, which is
the trade -- so a call whose output a person is watching should leave it alone, and one whose
answer another program is reading should not.

`timeout` is how many milliseconds the child may take, and zero -- the default -- means it may
take as long as it likes. **What a child wrote before it ran out of time still comes back**: the
files are read whatever the status is, so a program that printed half an answer and then hung
hands over the half, which is usually what says where it stopped.

The files are removed before this returns, whether the child succeeded or not.

`env` and `inherit_env` mean what they mean for `run`: added to this program's environment by
default, the whole of the child's with `inherit_env = false`. So does `stdin`: this program's own
input by default, or a file the child reads (`FromPath`, `FromFile`). And `group` and `foreground`:
the process group the child starts in, and whether it is given the terminal (`Group`).

It is `start` followed at once by `wait`, and is written as exactly that, so the two can never
come to answer differently.

### `children`

```sysl
children(pid: int) -> Result[Buf[int], IoError]
```

The live processes whose parent is `pid`, as pids, found as `group_members` finds a group's. This
program's own children are `children(int(pid()))`, one per `start`, `spawn` or `run` not yet waited
for, and not the children's own children.

**A parent with no children, or one that is gone, answers `Ok` with an empty buffer.** **A `pid` of zero
or less fails** with `Other(22)`. The answer is a snapshot. iOS and a target with no processes fail with
`UNSUPPORTED`'s error, as `group_members` does.

### `exec`

```sysl
exec[P: PathLike, A: PathLike = string, E: PathLike = string](program: P, args: []const A = [], env: []const Var[E] = [], inherit_env: bool = true) -> IoError
```

Replaces this program with `program`, run with `args`, and answers only if that failed.

**On success nothing comes back**: the process goes on -- the same id, the same parent, the same
open descriptors, the same working directory -- running the other program from its beginning, and
nothing of this one is left to return to. What a shell's `exec` builtin, a login program and a
wrapper that sets something up and then becomes its target all need.

`program`, `args`, `env` and `inherit_env` mean what they mean for `run`, the arguments and the
variables each text or bytes, and one holding a zero byte refused with `Other(22)`: a name with no `/` is looked for
on the `PATH` the new program will have, as `find_program` looks for it, `env` is added to this
program's environment, and with `inherit_env = false` it is the whole of it. Whatever this program
has printed and not yet written out is written first, since the buffer holding it goes with the image.

**The answer is an `IoError` rather than a `Result`**, there being no success to carry: `NotFound`
for a program that is not there, `PermissionDenied` for one that may not be run, and this program
carries on exactly as it was -- everything that can fail is checked before anything is given up.

**There is no `fork` beside it, deliberately**, as Rust's and Go's standard libraries have none.
A fork copies one thread of a program that may have several, mid-way through whatever the others
held -- an allocator's lock, a half-written buffer -- and every count of every shared value along
with it. Starting another program is `run`, `capture` or `start`; becoming one is this. A kernel's
own runtime, which owns every thread and every count there is, is where a fork belongs.

### `exit_now`

```sysl
exit_now(code: int) -> never
```

Ends this program at once, with exit status `code`, running nothing on the way out: no `atexit`
handler, no counted heap's report, no destructor of anything still held. What it printed is written
out first, so nothing a child said is lost.

**It is how a child `fork` made ends** -- the parent's way out is the parent's, and runs only once,
in the parent. A program that is not a child of `fork` ends with `exit`, which runs its handlers;
this is for the one that must not.

### `find_program`

```sysl
find_program[P: PathLike, D: PathLike = string, E: PathLike = string](program: P, dir: D = D.from_path_text(""), env: []const Var[E] = [], inherit_env: bool = true) -> Option[P]
```

The path of the file that starting `program` runs, or `None` where nothing would start.

It is the search `spawn`, `run`, `capture`, `start` and `exec` make themselves, so its answer is the
file they run, given the same `dir`, `env` and `inherit_env`: a shell's `command -v` for a program
that is about to start one, or wants to say that it cannot.

**A `program` holding a `/` is that path as it stands**, and is answered where it may be run. Any
other name is looked for in the directories of the `PATH` the program would be given, in order:

  - a `PATH` in `env`, the last if there are several; else this program's own, unless `inherit_env` is
    `false`; else the system's default list, `confstr(_CS_PATH)` (see `Var`);
  - an empty entry is the current directory;
  - a directory, and a file this program may not run, are passed over wherever they are found, and so
    is an entry that is not there or is no directory. **Where nothing else has the name, a start says
    so with `PermissionDenied`** rather than `NotFound`; here both are `None`.

**The path is answered as it was found.** It is relative where the entry is relative -- `./tool` for
an empty one -- and a symbolic link is answered as itself rather than as what it points at, so a
program that looks at the name it was started by sees the one it was asked for.

`dir` is where the program would be started, as it is for `run`, and an empty one means wherever this
program is. **A child is in its directory before it runs anything**, so a relative `program` and a
relative entry are looked for from `dir`, and a relative answer is relative to it.

    find_program("git")                                          // Some("/usr/bin/git")
    find_program("tool", env = [Var("PATH", "/opt/tool/bin")])   // where a child given that PATH looks

The name is text or bytes, and the path comes back as the same type. An entry that is not UTF-8 hides
no other; a program found *in* one has a path no `string` holds, which is `None` for a text name, as
it is for `sysl.env.get`, and is answered for the name's bytes: `find_program("tool".bytes)`.

A text holding a zero byte is in no file's name, and is `None`. Nothing is started and nothing is
kept: a file may come or go between this and a start, so a program that means to start one starts it
and reads the error.

### `foreground_group`

```sysl
foreground_group() -> Result[int, IoError]
```

The process group the controlling terminal gives its keys to -- the foreground job.

The controlling terminal is the one this program's session belongs to, whatever its standard
streams have been pointed at. **A program with none -- started by a service manager, a test runner,
anything not sitting at a terminal -- is an error**: `Other(6)` on a POSIX host, `ENXIO`.

### `foreground_group`

```sysl
foreground_group(fd: int) -> Result[int, IoError]
```

The process group the terminal at descriptor `fd` gives its keys to, as POSIX's `tcgetpgrp`.

**A terminal emulator asks the controller of its pseudo-terminal**
(`foreground_group(pty.controller.fd()?)`) and is told the job in front of the shell it hosts: it is
the shell's own group at a prompt, and a command's while the command runs. A terminal that is this
program's controlling terminal answers too, as `foreground_group()` does.

A descriptor that is not a terminal is `Other(25)`, `ENOTTY`, and so is another session's terminal
asked from the terminal's own side (a pseudo-terminal's `secondary`). A target with no terminals or
no process groups fails with `unsupported()`.

### `fork`

```sysl
fork() -> Result[Forked, IoError]
```

Copies this program into a child process, and answers in both: `InParent` with the child in this
program, `InChild` in the copy.

    fork()? match
        InChild ->
            println("in the child")
            exit_now(0)
        InParent(child) -> println(child.wait()?)

The child starts with a copy of everything this program had at the call -- its memory, its open
files, its environment and its directory -- and goes on from the `fork` with its own copy, so what
either changes afterwards the other never sees. That is what makes it the way to give work to
another processor that needs everything this program has already built: the child reads the
parent's data as it stood, and nothing has to be sent to it. What the child makes goes back through
a `pipe` or a file, and what it says about how it went through its exit status.

**Only the thread that called `fork` goes on in the child.** Every other thread this program had is
simply absent there, stopped wherever it was: a lock one of them held -- a `sysl.threads` mutex, a
channel's -- stays held in the child for ever, and a value it was half-way through changing is
half-changed. The allocator is the exception the C library makes, its locks taken before the copy
and given back on both sides (`pthread_atfork` on glibc, libmalloc's own on macOS), so a child may
allocate whatever the other threads were doing. A child that keeps to its own thread's data and the
heap is safe; one that waits on another thread's lock waits for ever.

**Whatever this program had buffered for its output is written out before the copy**, so the child
does not start holding its parent's unwritten lines -- what `println` wrote, which C's buffer holds
when standard output is not a terminal -- to write a second time.

**The child ends with `exit_now`, not by returning.** Returning from the copy of `main` runs the
parent's way out a second time, in the child: every `atexit` handler the parent registered -- a
terminal's settings put back, a counted heap's report of what the *parent* still held -- runs again
from the child. `exit_now` ends the child with nothing run but its own output written out.

The error half is a child that could not be made -- `Other(11)` (`EAGAIN`) at the limit of
processes, `Other(12)` (`ENOMEM`) -- and nothing was copied then. A child that ran and failed is a
`Status` at the wait: an exit code it chose, or the signal that ended it -- `Signalled(6)` for a
panic, which aborts.

### `group`

```sysl
group() -> u32
```

The group the program acts as: the effective group id, compared with `sysl.fs.Meta.group`.

### `group_id`

```sysl
group_id(name: string) -> Result[u32, IoError]
```

The id of the group the system's group database calls `name`, as POSIX's `getgrnam_r`, and the
reverse of `group_name`, with `user_id`'s answers: `NotFound` for a name with no entry.

### `group_members`

```sysl
group_members(pgid: int) -> Result[Buf[int], IoError]
```

The live processes whose process group is `pgid`, as pids: macOS's `proc_listpids` with
`PROC_PGRP_ONLY`, Linux's `/proc/<n>/stat` scanned for the group field. A child that has exited but
has not been waited for yet is still listed, as `ps` lists it; once `wait_pid` has reaped it, it is not.

**A group nothing is in, or one that has ended, answers `Ok` with an empty buffer**, and so does a
group the program may not see. **A `pgid` of zero or less fails** with `Other(22)` (`EINVAL`). The
answer is a snapshot: a process may have exited or started by the time it is read. iOS, which lists
processes for no program, and a target with no processes fail with `UNSUPPORTED`'s error.

### `group_name`

```sysl
group_name(id: u32) -> Result[string, IoError]
```

The name the system's group database gives group `id`, as POSIX's `getgrgid_r`: `group_name(0)` is
`"wheel"` on macOS and `"root"` on Linux, and `group_name(group())` is the program's own group's.

It answers as `user_name` does: **an id with no entry is `NotFound`**, a name that is not valid
UTF-8 is `InvalidUtf8`, a lookup that failed is the system's own error, and a target with no group
database fails with `unsupported()`. A group with more members than any first guess holds is still
answered: the lookup grows its room until the entry fits.

### `hostname`

```sysl
hostname() -> Result[string, IoError]
```

The name this machine calls itself, as POSIX's `gethostname`: `"build-7"`, or a fully qualified
`"build-7.example.org"`, whichever the host was configured with. It is whatever the host says and
is not looked up in any directory, so it need not resolve to an address.

**Fails with `InvalidUtf8`** where the host's name is not valid UTF-8, and with the system's own
error where the call fails. **A target with no notion of a host name** (`UNSUPPORTED` from its
supplier) fails with that error too, rather than inventing one.

### `new_session`

```sysl
new_session() -> Result[int, IoError]
```

This program made the leader of a new session and of a new process group in it, answering the
new session's id -- its own process id, and the new group's number.

**The new session has no controlling terminal**, which is the point: it is what a login program
does in the child it starts a shell in, so that the terminal the shell then opens becomes that
session's. A program that already leads a process group -- a job a shell started with `Group.New`,
or one that called `set_process_group()` -- is `NotPermitted`, and stays where it was.

### `open_file_limit`

```sysl
open_file_limit() -> Result[OpenFileLimit, IoError]
```

The program's limit on open files: POSIX's `getrlimit` of `RLIMIT_NOFILE`.

**Both halves are what the system will really give.** macOS lets the soft and the hard limit be
any number, or none, and stops every process at `kern.maxfilesperproc` whatever they say; there
each is answered as that where it is higher, so it can be less than `ulimit -n` prints.

**Fails** with `UNSUPPORTED`'s error on a target with no such limit.

### `pid`

```sysl
pid() -> u32
```

This program's process id: the number no other program running beside it has, which is what
names a file, a directory or a cache entry this run alone owns. It is POSIX's `getpid`, and what a
`Child`'s `pid` is to the program that started it.

**A target that keeps no processes answers 0**, as it answers 0 for a user: there is one program, and
nothing beside it to be told apart from. So does a supplier that does not know the question.

### `pipe`

```sysl
pipe() -> Result[(File, File), IoError]
```

A pipe: the end its bytes are read from, then the end they are written into.

Both are ordinary `File`s, so this program can read or write one itself as well as hand it to a
child with `FromFile` or `ToFile`. Neither is inherited by a child except as the stream it was
handed as -- each end closes when a program is started, and the child gets its own copy where it was
asked for -- so a child never holds an end of a pipe it was not given.

**Every end has to be closed for a pipeline to finish, this program's copies included.** A reader
sees the end of its input only when no write end is open anywhere, and a writer whose reader has
gone is told so (`SIGPIPE`, or `EPIPE` from the write) only when no read end is: so close the write
end as soon as the stage that writes into it has started, and the read end as soon as the stage that
reads from it has. A write end this program still holds is a reader waiting for ever.

### `process_group`

```sysl
process_group() -> int
```

The process group this program is in. It is a number above zero; **a target with no process
groups answers zero**, as it answers user 0 for `user()`, everything there being one group.

### `raise_open_file_limit`

```sysl
raise_open_file_limit(to: Limit = Unlimited) -> Result[Limit, IoError]
```

Raises the limit on open files to `to`, or as near to it as the hard limit allows, and answers the
limit now in force. With no argument that is as high as it goes. **It never lowers the limit**: one
already as high is left alone, and is the answer.

This is a server's first line. A shell on macOS starts a program with room for 256 descriptors and
one on Linux commonly with 1024, far below what either system allows, and a server holds one for
every connection:

    raise_open_file_limit() match
        Ok(now) -> println(s"room for $now")
        Err(e) -> eprintln(s"the limit stays as it is: $e")

**The children keep the limit there was before.** The low one is there for programs that call
`select`, which has room for 1024 descriptors, and for those that close every descriptor they might
have one by one; a child started under a server's limit can break or crawl. So `run`, `capture`,
`start`, `spawn` and `exec` hand on the soft limit from before the first raise, and
`set_open_file_limit` is how a program chooses one for its children as well. `fork` copies this
program, raised limit included.

**It has a price where a very large program starts many children**: putting the limit back takes a
step inside the child that `posix_spawn` has no way to ask for, so from the first raise a child is
started with `fork` and `exec`, which takes longer the more memory this program holds. Setting the
limit instead of raising it keeps `posix_spawn`.

**Fails** with `UNSUPPORTED`'s error on a target with no such limit. A failure changes nothing.

### `real_group`

```sysl
real_group() -> u32
```

The group of the user who started the program: the real group id.

### `real_user`

```sysl
real_user() -> u32
```

The user who started the program: the real user id. It is `user()` unless the program changed
who it acts as -- it is set-user-ID, or it called `set_user`.

### `resident_bytes`

```sysl
resident_bytes(pid: int) -> Result[u64, IoError]
```

The resident memory of the process `pid`, in bytes: the pages it has in RAM now. macOS reads
`pti_resident_size` through `proc_pidinfo`; Linux reads field 2 of `/proc/<pid>/statm` times the
page size. `resident_bytes(child.pid())` is a child's, and `resident_bytes(int(pid()))` this program's own.

**Fails** for a process that is not there (a reaped child, a number nothing has; `NotFound`), for one
the program may not look at (`NotPermitted`), and for a `pid` of zero or less, which names no process.
iOS answers this program's own alone: any other `pid` there, and every one on a target with no
processes, fails with `UNSUPPORTED`'s error.

### `run`

```sysl
run[P: PathLike, A: PathLike = string, D: PathLike = string, E: PathLike = string](program: P, args: []const A = [], dir: D = D.from_path_text(""), env: []const Var[E] = [], timeout: int = 0, inherit_env: bool = true, stdout: Stdio = Inherit, stderr: Stdio = Inherit, stdin: Stdio = Inherit, group: Group = Inherit, foreground: bool = false) -> Result[Status, IoError]
```

Run a program, wait for it, and say how it ended.

**The child shares this program's streams**, so what it prints appears as it prints it and
anything it reads comes from the same place. That is what makes this the call for a build, an
install or anything else whose output a person is watching go by.

`dir` is where the child starts, and an empty one means wherever this program is. The child's
directory is its own -- this program does not move.

**`program`, `args`, `dir` and `env` are each text or bytes**, as every path `sysl.fs` takes is,
since what the system hands a child is bytes: a file name `sysl.fs.entry_bytes` listed reaches the
child exactly as it is. A list holds one type, so where one argument is bytes a text beside it gives
its own:

    run("rm", ["-f".bytes, name])

One that holds a zero byte is refused with `Other(22)` before anything is started, as a path is: a
child reads each up to its first one, and would be told something this program never said.

`timeout` is how many milliseconds the child may take, and zero -- the default -- means it may
take as long as it likes. A child that outstays it is asked to stop and then made to, and the
answer is `TimedOut`.

`env` is added to this program's environment, unless `inherit_env` is `false`, in which case it
is the child's whole environment -- see `Var` for which `PATH` the program is then looked for on.
It is the last parameter but three rather than beside `env` so that a call already passing `stderr`
or `timeout` by position keeps meaning what it meant.

`stdout` and `stderr` say where the child's two output streams go -- this program's own by
default, or a file (`Stdio`): `run("ls", ["/"], stdout = ToPath("listing.txt"))` is a shell's
`ls / > listing.txt`. `stdin` says where its input comes from -- `FromPath("names.txt")` is a
shell's `< names.txt`, and `FromFile` a file or a pipe's read end this program has open. It is the
last parameter for the same reason `inherit_env` is not beside `env`. A file this call opened is
closed before it returns, and one that cannot be opened is an error before anything is started.

`group` is the process group the child is started in and `foreground` whether that group is given
the controlling terminal before the child's program runs -- see `Group`, and `foreground_group` for
taking the terminal back. Both come last so that every call written before them keeps its meaning.

It is `spawn` followed at once by `wait`, and is written as exactly that.

The error half is for a child that could not be *started*: a program that is not there reports
`NotFound`, and one that is not executable reports `PermissionDenied` -- for a name looked for on the
`PATH`, where nothing further along it can be run either (`find_program`). **A program that ran and
failed is `Ok`**, carrying a non-zero `Status`, because it did start and its exit status is an
answer rather than a failure of this call. **A child that ran out of time is `Ok` too**, for the
same reason and with `TimedOut`: this call did what it was asked, and what happened is about the
child.

### `set_foreground_group`

```sysl
set_foreground_group(pgid: int) -> Result[unit, IoError]
```

The controlling terminal made to give its keys to process group `pgid`.

**It works from the background too**, which is what a shell needs: once a foreground job ends or
stops, the shell is a background process of its own terminal, and taking the terminal back is
`set_foreground_group(process_group())`. A group that does not exist, or belongs to another
session, is `NotPermitted`; a program with no controlling terminal is `foreground_group`'s error.

### `set_group`

```sysl
set_group(id: u32) -> Result[unit, IoError]
```

The program made to act as group `id`, as POSIX's `setgid`, with `set_user`'s rule: a program
acting as user 0 may take any group, and any other only one it already has.

### `set_open_file_limit`

```sysl
set_open_file_limit(soft: Limit) -> Result[unit, IoError]
```

Sets the limit on open files, up or down, **for this program and every program it starts from now
on**. The hard limit stays as it is. A program that wants more room for itself wants
`raise_open_file_limit`, which never lowers the limit and leaves its children's alone.

Descriptors already open above a lowered limit stay open; it is the next one that fails.

**Fails** with `Other(22)` (`EINVAL`) for a limit above the hard one, having changed nothing, and
with `UNSUPPORTED`'s error on a target with no such limit.

### `set_process_group`

```sysl
set_process_group(pgid: int = 0) -> Result[unit, IoError]
```

This program moved into process group `pgid` -- or, with zero, the default, made the leader of a
group of its own, numbered by its process id.

**It is the first thing a job-control shell does**: in a group of its own, a Ctrl-C at its prompt
goes to the shell's group alone rather than to whatever started it, and
`set_foreground_group(process_group())` then gives it the terminal. A program that already leads
its group is left as it is. A group in another session, and a program that leads a session (a login
shell after `new_session`), are `NotPermitted`.

### `set_user`

```sysl
set_user(id: u32) -> Result[unit, IoError]
```

The program made to act as user `id`, as POSIX's `setuid`. **It is privileged**: a program acting
as user 0 becomes `id` for good -- real, effective and saved ids together, so the privilege is
given up rather than set aside -- and any other program may only move between the ids it already
has. Anything else is `NotPermitted`.

A program giving up user 0 for another user calls `set_group` FIRST: once it is no longer user 0
it may not change its group either.

### `spawn`

```sysl
spawn[P: PathLike, A: PathLike = string, D: PathLike = string, E: PathLike = string](program: P, args: []const A = [], dir: D = D.from_path_text(""), env: []const Var[E] = [], timeout: int = 0, inherit_env: bool = true, stdin: Stdio = Inherit, stdout: Stdio = Inherit, stderr: Stdio = Inherit, group: Group = Inherit, foreground: bool = false, session: Session = Inherit) -> Result[&Spawned, IoError]
```

Start a program with its three streams where the caller says, and answer it without waiting for it
or collecting anything.

`stdin`, `stdout` and `stderr` are each a `Stdio`: this program's own stream by default, a file named
by its path (`FromPath` for the input, `ToPath` for an output), or a file this program has open
(`FromFile`, `ToFile`) -- a pipe's end among them, which is what makes this the call a pipeline is
built from. `echo hi | tr a-z A-Z` is two of them:

    val (r, w) = pipe()?
    val echo = spawn("echo", ["hi"], stdout = ToFile(w))?
    w.close()
    val tr = spawn("tr", ["a-z", "A-Z"], stdin = FromFile(r))?
    r.close()
    echo.wait()?
    tr.wait()?

**Who closes what.** A file this call opened for a path it closes again before it returns. A file
handed in as `ToFile` or `FromFile` stays open and stays the caller's: the child has a copy of its
own by the time this returns, so the caller's copy is free to close -- and for a pipe it must be, or
the stage reading it never sees its input end (see `pipe`).

`dir`, `env`, `timeout` and `inherit_env` mean what they mean for `run`; `timeout` is kept by `wait`.
`group` and `foreground` say which process group the child starts in and whether that group is
given the terminal before the child's program runs (`Group`); `foreground` with `Group.Inherit` is
refused before anything starts, `Other(22)`, the terminal being this program's group's already.
The error half is for a child that could not be started -- `NotFound` for a program that is not
there, a stream handed the wrong direction refused before anything starts (`Stdio`), a terminal
there is none of -- and a program that ran and failed is a `Status` at the wait.

`session = Session.New(terminal)` starts the child as the leader of a session of its own on
`terminal`, its controlling terminal and every stream left at `Inherit` (`Session`) -- a shell
hosted on a pseudo-terminal:

    var pty = tty.open_pty()?
    tty.set_window_size(pty.controller.fd()?, tty.WindowSize(24, 80))?
    val shell = spawn("sh", session = Session.New(pty.secondary))?
    pty.secondary.close()?

after which what the shell writes is read from `pty.controller`, and what is written there is typed.
Read the controller to its end or close it before `wait`, or before the `Spawned` is dropped: macOS
does not let a program finish exiting while its terminal output is unread (`sysl.posix.tty.Pty`).

### `start`

```sysl
start[P: PathLike, A: PathLike = string, D: PathLike = string, E: PathLike = string](program: P, args: []const A = [], dir: D = D.from_path_text(""), env: []const Var[E] = [], stderr: bool = false, timeout: int = 0, inherit_env: bool = true, stdin: Stdio = Inherit, group: Group = Inherit, foreground: bool = false) -> Result[&Child, IoError]
```

Start a program and answer it as a `Child`, without waiting for it.

It takes what `capture` takes, meaning the same things, and `wait` answers what `capture` answers
-- so `capture(p, args)` and `start(p, args)?.wait()` are the same call with room in the middle.
That room is the point: start several, then wait for them in any order, and they run at the same
time.

**The error half is for a child that could not be started**, exactly as in `capture`: a program
that is not there is `NotFound` here, at the start, rather than later at the wait -- there is no
child to hand back, and no files left behind for one.

`timeout` bounds the child's whole life from this call, but it is kept by `wait`: a child is only
stopped for outstaying it while somebody is waiting for it, or when its `Child` is dropped.

### `total_memory`

```sysl
total_memory() -> Result[u64, IoError]
```

The physical memory the machine has, in bytes: macOS's `hw.memsize`, Linux's `sysinfo` total
(`totalram` times `mem_unit`). It is what is installed, not what is free.

**A target with no way to ask** (`UNSUPPORTED` from its supplier) fails with that error.

### `try_wait_change`

```sysl
try_wait_change(of: Children, stops: bool = true) -> Result[Option[(int, Change)], IoError]
```

`wait_change` **without waiting for it**: `Ok(None)` while no child in `of` has changed since it
was last asked, and otherwise the same answer, a child that `Ended` reaped at that moment. The
errors are `wait_change`'s.

### `try_wait_pid`

```sysl
try_wait_pid(pid: int) -> Result[Option[Status], IoError]
```

Whether the child numbered `pid` has ended, **without waiting for it**, as `Spawned.try_wait` asks:
`Ok(None)` while it runs and `Some` of how it ended once it has, the child reaped at that moment.
The errors are `wait_pid`'s: a pid that is not this program's child, or already reaped, is `Other(10)`,
and `pid` of zero or less is `Other(22)`.

### `user`

```sysl
user() -> u32
```

The user the program acts as: the effective user id, the one a filesystem checks a permission
against and makes a new file's owner. Compare it with `sysl.fs.Meta.owner` to ask whether a file is
the program's own.

### `user_account`

```sysl
user_account[P: PathLike = string](id: u32) -> Result[Account[P], IoError]
```

The entry the system's user database has for user `id`, as POSIX's `getpwuid_r`: the login name,
the home directory, the login shell and the primary group. `user_account(user())?.shell` is the
shell a terminal emulator starts.

**This is the database's answer, not the environment's**: `HOME` and `SHELL` may say otherwise
(`sysl.fs.home_dir` reads `HOME`).

`user_account[[]u8](id)` answers the paths as bytes. **An id with no entry is `NotFound`**; a name,
or a path asked for as a `string`, that is not valid UTF-8 is `InvalidUtf8`; a lookup that failed is
the system's own error; and a target with no user database fails with `unsupported()`.

### `user_account`

```sysl
user_account[P: PathLike = string](name: string) -> Result[Account[P], IoError]
```

The entry for the user the database calls `name`, as POSIX's `getpwnam_r`, with the answers of
`user_account(id)`. A name with no entry is `NotFound`, and whether case matters is the database's
own, as for `user_id`. Where two names share an id, each is answered with its own entry.

### `user_id`

```sysl
user_id(name: string) -> Result[u32, IoError]
```

The id of the user the system's user database calls `name`, as POSIX's `getpwnam_r`, and the
reverse of `user_name`: `user_id("root")` is 0, and `user_id(user_name(user())?)` is `user()`.

**A name with no entry is `NotFound`**, and so is one holding a zero byte, which no entry's name can
hold. The name is handed to the database exactly as given -- nothing is trimmed or folded here --
and whether case matters is the database's own: macOS's matches `"ROOT"` too, Linux's files do
not. A lookup that failed is the system's own error; a target with no user database fails with
`unsupported()`.

### `user_name`

```sysl
user_name(id: u32) -> Result[string, IoError]
```

The name the system's user database gives user `id`, as POSIX's `getpwuid_r`: `user_name(0)` is
`"root"`, and `user_name(user())` is the program's own login name.

**An id with no entry is `NotFound`**, which is a different answer from a lookup that failed (the
system's own error) and from a name that is not valid UTF-8 (`InvalidUtf8`). **A target with no user
database** (`UNSUPPORTED` from its supplier) fails with that error.

### `wait_change`

```sysl
wait_change(of: Children, stops: bool = true) -> Result[(int, Change), IoError]
```

Waits until a child in `of` changes, and answers which one -- its pid -- and how.

**This is the wait a job-control shell is built on.** With `stops`, the default, a job stopped by
Ctrl-Z comes back as `Stopped` and the shell takes the terminal back and prompts again; a `fg` or
`bg` sends it `SIGCONT` and it comes back as `Continued`; and only `Ended` reaps it. `InGroup` waits
for whichever stage of a job changes first, so a shell waits for a pipeline by its group until every
stage has ended. With `stops` false a stop or a continue is waited past, and the answer is always
`Ended`.

**A child this reaps must be one nobody holds a handle for**: a `Spawned` or `Child` that is still
held would wait for a pid that is gone, and stop one that may by then be another program's -- so
`detach` a `Spawned` before waiting for it here. A signal arriving during the wait does not end it.
A pid or group with no child of this program in it is `Other(10)` (`ECHILD`); a `Pid` or `InGroup`
of a number that names nothing -- zero or less, or group 1 -- is `Other(22)`.

### `wait_pid`

```sysl
wait_pid(pid: int) -> Result[Status, IoError]
```

Waits for the child numbered `pid` to end and says how it ended, exactly as `Spawned.wait` does --
for a child nobody holds a `Spawned` for: one `detach` let go of, or one a previous image of this
program started before it became this one.

There is no `timeout`: it waits for as long as it takes. **The child is reaped**, so a second wait
on the same pid is an error -- the pid is no longer this program's child, and `Other(10)` (`ECHILD`)
is what says so, as it is for any pid that never was. `pid` of zero or less is `Other(22)` rather
than waitpid's process-group meanings, which are not offered.

## Types

### `Account`

```sysl
struct Account[P]
    name: string
    id: u32
    group: u32
    home: P
    shell: P
```

A user's entry in the system's user database, as `user_account` answers it.

`home` and `shell` are paths, so they are a `string` or the bytes of one, whichever was asked for
(`sysl.path.PathLike`). `home` is what the entry holds, which may name a directory that does not
exist, or be empty.

### `Change`

```sysl
enum Change
    Ended(status: Status)
    Stopped(signal: int)
    Continued
```

How a child changed, as `wait_change` reports it.

**`Ended` is the only one that reaps**: the child is gone, and `status` says how, as `Spawned.wait`
would have. `Stopped` is a child a signal stopped -- Ctrl-Z's `SIGTSTP` (18 on Darwin, 20 on Linux),
`SIGSTOP`, or `SIGTTIN`/`SIGTTOU` for a background job that touched the terminal -- with that signal's
number; `Continued` is a stopped child a `SIGCONT` set going again. Both leave it this program's
child, to be waited for again.

### `Child`

```sysl
struct Child
    private[process] id: i32
    private began: i64
    private timeout: int
    private out_path: []u8
    private err_path: []u8
    private answer: Option[Result[Output, IoError]]
    private pgid: i64
    private cost: Option[Usage]
```

A child that has been started and not yet waited for.

**It owns the child and the files its streams go to**, so it is only ever reached through a
`&Child` -- `start` answers one -- and when the last reference goes, whatever it still holds is
let go of. A child that was waited for has nothing left but its answer. One that was *not* is
ended and reaped there and then, so dropping a `Child` never leaves a zombie behind: a child that
had already finished is reaped, and one still running is asked to stop, made to after a short
grace, and reaped -- the same two steps a `timeout` takes. Stopping it rather than leaving it to
run is not severity for its own sake: its output files are removed in the same breath, so a child
left running would be writing into files nobody can open any more, and a program that genuinely
wanted it to carry on should have waited for it.

**The streams go to files, not pipes, and that is what makes several at once safe.** A pipe has a
buffer, and a child that fills it blocks until somebody reads -- so with pipes, a program waiting
for one child while a second fills its pipe deadlocks, and one waiting for the second while the
first fills its pipe deadlocks the other way. Reading every pipe as it fills would need a loop
polling all of them while also polling for exits. A file never fills, so every child runs to the
end on its own and `wait` reads what it wrote afterwards, in whatever order the caller chooses.

| Member | Signature | Description |
|---|---|---|
| `group` | `group(self) -> int` | The process group the child was started in: its own pid for `Group.New`, the joined group's number for `Join`, and this program's for `Inherit`. |
| `pid` | `pid(self) -> int` | The process id of this child: the number `kill` and a wait by pid name. |
| `wait` | `wait(*self) -> Result[Output, IoError]` | Wait for the child to end, and answer what `capture` would have answered for it. |
| `try_wait` | `try_wait(*self) -> Result[Option[Output], IoError]` | Whether the child has ended, **without waiting for it**: `Ok(None)` while it runs, and once it has ended, what `wait` would have answered -- the same `Output`, its files read and removed. |
| `wait_usage` | `wait_usage(*self) -> Result[(Output, Usage), IoError]` | `wait`, answering beside the `Output` what the child cost: its processor time, its own and that of every descendant it waited for, and the most memory it held (`Usage`) -- the kernel's own peak, not a sample. |
| `try_wait_usage` | `try_wait_usage(*self) -> Result[Option[(Output, Usage)], IoError]` | `try_wait`, answering beside the `Output` what the child cost once it has ended: `Ok(None)` while it runs, then `Some` of what `wait_usage` would have said. |
| `kill` | `kill(*self, signal: int = 15) -> Result[unit, IoError]` | Sends the child the signal numbered `signal` -- 15, the default, asks it to stop, and 9 makes it -- without waiting for it; `wait` then answers `Signalled` with the number, if the signal was what ended it. |

### `Children`

```sysl
enum Children
    Pid(pid: int)
    InGroup(pgid: int)
    Any
```

Which children `wait_change` waits for.

`Pid` is the one child of that number; `InGroup` is any child of this program in process group
`pgid` -- a job, every stage of a pipeline included; `Any` is any child at all.

### `Forked`

```sysl
enum Forked
    InParent(child: &Spawned)
    InChild
```

Which side of a `fork` a program is on.

**Two cases rather than a number**, because the two answers are not the same kind of thing: the
parent is handed a child to wait for, and the child is handed nothing -- POSIX's `0` is a pid that
names no process, and a program that forgot to test for it would wait for, or signal, process group
zero. A `match` with an arm for each side cannot forget either.

### `Group`

```sysl
enum Group
    Inherit
    New
    Join(pgid: int)
```

Which process group a child is started in.

`Inherit`, the default, leaves it in this program's group, so the terminal's keys reach both
alike. `New` makes it the leader of a group of its own, numbered by its process id -- a job. `Join`
puts it in an existing group, `pgid` being that group's number: a later stage of a pipeline joins the
group its first stage leads, so the whole pipeline is one job.

### `Limit`

```sysl
enum Limit
    AtMost(count: u64)
    Unlimited
```

A limit on how many of something there may be: a number, or none. The ordering is the one it
reads as, `Unlimited` being above every `AtMost`.

### `OpenFileLimit`

```sysl
struct OpenFileLimit
    soft: Limit
    hard: Limit
```

How many descriptors the program may have open at once -- files, sockets, pipes and terminals
alike -- as `open_file_limit` answers it.

`soft` is the limit in force: opening one more fails with `Other(24)` (`EMFILE`). `hard` is the
most `soft` may be made, and nothing here changes it.

### `Output`

```sysl
struct Output
    status: Status
    text: string
    err: Option[string]
    bytes: []u8 = []
    err_bytes: Option[[]u8] = None
```

A child's output, and how it ended.

`text` is what the program wrote to its standard output. `err` is what it wrote to its standard
error, and only where the caller asked for it -- by default that stream goes wherever this
program's does, which is what a shell's `$(...)` leaves it doing. A tool asking a program a
question wants its answer without a warning printed into the middle of it, and a warning is still
worth seeing.

**`None` and `Some("")` are different answers and the distinction is the point.** `None` is "this
call did not collect standard error"; `Some("")` is "it was collected and the child wrote
nothing". A `string` alone could not tell a caller which of those it had, so a tool reporting why
a child failed would have had to guess between "it said nothing" and "nobody was listening" --
which is the whole reason this field is an `Option`.

**`bytes` and `err_bytes` are exactly what the child wrote; `text` and `err` are those bytes read
as UTF-8.** A program owes nobody text -- a compressor, `cat` of an image, a tool printing a file
name in Latin-1 -- so where the bytes are not UTF-8, each ill-formed run in them becomes one
U+FFFD in the text, as `sysl.text.from_utf8_lossy` does, and the text is still there to read and
show. A caller that must know takes the bytes: `from_utf8(o.bytes)` refuses what the text
repaired, at the offset where it went wrong. Valid UTF-8 comes back as itself, byte for byte, NUL
bytes included. `err_bytes` is `None` exactly where `err` is.

**`bytes` and `err_bytes` default to empty and `None`**, so an `Output` built by hand from the
three values `status`, `text` and `err` is still an `Output`. Such a value's `bytes` are not read
from its `text`: a program that builds one and also reads `bytes` writes both. Every `Output` that
`capture` and `wait` hand back has all five filled in, and agreeing.

### `Session`

```sysl
enum Session
    Inherit
    New(terminal: File)
```

Which session a child is started in, and so which terminal is its controlling one.

`Inherit`, the default, leaves it in this program's session, on this program's terminal. `New` makes
it the leader of a session of its own whose controlling terminal is `terminal` -- the session's one
process group is the child's, numbered by its pid, and is that terminal's foreground, so the keys
typed into the terminal reach it and a resize sends it `WINCH`. It is what a terminal emulator does
for the shell it hosts, with the secondary side of a pseudo-terminal (`sysl.posix.tty.open_pty`).

**Each standard stream left at `Inherit` is the terminal**, read and written as a login on it
would: a stream given explicitly goes where it says. **Close this program's copy of the terminal
once the child has started** -- as with a pipe's end, the controller side reads end-of-file only
when nobody holds the terminal open any more.

The child leads its own group, so a `spawn` that also asks `group = Join(..)` or `foreground =
true` is refused before anything starts, `Other(22)`; `group = New` says what happens anyway and is
allowed. A terminal that is already another session's is `NotPermitted`.

### `Spawned`

```sysl
struct Spawned
    private[process] id: i32
    private began: i64
    private timeout: int
    private answer: Option[Result[Status, IoError]]
    private pgid: i64
    private released: bool
    private cost: Option[Usage]
```

A child that `spawn` started and that nothing has waited for yet.

**It owns the child and nothing else** -- no file, no buffer -- so `wait` answers a `Status` and
reads nothing. What the child wrote went where its `Stdio` said: a file, a pipe this program reads,
or this program's own stream.

Like `Child`, it is reached only through a `&Spawned`, and **dropping one that was never waited for
ends and reaps the child there and then** -- one that had finished is reaped, and one still running
is asked to stop, made to after a short grace, and reaped -- so a pipeline abandoned halfway leaves
no zombie and no stage running on.

| Member | Signature | Description |
|---|---|---|
| `group` | `group(self) -> int` | The process group the child was started in, as `Child.group` answers it: what a later stage of a pipeline `Join`s, and what `set_foreground_group` hands the terminal to. |
| `pid` | `pid(self) -> int` | The process id of this stage: the number `kill` and a wait by pid name. |
| `wait` | `wait(*self) -> Result[Status, IoError]` | Waits for the child to end and says how it ended, as `run` would have. |
| `try_wait` | `try_wait(*self) -> Result[Option[Status], IoError]` | Whether the child has ended, **without waiting for it** -- what a shell asks of every background job before it prints a prompt. |
| `wait_usage` | `wait_usage(*self) -> Result[(Status, Usage), IoError]` | `wait`, answering beside the `Status` what the child cost: its processor time, its own and that of every descendant it waited for, and the most memory it held (`Usage`). |
| `try_wait_usage` | `try_wait_usage(*self) -> Result[Option[(Status, Usage)], IoError]` | `try_wait`, answering beside the `Status` what the child cost once it has ended: `Ok(None)` while it runs, then `Some` of what `wait_usage` would have said. |
| `kill` | `kill(*self, signal: int = 15) -> Result[unit, IoError]` | Sends the child the signal numbered `signal`, as `Child.kill` does: 15 asks it to stop and 9 makes it, and a child already waited for is not signalled. |
| `detach` | `detach(*self) -> int` | Lets go of the child without ending it: dropping this handle afterwards sends no signal and waits for nothing, so the child outlives it -- a daemon a command line program starts and leaves running. |

### `Status`

```sysl
enum Status
    Exited(code: int)
    Signalled(signal: int)
    TimedOut
```

How a child ended.

Separate cases rather than one number, because they are not the same kind of answer: an exit
status is something the program chose and a signal is something that happened to it. Collapsing
them -- which is what a shell's `$?` does, reporting `128 + n` for a signal -- makes a program
killed by `SIGKILL` indistinguishable from one that deliberately exited 137.

**`TimedOut` is there for the same reason, one step further out.** A child stopped for running
past its timeout *was* killed by a signal, and reporting that would say "something killed it"
about the one case where the caller knows exactly what did and why. The distinction is what lets
a tool say "it took too long" rather than "it crashed", and retry the one and not the other.

**A child ended for a fault is `Signalled`**, with the number POSIX raises for that fault -- 11
for an address it could not touch, 4 for an instruction it could not run -- which is what a POSIX
host reports, and what a kernel answering `sysl.process.sys` itself reports too.

| Member | Signature | Description |
|---|---|---|
| `ok` | `ok(self) -> bool` | Whether this is the answer a caller was hoping for: exited, and exited zero. |

### `Stdio`

```sysl
enum Stdio
    Inherit
    ToFile(file: File)
    ToPath(path: string)
    FromFile(file: File)
    FromPath(path: string)
```

Where one of a child's streams goes, or comes from.

`Inherit` is where this program's own goes, which is what a build or an install whose output a
person is watching wants. `ToFile` is a file this program already has open -- opened with
`sysl.fs.create` to start it afresh or `sysl.fs.append` to add to it, or a pipe's write end -- and
whatever this program had buffered on its way there is handed over first, so the child's output
follows it rather than landing in the middle of it. `ToPath` is a file named by its path, made empty
first, or made if it is not there: a shell's `>`.

**Standard input reads the other two**: `FromFile` is a file this program has open -- opened with
`sysl.fs.open`, or a pipe's read end -- which the child reads from where this program stopped
reading; what this program had read ahead into its buffer and not yet taken is given back to the file
first, and a pipe, which cannot take it back, is refused rather than losing it. `FromPath` is a file
named by its path, opened for reading: a shell's `<`.

**The direction is part of the name, and a stream handed the wrong one is refused** with `Other(22)`
(`EINVAL`) before anything is started -- `ToPath` as an input would empty the file the child was
meant to read, and `FromPath` as an output would open one it cannot write.

**A `ToFile` or `FromFile` file stays open and stays the caller's to close**, the child having a copy
of its own by the time the call returns; a file this module opened for a path is closed again. Both
output streams may be pointed at one file, and then they share it as a shell's `>f 2>&1` does.

`ToPath` and `FromPath` take a path that is text; one that is only bytes is opened first, as
`ToFile(create(path)?)` or `FromFile(open(path)?)`.

### `Usage`

```sysl
struct Usage
    user: Duration
    system: Duration
    peak_resident: u64
```

What a child cost the machine, once it has ended and been reaped -- what `Spawned.wait_usage`
answers beside its `Status`.

`user` is the processor time it spent running its own code and `system` the time the kernel spent
on its behalf. **Both count every descendant the child waited for itself**, as POSIX's `wait4`
counts them: a shell that ran three compilers reports the compilers' time as well as its own. A
descendant it left running, or that ended unwaited-for after it, is not counted -- it was never
the child's to account for. `peak_resident` is the most memory, in bytes, that it -- or the largest
of those descendants -- held in RAM at once.

A target that cannot measure one of the three answers zero for it.

| Member | Signature | Description |
|---|---|---|
| `cpu` | `cpu(self) -> Duration` | All the processor time the child cost: `user` and `system` together. |

### `Var`

```sysl
struct Var[P: PathLike = string]
    name: P
    value: P
```

One environment variable a child is to be started with.

**This is on the call rather than in `sysl.env`, and that module says why**: `setenv` mutates
state a whole process shares and is not safe against a concurrent read, so a program that wants a
child to see something different asks for it here. By default the variables are *added* to what
this program already has rather than replacing it -- a child that lost `PATH` and `HOME` because
its parent wanted to set one thing is a surprise. The caller who genuinely wants a child to see
only what it was given -- an interpreter whose `run` replaces the environment, a test that must
not see its runner's variables -- says so: **`inherit_env = false` hands the child exactly these
variables and nothing else**, an empty list being an empty environment.

Neither way touches this program's own environment: the child's is built for it and handed over
as it starts.

**`PATH` is the one whose effect starts before the child does.** A `PATH` among the variables
decides where the program itself is looked for -- so a caller handing a child a `PATH` meant for
*its* children should name the program by an absolute path. Consistent, and surprising exactly
once. **A replaced environment with no `PATH` in it leaves the child none**, and a bare
program name is then looked for on the system's default search path (`confstr(_CS_PATH)`:
`/usr/bin:/bin:/usr/sbin:/sbin` on macOS, `/bin:/usr/bin` on glibc) -- never on this program's,
since the child was asked to inherit nothing. A program that has no `PATH` itself looks on the same
list. `find_program` answers which file that is, for the same variables.

Both halves are text, or both are bytes: `Var("FILE".bytes, name)` hands over a value no `string`
holds. `Var` written alone is the text one.

## Implementations

### Display for Change

```sysl
impl Display for Change
```

`Ended` shows as its `Status` does; the other two say what happened, `stopped by signal 19`.

### Display for Child

```sysl
impl Display for Child
```

A child shows as its process id, `Child(pid 4242)`: the paths and the answer it keeps are its own
bookkeeping until it is waited for.

### Display for Limit

```sysl
impl Display for Limit
```

The number, or `unlimited`, as a shell's `ulimit` prints it.

### Display for Spawned

```sysl
impl Display for Spawned
```

A spawned process shows as its id, `Spawned(pid 4242)`, as a `Child` does.

### Display for Status

```sysl
impl Display for Status
```

### Drop for Child

```sysl
impl Drop for Child
```

### Drop for Spawned

```sysl
impl Drop for Spawned
```

### Eq for Change

```sysl
impl Eq for Change
```

### Eq for Status

```sysl
impl Eq for Status
```
