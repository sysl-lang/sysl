---
title: The process module
summary: "`sysl.process` — starting another program and waiting for it: `run`, `capture`, `start` and `Child`, `spawn` and `pipe` for a pipeline, `Status`, how long a child may take, `exec` to become another program, why there is no shell or `fork` anywhere in it, and which user the program runs as."
weight: 74
---

**Every declaration in `sysl.process`, with its signature:** [the generated API page](/api/sysl-process/#index). This page is the argument — what the module is for, and how its pieces fit; that one is the list.

`sysl.process` starts another program and waits for what it does. Two functions: `run`, which lets
the child share this program's streams, and `capture`, which collects what it wrote — and a third,
`start`, for when the waiting should come [later](#starting-now-waiting-later) — and `spawn` and
`pipe`, which are what a [pipeline](#a-pipeline) is built from.

**An iPhone or iPad starts no programs.** iOS lets no app start one, become one or copy itself, so on a
device every call here that would fails with *not supported on this target*, without trying. In the
simulator, whose processes are the Mac's, they work — so a test that starts a program and passes there
says nothing about a device.

```sysl
import sysl.process.{run, capture}
import sysl.text.Search

// `true` and `false` are on every hosted system and do exactly what their names say.
println(run("true").unwrap())
println(run("false").unwrap())

val out = capture("echo", ["hello from a child"]).unwrap()

println(out.text.trim())
println(out.status.ok())
```

```output
exited
exited 1
hello from a child
true
```

It requires `posix`. On a hosted target the whole of the mechanism is `posix_spawn`, or `fork` and
`execve`, and neither exists outside POSIX: a hosted target that is not POSIX has no way to start a
program. WASI preview1 is the case that made that visible, having files and a clock and no way to
spawn at all. **A target with no C library can still start one, if the program says how** —
a kernel with its own process calls answers the module's hooks itself,
[below](#on-a-target-with-no-c-library). The module also says
[which file a name means](#which-file-a-name-means) and
[which user the program is](#who-the-program-is).

## A program that fails is not a failure

**`Err` is for a child that could not be *started*.** A program that ran and exited non-zero is
`Ok`, carrying a `Status` that says so — it did start, and its exit status is an answer rather than
a failure of the call.

```sysl
import sysl.process.run

run("sysl-no-such-program") match
    Ok(s) -> println("it ran, and", s)
    Err(e) -> println("it did not start:", e)

run("false") match
    Ok(s) -> println("it ran, and", s)
    Err(e) -> println("it did not start:", e)
```

```output
it did not start: no such file or directory
it ran, and exited 1
```

The error half is [`sysl.fs`](/library/fs/)'s `IoError`, so a missing program is `NotFound` and one
that is not executable is `PermissionDenied` — the same cases, from the same numbers.

**Telling those two apart is not free, and most languages do not.** A child that cannot exec has no
way to return, so the conventional answer is to exit `127` — which is indistinguishable from a
program that ran and chose to exit `127`. This module's child reports the failure through a
close-on-exec pipe instead, so `NotFound` means what it says.

## Nothing goes through a shell

The arguments are a list rather than one string, and the list is handed to the program exactly as
written. There is no quoting to get right because there is nothing to quote for.

```sysl
import sysl.process.capture
import sysl.text.Search

// Under a shell this would be three words and a second command. It is one argument.
val out = capture("echo", ["one; two", "three four"]).unwrap()

println(out.text.trim())
```

```output
one; two three four
```

A filename with a space in it is one argument, and one with a `;` in it is not a second command.

### An argument that is not text

What a child is handed is bytes, and a file name on Linux may be bytes no `string` holds. **The program,
the arguments, the directory and the variables are each text or bytes**, as [a path](/library/fs/#a-path-is-text-or-it-is-bytes)
is, so a name `entry_bytes` listed goes to a child as it is:

```sysl
import sysl.process.{capture, Var}

// `a`, a byte no UTF-8 holds, `b`.
val name: []u8 = [97, 255, 98]

// One list holds one type, so the text beside a byte name gives its bytes.
val out = capture("printf", ["%s".bytes, name]).unwrap()

println(out.bytes == name, out.text == "a\u{FFFD}b")

// The variables are a list of their own: these are bytes, and the argument beside them is text.
val shown = capture("printenv", ["SYSL_DOCS_FILE"], env = [Var("SYSL_DOCS_FILE".bytes, name)]).unwrap()

println(shown.bytes[0..<3] == name)
```

```output
true true
true
```

`Var` holds two texts or two byte strings; written alone it is the text one. A child written in sysl
reads such a variable with [`get("SYSL_DOCS_FILE".bytes)`](/library/env/#unset-empty-and-not-text-are-three-different-answers).
Its arguments are what its `main` asks for: `main(args: [][]u8)` is given their bytes, and
`main(args: []string)` is given text and [stops](/library/args/#what-the-conversion-actually-does) at an
argument that is not.

**A zero byte in any of them is refused**, `Other(22)`, before anything is started, as one in a path is. A
child reads each up to its first zero byte, so it would be told something this program never said:

```sysl
import sysl.process.{run, Var}

println(run("true", ["report\0.txt"]).is_err())
println(run("true", env = [Var("NAME", "a\0b")]).is_err())
```

```output
true
true
```

## How a child ended

`Status` keeps its cases apart, because they are not the same kind of answer: an exit status is
something the program chose, a signal is something that happened to it, and `TimedOut` is this
program deciding it had waited long enough.

```sysl
import sysl.process.Status

println(Status.Exited(0))
println(Status.Exited(2))
println(Status.Signalled(9))
println(Status.TimedOut)

println(Status.Exited(0).ok())
println(Status.Exited(137) == Status.Signalled(9))
println(Status.TimedOut == Status.Signalled(9))
```

```output
exited
exited 2
killed by signal 9
timed out
true
false
false
```

**A shell folds the first two together as `128 + n`**, which makes a program killed by `SIGKILL`
indistinguishable from one that deliberately exited `137`. The fifth line is that distinction.

**And the last line is the same argument once more.** A child stopped for running past its deadline
really was killed by a signal, so reporting `Signalled` would be true and useless: the caller set
the bound and knows what stopped it, and what it wants to say is "it took too long" rather than "it
crashed" — one of those is worth retrying and the other is not.

**A child ended for a fault is `Signalled`**, with the number POSIX raises for that fault — 11
(`SIGSEGV`) for an address it could not touch, 4 (`SIGILL`) for an instruction it could not run.
That is what a POSIX host reports, and what a kernel answering the hooks itself is asked to report
too, so `Signalled(11)` means the same thing on both.

**A started child can be sent a signal of your own choosing**: `Child.kill(signal)`, 15 by default,
which asks it to stop, and 9 to make it. Its `wait` then says the signal ended it:

```sysl
import sysl.process.start

val c = start("sleep", ["5"]).unwrap()

c.kill(9).unwrap()
println(c.wait().unwrap().status)
```

```output
killed by signal 9
```

A child already waited for is not signalled — the kernel forgot it at the wait, and its pid may by
then be somebody else's — and `kill` answers `Ok` without doing anything.

## Where it starts, and what it can see

Both calls take a directory and a list of variables. The directory is where the child starts —
**this program does not move** — and an empty one means wherever it already is.

```sysl
import sysl.process.{capture, Var}
import sysl.text.Search

val out = capture("printenv", ["GREETING"], "", [Var("GREETING", "hello")]).unwrap()

println(out.text.trim())
```

```output
hello
```

The variables are **added** to what this program has rather than replacing it, so the child keeps its
`PATH` and its `HOME`. The child's environment is built for it and handed over as it starts, and this
program's own environment is untouched — which is why [`sysl.env`](/library/env/) has no `set` and
does not want one.

**`PATH` is the one whose effect starts before the child does.** Because the variables are in place
before the program is looked up, setting it decides *where the program is looked for*. A caller
handing a child a `PATH` meant for its own children should name the program by an absolute path.

**`inherit_env = false` makes the list the child's whole environment** — nothing of this program's
comes with it, and an empty list is an empty environment. It is what an interpreter's `run` wants, or
a test that must not see the variables of whatever started it. `run`, `capture` and `start` all take
it, as their last parameter:

```sysl
import sysl.process.{capture, Var}
import sysl.text.Search

val out = capture("/usr/bin/env", env = [Var("GREETING", "hello")], inherit_env = false).unwrap()

println(out.text.trim())
```

```output
GREETING=hello
```

A replaced environment with a `PATH` in it is searched as above. **One without a `PATH` leaves the
child none**, and a bare program name is then looked for on the system's default search path
(`confstr(_CS_PATH)` — `/usr/bin:/bin:/usr/sbin:/sbin` on macOS, `/bin:/usr/bin` with glibc). It is
never this program's `PATH`: the child was asked to inherit nothing, and where its program is found is
part of that. A program that was itself started with no `PATH` looks on the same list.

## Which file a name means

**`find_program` answers the path of the file that starting a program runs**, or `None` where nothing
would start. It is the search every call here makes, not a copy of it, so what it answers is what
`run` and `exec` run:

```sysl
import sysl.process.find_program

println(find_program("/bin/sh"))
println(find_program("sysl-no-such-program"))
```

```output
Some(/bin/sh)
None
```

A name holding a `/` is that path as it stands. Any other is looked for in each directory of the
`PATH`, in order, and the first file that can be run is the one:

- **a directory, or a file this program may not run, is passed over**, so a directory called `tool`
  early on the `PATH` does not hide the program `tool` after it. Where nothing else has the name, a
  start is refused with `PermissionDenied` rather than `NotFound`, which says that something is there;
- **an empty entry is the current directory**, and the path is then `./tool`;
- **the path is answered as it was found**: relative where the entry is relative, and a symbolic link
  as itself rather than as what it points at.

`find_program` takes the `dir`, `env` and `inherit_env` the start will be given, and looks where that
child's program would be looked for. **A child is in its directory before it runs anything**, so a
relative name and a relative entry are from `dir`:

```sysl
import sysl.fs.{make_dir_all, make_temp_dir, remove_dir_all, set_permissions, write_text}
import sysl.process.{Var, capture, find_program}

val root = make_temp_dir("find-").unwrap()

make_dir_all(s"$root/early/tool").unwrap()
make_dir_all(s"$root/late").unwrap()
write_text(s"$root/late/tool", "#!/bin/sh\necho started as $0\n").unwrap()
set_permissions(s"$root/late/tool", 0o755).unwrap()

val env = [Var("PATH", "early:late")]

println(find_program("tool", root, env))
prints(capture("tool", dir = root, env = env).unwrap().text)
remove_dir_all(root).unwrap()
```

```output
Some(late/tool)
started as late/tool
```

The name may be bytes, and the path is then bytes. An entry that is not UTF-8 hides no other; a program
found in such a directory has a path no `string` holds, so a text name answers `None` for it and
`find_program("tool".bytes)` answers the path.

**It is for saying which program, not for checking first.** A file may come or go between the question
and the start, so a program about to start one starts it and reads the error.

## Capture goes through a file, not a pipe

Deliberate, and worth knowing rather than hiding: a pipe has a buffer, and a parent that waits for a
child while the child waits for the parent to drain that buffer is a deadlock that only appears once
the output gets long enough. Nothing here can deadlock, and the file is removed before `capture`
returns.

**Standard error is left alone unless it is asked for.** By default it goes wherever this program's
does, which is what a shell's `$(...)` leaves it doing — a tool asking a program a question wants the
answer without a warning mixed into the middle of it, and the warning is still worth seeing.

## Sending a child's output to a file

`run` takes `stdout` and `stderr`, each a `Stdio`: `Inherit` — the default, this program's own
stream — or a file. `ToPath` names one by its path and starts it empty, a shell's `>`; `ToFile`
hands over a file this program already has open, opened with `create` to start it afresh or `append`
to add to it, and stays this program's to close.

A program, and the `dir` it starts in, may each be a `string` or
[a path's bytes](/library/fs/#a-path-is-text-or-it-is-bytes), as
[the arguments and the variables](#an-argument-that-is-not-text) may. `ToPath` and `FromPath` hold a
`string`; a path that is only bytes is opened first, `ToFile(create(path)?)`.

```sysl
import sysl.fs.{append, read_text, remove_file}
import sysl.process.{Stdio, run}
import sysl.text.Search

val listing = "process-page-listing.txt"

run("echo", ["first"], stdout = Stdio.ToPath(listing)).unwrap()

// Both streams onto one open file, as a shell's `>> f 2>&1`.
var log = append(listing).unwrap()

log.write("between\n".bytes)
run("sh", ["-c", "echo second; echo third >&2"], stdout = Stdio.ToFile(log),
    stderr = Stdio.ToFile(log)).unwrap()
log.close().unwrap()

println(read_text(listing).unwrap().trim())
remove_file(listing)
```

```output
first
between
second
third
```

**What this program wrote to a `ToFile` file and had not yet handed over is handed over first**, so
the child's output follows it rather than landing in the middle of it — `between` above was still in
the file's buffer when `sh` started. A path that cannot be opened is an error before anything is
started, and nothing is run.

## A child's standard input

`run`, `capture` and `start` take a `stdin` too, the same `Stdio` read the other way: `FromPath` opens
a file for the child to read, a shell's `<`, and `FromFile` hands over a file this program has open —
the child reading on from where this program stopped, what this program's buffer had read ahead being
given back to the file first.

```sysl
import sysl.fs.{open, remove_file, write_text}
import sysl.io.Reader
import sysl.process.{Stdio, capture}
import sysl.text.Search

val names = "process-page-names.txt"

write_text(names, "pear\napple\nfig\n").unwrap()

// `sort < names`.
println(capture("sort", stdin = Stdio.FromPath(names)).unwrap().text.trim())

// The first line read here, the rest by `wc`.
var f = open(names).unwrap()
var first: [5]u8 = [0; 5]

f.read(first[..])
println(capture("wc", ["-l"], stdin = Stdio.FromFile(f)).unwrap().text.trim())
f.close().unwrap()
remove_file(names)
```

```output
apple
fig
pear
2
```

**The direction is part of each name**, and a stream handed the wrong one is refused with
`Other(22)` (`EINVAL`) before anything is opened or started: `ToPath` as an input would empty the very
file the child was meant to read, and `FromPath` as an output would open one it cannot write.

## Starting now, waiting later

`start` is `capture` with the wait taken out. It takes the same arguments meaning the same things, and
answers a `Child`; the child's `wait` answers exactly what `capture` would have — the same `Output`, the
same `TimedOut`. `capture` is in fact written as `start` followed by `wait`, so the two cannot come to
disagree.

The room in the middle is the point. Start several, then collect them in whatever order suits you, and
they run at the same time:

```sysl
import sysl.process.start

val slow = start("sh", ["-c", "sleep 0.2; echo slow"]).unwrap()
val fast = start("sh", ["-c", "echo fast; echo why >&2; exit 3"], stderr = true).unwrap()

val f = fast.wait().unwrap()
val s = slow.wait().unwrap()

println(f.text)
println(f.status)
println(f.err)
println(s.text)
```

```output
fast

exited 3
Some(why
)
slow

```

**A program that is not there fails at the start**, not at the wait — there is no child to hand back:

```sysl
import sysl.process.start

println(start("no-such-program-anywhere").is_err())
```

```output
true
```

**Several at once is where capturing through a file earns its keep.** With pipes, a child that writes
more than a pipe holds stops until somebody reads — and a parent waiting for a *different* child is not
reading. Through files nothing fills: every child runs to its end on its own, and `wait` reads what it
wrote afterwards. A megabyte on each stream from one child, collected after two others, is one of the
module's own tests.

**`timeout` is measured from `start`, and kept by `wait`.** A child that outstays it while somebody is
waiting is stopped and reported as `TimedOut`; one that finished before anybody came to wait for it is
reported as it finished — it did not outstay anything, its parent was busy.

**Waiting twice answers the first answer again**, since by then the kernel has forgotten the child.

**A `Child` owns its child.** It is a `&Child`, and when the last reference goes, a child that was never
waited for is ended — asked to stop, made to after a short grace, the same two steps a timeout takes —
and reaped, so no zombie is left in the process table; one that had already finished is only reaped.
Ending it rather than letting it run on is not severity for its own sake: its output files are removed
at the same moment, so it would be writing into files nobody can open. A program that wants a child's
work should wait for it.

## Reading why a child failed

A child that exits non-zero has usually said why, on the stream `capture` lets through to the
terminal — where a person may not be looking and a program cannot read it at all. `stderr = true`
collects it into `Output.err`, and takes it off the terminal.

```sysl
import sysl.process.capture
import sysl.text.Search

val quiet = capture("sh", ["-c", "echo why >&2; exit 3"]).unwrap()

println(quiet.status, quiet.err.is_none())

val loud = capture("sh", ["-c", "echo why >&2; exit 3"], "", [], true).unwrap()

println(loud.status, loud.err.unwrap().trim(), loud.text == "")
```

```output
exited 3 true
exited 3 why true
```

**`err` is an `Option[string]` and the two empty answers are different.** `None` is "this call did
not collect standard error"; `Some("")` is "it was collected and the child wrote nothing". A bare
string could say only the second, so a tool reporting a failure would have had to guess which it
had.

```sysl
import sysl.process.capture

val asked = capture("true", [], "", [], true).unwrap()

println(asked.err.is_some(), asked.err.unwrap() == "")
println(capture("true").unwrap().err.is_none())
```

```output
true true
true
```

The second stream goes through a second file, on the same mechanism and for the same reason: two
pipes is where the deadlock above gets *easier* to reach, and two files cannot deadlock at all.

## Output that is not text

A program owes nobody UTF-8 — a compressor, `cat` of an image, a tool printing a name in Latin-1. So
`Output` carries what the child wrote twice: **`bytes` (and `err_bytes`) exactly as written**, and
`text` (and `err`) read from them as UTF-8, with each ill-formed run in them made one U+FFFD as
`sysl.text.from_utf8_lossy` does. Valid UTF-8 comes back as itself, NUL bytes included. A caller that
must know whether the output was text asks the bytes, and `from_utf8` says where it stopped being.

```sysl
import sysl.process.capture
import sysl.text.from_utf8

val o = capture("printf", ["a\\377b"]).unwrap()

println(o.bytes.len, o.bytes[1], o.text == "a\u{FFFD}b")
println(from_utf8(o.bytes).unwrap_err().offset)
```

```output
3 255 true
1
```

**An `Output` built by hand may leave the byte fields out**: `bytes` defaults to empty and `err_bytes`
to `None`, so `Output(status, text, err)` is a whole value. Its `bytes` are not read from its `text`; a
program that builds one and reads `bytes` writes both. What `capture` and `wait` return has all five
filled in.

```sysl
import sysl.process.{Output, Status}

val o = Output(Status.Exited(0), "hi", None)
var raw = [u8(104), 105]
val p = Output(Status.Exited(0), "hi", None, raw[0..<2])

println(o.text, o.bytes.len, o.err_bytes.is_none())
println(p.bytes.len)
```

```output
hi 0 true
2
```

**A capture file that cannot be read is an error, never an empty `text`**: an empty string would say
the child wrote nothing when nobody knows what it wrote.

## A child that never ends

"Runs a program and waits for it" says nothing about a program that does not finish, and a caller
with no bound has no move left: a child stuck on a socket nobody answers, or on a prompt nobody is
there to type at, holds its parent for as long as the machine is up. **Both calls take a `timeout`
in milliseconds**, last, and zero — the default — means no bound at all.

```sysl
import sysl.process.{run, capture}
import sysl.text.Search

// A second of sleep, allowed a fifth of one.
val s = run("sleep", ["1"], "", [], 200).unwrap()

println(s, s.ok())

// What a child wrote before it was stopped still comes back.
val out = capture("sh", ["-c", "echo half; exec sleep 5"], "", [], false, 300).unwrap()

println(out.status, out.text.trim())
```

```output
timed out false
timed out half
```

**A child that outstays its timeout is asked to stop and then made to**: `SIGTERM` first, so a
program that tidies up on the way out gets to, then `SIGKILL` a fifth of a second later if it is
still there. The grace is deliberately short — the child has already had the whole of its timeout,
and one that ignores the first signal is not going to honour a longer wait for the second.

**The signal goes to the child and to nothing else.** Putting it in a process group of its own
would take it out of the terminal's foreground group, and then a person's own interrupt would stop
reaching it — so a child that forked children of its own leaves them behind. That is one more
reason to run the program rather than a shell that runs it, which is what this module does anyway;
the example above says `exec` for exactly that reason.

A timeout costs nothing to have and is worth setting wherever the child is something other than a
program you wrote: `run` and `capture` with no bound are the right calls for a build you are
watching, and the wrong ones for a tool that has hung on somebody's machine once already.

## A pipeline

`a | b` is two children started before either is waited for, with a pipe between them. `pipe()` makes
one — the end its bytes are read from, then the end they are written into, both ordinary `File`s — and
`spawn` starts a program with each of its three streams wherever its `Stdio` says, neither waiting nor
collecting: it answers a `Spawned`, whose `wait` answers a `Status` and reads no file. Here is `echo hi
| tr a-z A-Z`, with `tr`'s output read back through a second pipe:

```sysl
import sysl.io.read_all_text
import sysl.process.{Stdio, pipe, spawn}

val (r1, w1) = pipe().unwrap()
val (r2, w2) = pipe().unwrap()

val echo = spawn("echo", ["hi"], stdout = Stdio.ToFile(w1)).unwrap()
var a = w1

a.close().unwrap()

val tr = spawn("tr", ["a-z", "A-Z"], stdin = Stdio.FromFile(r1), stdout = Stdio.ToFile(w2)).unwrap()

for f in [r1, w2]
    var g = f

    g.close().unwrap()

var back = r2

println(read_all_text(&back).unwrap())
println(echo.wait().unwrap())
println(tr.wait().unwrap())
```

```output
HI

exited
exited
```

**Who closes what is the whole of making a pipeline end.** A file handed to `spawn` as `ToFile` or
`FromFile` stays open and stays this program's, the child having a copy of its own by the time `spawn`
returns; a file `spawn` opened for a path it closes itself. For a pipe, closing this program's copy is
not tidiness: a reader sees the end of its input only when no write end is open anywhere, so the write
end is closed as soon as the stage writing into it has started — above, `tr` would otherwise wait for
ever on an `echo` long finished, because *this* program could still write. A writer whose reader has
gone is told so (`SIGPIPE`, which `wait` reports as `Signalled(13)`) only once every read end is
closed, so the read end goes as soon as its stage has started too.

**A pipe's ends are never inherited by accident.** Each is made to close when a program is started,
and reaches a child only as the stream it was handed as — so `tr` above holds no copy of its own write
end, which would be a writer it waits for and never hears from. **The same holds for every descriptor sysl opens** — files, sockets, accepted connections and the temporary files a capture uses are close-on-exec, so a child holds only the three streams it was given; on macOS a program is also started with every other descriptor closed, which covers those a linked C library opened.

Like a `Child`, a `Spawned` dropped without being waited for is ended and reaped there and then, so a
pipeline abandoned halfway leaves no stage running and no zombie; `spawn` takes `dir`, `env`,
`timeout` and `inherit_env` meaning what they mean for `run`, the `timeout` kept by `wait`.

**`detach` lets a child outlive its handle.** `s.detach()` answers the child's pid, and dropping `s`
afterwards signals and waits for nothing, so a daemon a command line program starts keeps running.
Reaping is then the caller's business: a detached child that ends while the program lives is a
zombie until someone waits for it by its pid, and init adopts it once the program has exited.

**`wait_pid` and `try_wait_pid` wait by pid, holding no `Spawned`.** `wait_pid(pid: int) ->
Result[Status, IoError]` (`@blocks`) is `Spawned.wait` for a child that was `detach`ed or started by an
earlier image of this program (a daemon that `exec`s its new binary keeps its pid, and the new image
reaps its running jobs this way), and `try_wait_pid(pid: int) -> Result[Option[Status], IoError]` is
`try_wait`: `None` while the child runs. The `Status` is the one `Spawned.wait` answers, there is no
`timeout`, and the child is reaped, so a second wait on the same pid is an error. A pid that is not this
program's child -- or was already reaped -- is `Other(10)` (`ECHILD`); a pid of zero or less is
`Other(22)`, since waitpid's process-group meanings are not offered.

## Who the program is

**`user()` and `group()` answer the ids the program acts as**, as `u32`s — the type
[`sysl.fs`'s `Meta.owner` and `Meta.group`](/library/fs/#who-owns-it) already have, so whether a file
is the program's own is one comparison:

```sysl
import sysl.fs.{write_text, metadata, remove_file}
import sysl.process.{pid, user, group, real_user, real_group}

val path = s"/tmp/sysl-process-doc-id-${pid()}.txt"

write_text(path, "mine").unwrap()

println(metadata(path).unwrap().owner == user())
println(user() == real_user(), group() == real_group())

remove_file(path).unwrap()
```

```output
true
true true
```

**They are the *effective* ids** — the ones a filesystem checks a permission against and makes a new
file's owner, which is what a program asking "who am I" is asking. `real_user()` and `real_group()`
are who *started* it, and differ only in a program that changed who it acts as: one installed
set-user-ID, or one that called `set_user`. A target that keeps one user per process answers the same
number for both, and **a target with no users at all answers 0 for every one** — its filesystem
leaves `Meta.owner` zero for the same reason, so `Meta.owner == user()` still says yes.

`set_user(id)` and `set_group(id)` are POSIX's `setuid` and `setgid`, and **privileged**: a program
acting as user 0 becomes `id` for good — real, effective and saved together, so the privilege is given
up rather than set aside — and any other may only move between the ids it already has. Anything else
is `NotPermitted`. **A program giving up root calls `set_group` first**: once it is no longer user 0 it
may not change its group either.

```
import sysl.process.{set_group, set_user}

set_group(100)?
set_user(1000)?
```

**`user_name(id)` is the name the system's user database gives an id** (POSIX's `getpwuid_r`):

```sysl
import sysl.fs.IoError
import sysl.process.{user, user_name}

println(user_name(0).unwrap())
println(user_name(user()).unwrap().len > 0)
println(user_name(4_000_000_001).unwrap_err() == IoError.NotFound)
```

```output
root
true
true
```

An id with no entry is `NotFound`, and a name that is not valid UTF-8 is `InvalidUtf8`.
**`group_name(id)` is the same over the group database** (`getgrgid_r`), and **`user_id(name)` and
`group_id(name)` are the two the other way** (`getpwnam_r`, `getgrnam_r`), answering a `u32` — so
`user_id(user_name(user())?)` is `user()`. A name is handed to the database exactly as given, with
nothing trimmed or folded, and whether case matters is the database's own: macOS's matches `"ROOT"`
too, Linux's files do not. A name with no entry is `NotFound`, as is one holding a zero byte, which no entry's name can. Every
lookup is the re-entrant `_r` form, so two threads may look up at once, and a group with more members
than a first guess holds is still answered.

```sysl
import sysl.fs.IoError
import sysl.process.{group, group_id, group_name, user, user_id, user_name}

println(user_id("root").unwrap())
println(user_id(user_name(user()).unwrap()).unwrap() == user())
println(group_id(group_name(group()).unwrap()).unwrap() == group())
println(group_id(group_name(0).unwrap()).unwrap())
println(user_id("no-such-user-here").unwrap_err() == IoError.NotFound)
println(group_name(4_000_000_001).unwrap_err() == IoError.NotFound)
```

```output
0
true
true
0
true
true
```

**`user_account(id)` is the user's whole entry** (`getpwuid_r`): an `Account` holding the login
`name`, the `id`, the primary `group`, the `home` directory and the login `shell`.
`user_account(name)` looks the user up by name (`getpwnam_r`), so two names sharing an id are each
answered with their own entry.

```sysl
import sysl.fs.IoError
import sysl.process.{user, user_account}

val root = user_account(0).unwrap()

println(root.name, root.id, root.group)
println(root.shell.len > 0)

val me = user_account(user()).unwrap()

println(user_account(me.name).unwrap().home == me.home)
println(user_account[[]u8](user()).unwrap().home.len == me.home.len)
println(user_account("no-such-user-here").err() == Some(IoError.NotFound))
```

```output
root 0 0
true
true
true
true
```

**`home` and `shell` are paths**: a `string`, or the bytes under `user_account[[]u8]`
([a path is text or bytes](/library/fs/)). **An entry whose shell field is empty answers `/bin/sh`**,
which is what the empty field means to POSIX's `login`; an account that may not log in names a shell
that refuses (`/usr/bin/false`, `nologin`), and that is answered as it stands. `home` is what the
entry says, which need not exist. These are the database's answers, and the environment's `HOME` and
`SHELL` may say otherwise. The errors are `user_name`'s: an id or name with no entry is `NotFound`,
and a name, or a path asked for as a `string`, that is not UTF-8 is `InvalidUtf8`. A program in the iOS
simulator runs as the Mac's user, whom the simulator's database does not have, so `user_name(user())` and
`user_account(user())` are `NotFound` there.

## How much memory

**`total_memory()` is the physical memory the machine has, in bytes** (macOS's and iOS's `hw.memsize`,
Linux's `sysinfo` total), and **`resident_bytes(pid)` is the memory a process has in RAM now** (macOS's
`proc_pidinfo` task info, Linux's `/proc/<pid>/statm`). Both answer a `u64` in a `Result`;
`resident_bytes(child.pid())` is a child's and `resident_bytes(int(pid()))` the program's own. iOS
answers the program's own alone, and any other `pid` with *not supported on this target*:

```sysl
import sysl.process.{pid, resident_bytes, total_memory}

val own = resident_bytes(int(pid())).unwrap()

println(own > 0, total_memory().unwrap() >= own)
println(resident_bytes(0).is_err())
```

```output
true true
true
```

**`available_memory()` is what the machine can hand out now without swapping** (Linux: `MemAvailable`
from `/proc/meminfo`, or `MemFree + Buffers + Cached` before kernel 3.14). It is a moment's answer, so
it moves as other programs allocate, and it is never more than `total_memory()`.

On macOS and iOS it is the free pages, the file cache and the purgeable pages. Memory that programs
hold, idle or not, is not counted. The system may choose to compress programs' idle memory to supply what is asked
for, rather than drop file cache. An answer may be up to a second old.

A program that starts one job per gigabyte asks it before each start:

```sysl
import sysl.process.{available_memory, total_memory}

val free = available_memory().unwrap()

println(free > 0, free <= total_memory().unwrap())
```

```output
true true
```

`resident_bytes` fails with `NotFound` for a process that is not there (a reaped child, a pid nothing
has), with `NotPermitted` for one the program may not look at, and for a pid of zero or less. A target with no way to ask fails with
`UNSUPPORTED`'s error.

## How many files may be open

A system limits how many descriptors a program may have open at once — files, sockets, pipes and
terminals together — and the limit a program starts with is a low one: a macOS shell commonly hands
it 256, a Linux one 1024. A server holds a descriptor for every connection, so its first line is
**`raise_open_file_limit()`, which raises the limit as far as the system allows and answers the limit
now in force**:

```sysl
import sysl.process.{open_file_limit, raise_open_file_limit}

val now = raise_open_file_limit().unwrap()
val limit = open_file_limit().unwrap()

println(limit.soft == now, now == limit.hard)
```

```output
true true
```

`open_file_limit()` answers both halves: `soft`, the limit in force, past which the next `open` fails
with `Other(24)` (`EMFILE`), and `hard`, the most `soft` may be made. Each is a `Limit`, `AtMost(n)` or
`Unlimited`, which compare as they read and print as the number or `unlimited`. Nothing here changes
the hard limit. A raise takes a number too, never lowers the limit, and stops at the hard one:

```sysl
import sysl.process.{AtMost, raise_open_file_limit, set_open_file_limit}

set_open_file_limit(AtMost(256)).unwrap()

println(raise_open_file_limit(AtMost(1000)).unwrap())
println(raise_open_file_limit(AtMost(500)).unwrap())
```

```output
1000
1000
```

**On macOS both halves stop at `kern.maxfilesperproc`.** `setrlimit` there takes any number up to a
hard limit that is usually none at all, and `open` fails at `kern.maxfilesperproc` whatever it was
told, so a limit is answered as what the program will really get — which can be less than `ulimit -n`
prints.

**A raised limit is this program's own, and a limit that was set is its children's too.** The low
limit is there for programs that call `select`, which has room for 1024 descriptors, and for those
that close every descriptor they might have one by one; under a server's limit the first can break
and the second crawl. So `run`, `capture`, `start`, `spawn` and `exec` hand on the limit from before
the first raise, while `set_open_file_limit` chooses one for this program and everything it starts:

```sysl
import sysl.process.{AtMost, capture, raise_open_file_limit, set_open_file_limit}

child_limit() -> string = capture("sh", ["-c", "ulimit -n"]).unwrap().text.trim()

set_open_file_limit(AtMost(256)).unwrap()
raise_open_file_limit(AtMost(1000)).unwrap()
println(child_limit())

set_open_file_limit(AtMost(1000)).unwrap()
println(child_limit())
```

```output
256
1000
```

`fork` copies this program, raised limit included. **From the first raise a child is started with
`fork` and `exec` rather than `posix_spawn`**, which has no way to give a child a limit; that takes
longer the more memory this program holds, so a very large program that starts many children may
prefer to set the limit. `set_open_file_limit` fails with `Other(22)` (`EINVAL`) above the hard limit,
and all three fail with `UNSUPPORTED`'s error on a target with no such limit.

## What a child cost

**`Spawned.wait_usage()` is `wait` answering, beside the `Status`, what the child cost**: a `Usage`
holding `user` and `system`, the processor time it spent in its own code and in the kernel's on its
behalf, as `sysl.time.Duration`s, and `peak_resident`, the most memory it held at once, in bytes.
`cpu()` is the two times together. **Both times count every descendant the child waited for
itself**, as POSIX's `wait4` counts them, so a shell's cost includes the programs it ran:

```sysl
import sysl.process.{Status, spawn}
import sysl.time.whole_millis

val s = spawn("sh", ["-c", "yes > /dev/null & p=$!; sleep 0.2; kill $p; wait"]).unwrap()
val (status, cost) = s.wait_usage().unwrap()

println(status)
println(whole_millis(cost.cpu()) > 50, cost.peak_resident > 0)

val (slept, idle) = spawn("sleep", ["0.1"]).unwrap().wait_usage().unwrap()

println(slept, whole_millis(idle.cpu()) < 50)
```

```output
exited
true true
exited true
```

A descendant the child left running, or one that ended without being waited for, is not counted —
it was never the child's to account for. **`try_wait_usage()` is `try_wait` the same way**: `Ok(None)`
while the child runs, then `Some((status, cost))`.

**It is one wait, not two**: `wait`, `try_wait` and the two that answer a cost all reap through the
same `wait4`, keep `timeout` as `wait` keeps it (a child stopped at its deadline is `TimedOut`, with
what it had cost by then), and answer the first answer again when asked again. What a plain `wait`
reaped it did not keep the cost of, so `wait_usage` on that child fails with `Other(10)` (`ECHILD`):

```sysl
import sysl.fs.IoError
import sysl.process.spawn

val s = spawn("true").unwrap()

println(s.wait().unwrap())
println(s.wait_usage().unwrap_err() == IoError.Other(10))
```

```output
exited
true
```

**`Child` has both forms too**, answering an `Output` where `Spawned` answers a `Status`: a program
that `start`s several children and wants each one's true peak memory -- the kernel's, not a sample
taken while polling -- asks `wait_usage()` or `try_wait_usage()` of each. The files are read and
removed as `wait` reads and removes them, and the same rules hold: one reap, the first answer
again, and `Other(10)` for a child a plain `wait` already reaped.

```sysl
import sysl.process.start

val c = start("sh", ["-c", "echo built"]).unwrap()
val (out, cost) = c.wait_usage().unwrap()

println(out.status)
print(out.text)
println(cost.peak_resident > 0)
println(c.wait_usage().unwrap().0.text == out.text)
```

```output
exited
built
true
true
```

## Who is in a group, and whose child a process is

**`group_members(pgid)` lists the live processes in a process group, and `children(pid)` the live
processes whose parent is `pid`**, each as a `Buf[int]` of pids in a `Result` (macOS's `proc_listpids`,
Linux's `/proc/<n>/stat`). iOS lists processes for no program, and both fail there with *not supported
on this target*. `children(int(pid()))` is this program's own children and not their children.
A child started with the default `Group.Inherit` is in this program's group, so it is listed in
`group_members(process_group())`; one started with `Group.New` leads a group of its own, numbered by its
pid, and a `Group.Join` child is listed in the group it joined:

```sysl
import sysl.process.{Group, children, group_members, pid, spawn, wait_pid}
import sysl.slices.contains

val job = spawn("sleep", ["5"], group = Group.New).unwrap()
val id = job.pid()

println(contains(children(int(pid())).unwrap().view(), id))
println(group_members(job.group()).unwrap().len())

job.kill(9).unwrap()
job.detach()
wait_pid(id).unwrap()

println(group_members(id).unwrap().len())
println(children(0).is_err())
```

```output
true
1
0
true
```

**A group or parent nothing is in, one that has ended, and one the program may not see all answer `Ok`
with an empty buffer**; a `pgid` or `pid` of zero or less fails with `Other(22)`. A child that has
exited is still listed until it is waited for, as `ps` lists it. **The answer is a snapshot**: a process
may have exited or started by the time it is read. A target with no way to ask fails with `UNSUPPORTED`'s
error.

## Becoming another program

**`exec` replaces this program with another, in the same process**, and answers only if that failed:
the process keeps its id, its parent, its open descriptors and its working directory, and runs the
other program from its beginning. It is what a shell's `exec` builtin is, and what a login program or
a wrapper that sets something up and then becomes its target needs. `program`, `env` and
`inherit_env` mean what they mean for `run`, the `PATH` search included.

```sysl
import sysl.process.exec

println("about to become echo")

val e = exec("echo", ["now I am echo"])

println("still here:", e)
```

```output
about to become echo
now I am echo
```

**What this program printed is written out first.** Its output buffer lives in the image `exec`
throws away, so the line above would otherwise be lost whenever standard output is not a terminal —
which is exactly when somebody is reading a log of it.

**The answer is an `IoError` rather than a `Result`**, a success having nothing to carry and no one
to carry it to. Everything that can fail is checked before anything is given up, so on a failure this
program goes on exactly as it was:

```sysl
import sysl.process.exec

println(exec("sysl-no-such-program"))
println("and this program carries on")
```

```output
no such file or directory
and this program carries on
```

**It is not `@abandons`.** That annotation is for a call after which the *program* goes on without
the frames below it — a thread's exit, a jump back to a saved context — so the counts those frames
hold have to be given back first. `exec` is the other kind: on success nothing of this program goes
on at all, its memory going with its image the way an `exit`'s does, and on failure it returns like
any call. Its result is `IoError` and not `never` for that reason.

## Copying this program

**`fork` copies this program into a child process and answers on both sides**: `InParent` with the
child in this program, `InChild` in the copy. The child starts with everything this program had at the
call — its memory, its open files, its directory — and goes on from there with its own copy, so it can
work on data the parent has already built without anything being sent to it. The parent's `child` is a
`Spawned`, waited for, polled and signalled as a child `spawn` started is, and a child dropped unwaited
is stopped and reaped. **The child ends with `exit_now`**:

```sysl
import sysl.process.{InChild, InParent, exit_now, fork}

println("before the fork")

val squares = [1, 4, 9, 16]

fork().unwrap() match
    InChild ->
        var sum = 0

        for s in squares
            sum += s

        println("the child adds up", sum)
        exit_now(3)
    InParent(child) -> println("the child", child.wait().unwrap())
```

```output
before the fork
the child adds up 30
the child exited 3
```

**The line printed before the fork is written once.** What a program prints waits in a buffer whenever
standard output is not a terminal, and a copy of the program would be a copy of the buffer too, so
`fork` writes it out first. `exit_now` writes out what the child itself printed and then ends the
child **with nothing else run**: no `atexit` handler, no counted heap's report, no destructor. Returning
from the child's copy of `main` — or calling `exit` — would run the parent's way out a second time, in
the child: a terminal's settings put back while the parent still uses it, a leak report about what the
parent holds.

What the child makes comes back through a `pipe`, each end closed on the side that does not use it:

```sysl
import sysl.io.read_all_text
import sysl.process.{InChild, InParent, exit_now, fork, pipe}

val (r, w) = pipe().unwrap()

fork().unwrap() match
    InChild ->
        var out = w

        out.write("made in the child".bytes)
        out.close().unwrap()
        exit_now(0)
    InParent(child) ->
        var out = w

        out.close().unwrap()

        var back = r

        println(read_all_text(&back).unwrap())
        println(child.wait().unwrap())
```

```output
made in the child
exited
```

**Only the thread that called `fork` goes on in the child.** Every other thread is absent there,
stopped wherever it was: a lock one of them held — a `sysl.threads` mutex, a channel's — stays held in
the child for ever. The allocator is the exception the C library makes (`pthread_atfork` on glibc,
libmalloc's own handlers on macOS), so a child may allocate whatever the other threads were doing; one
that waits on another thread's lock waits for ever. A child that could not be made is the error half —
`Other(11)`, `EAGAIN`, at the limit of processes — and a child that failed is a `Status` at the wait:
its exit code, or the signal that ended it, `Signalled(6)` for a panic.

## Process groups and the terminal

**A shell's job is a process group, and a terminal gives its keys to one group at a time.** Ctrl-C is
a `SIGINT` to every process in the terminal's *foreground* group and to nothing else, so a shell starts
each job in a group of its own and hands that group the terminal. `run`, `capture`, `start` and
`spawn` all take the two, last, so every call written before them keeps its meaning:

| parameter | what it says |
|---|---|
| `group: Group = Inherit` | `Inherit` leaves the child in this program's group; `New` makes it the leader of a group of its own, numbered by its pid; `Join(pgid)` puts it in an existing group |
| `foreground: bool = false` | the child's group is made the controlling terminal's foreground **before the child's program runs** |

`Spawned.group()` and `Child.group()` answer the group a child was started in, which is what a later
stage of a pipeline `Join`s — so the whole pipeline is one job — and `process_group()` answers this
program's own; `pid()` on either answers the child's own process id, the number `kill` and a wait by
pid name, which for a pipeline's later stages differs from the group's:

```sysl
import sysl.process.{Group, capture, process_group, spawn}
import sysl.text.Search

val job = spawn("sleep", ["5"], group = Group.New).unwrap()
val stage = capture("sh", ["-c", "ps -o pgid= -p $$"], group = Group.Join(job.group())).unwrap()

println(job.group() != process_group())
println(stage.text.trim() == s"${job.group()}")

job.kill(9).unwrap()
```

```output
true
true
```

**"Before the child's program runs" is the whole of `foreground`.** A shell that started the job and
then called `tcsetpgrp` itself would leave a window in which the job runs and the shell still has the
terminal, and a Ctrl-C typed in it goes to the shell. So the terminal is handed over twice, as a shell
does it: by the child, before it becomes the program, and by this program the moment the child exists
— whichever runs first, the job has the terminal from its first instruction. When the job ends or
stops, the shell takes the terminal back with `set_foreground_group`, which works from the background
too (the stop signal a background process would earn for it, `SIGTTOU`, is held back for the call):

```
val job = spawn(program, args, group = Group.New, foreground = true)?
val how = job.wait()?

set_foreground_group(process_group())?
```

`foreground_group()` answers which group has the terminal now, and `foreground_group(fd)` the same
of the terminal at a descriptor (`tcgetpgrp`), which is how a terminal emulator asks about the shell
it hosts ([Being the terminal](/library/term/#being-the-terminal--a-pseudo-terminal)); a descriptor that is no terminal
is `Other(25)`. **With no descriptor, the terminal is the program's
*controlling* terminal** — the one its session belongs to, whatever its standard streams have been
pointed at — so a program with none (started by a service manager, a test runner, a pipe from another
machine) is refused where it asks: `foreground_group()`, `set_foreground_group(…)` and a `spawn` with
`foreground = true` all answer `Other(6)`, POSIX's `ENXIO`, and the `spawn` starts nothing. Handing the
terminal to the group this program is already in has no meaning, so `foreground = true` with `Inherit`
is refused before anything starts, as is a `Join` of a number that is not above zero:

```sysl
import sysl.process.{Group, run}

println(run("true", foreground = true).unwrap_err().code())
println(run("true", group = Group.Join(0)).unwrap_err().code())
```

```output
22
22
```

A group that does not exist, or that belongs to another session, is `NotPermitted`.

**A child started in a group is a job, and a job starts with the job-control signals at their
defaults.** A shell ignores `SIGINT`, `SIGQUIT`, `SIGTSTP`, `SIGTTIN` and `SIGTTOU` for itself, so that
Ctrl-C and Ctrl-Z reach the job rather than the shell — and an ignored signal stays ignored across the
start of a program. So with `New` or `Join(…)` the child begins its program with those five and
`SIGCHLD` at their default dispositions and nothing blocked, as a job-control shell's own children do.
`Inherit` changes nothing: a child that is not a job keeps whatever this program gave it.

```sysl
import sysl.process.{Group, Status, capture, run}
import sysl.signal.{INT, ignore}
import sysl.text.Search

ignore(INT).unwrap()

println(run("sh", ["-c", "kill -INT $$"], group = Group.New).unwrap() == Status.Signalled(INT))
println(capture("sh", ["-c", "kill -INT $$; echo survived"]).unwrap().text.trim())
```

```output
true
survived
```

**A background job is asked, not waited for.** A shell prints its next prompt while `cmd &` runs, and
before each one it asks every job whether it has ended: `try_wait`, on a `Spawned` and on a `Child`
alike, answers `None` while the child runs and how it ended once it has. The call that sees the end
reaps the child and remembers the answer, so a later `wait` or `try_wait` answers the same at once,
and dropping the handle stops nothing — the pid is the kernel's to hand out again by then. A `timeout`
is still `wait`'s to enforce; `try_wait` only asks.

```sysl
import sysl.process.{Group, spawn}
import sysl.posix.time.sleep
import sysl.time.*

val job = spawn("sleep", ["0.2"], group = Group.New).unwrap()

println(job.try_wait().unwrap().is_none())

var ended = job.try_wait().unwrap()

while ended.is_none()
    sleep(10.ms)
    ended = job.try_wait().unwrap()

println(ended.unwrap())
println(job.wait().unwrap() == ended.unwrap())
```

```output
true
exited
true
```

**A job-control shell starts by putting itself in a group of its own**, so that a Ctrl-C at its
prompt reaches its group alone rather than whatever started it; `set_process_group()` does that —
POSIX's `setpgid(0, 0)`, the program made the leader of a group numbered by its own pid — and
`set_foreground_group(process_group())` then takes the terminal. `set_process_group(pgid)` moves the
program into an existing group of its session instead.

```sysl
import sysl.process.{capture, process_group, set_process_group}
import sysl.text.Search

set_process_group().unwrap()

val me = capture("sh", ["-c", "ps -o ppid= -p $$"]).unwrap().text.trim()

println(me == s"${process_group()}")
```

```output
true
```

**A login program goes one step further for the shell it starts: `new_session()`**, POSIX's `setsid`,
makes the program the leader of a new session and of a new group in it, with no controlling terminal
— the next terminal it opens becomes that session's — and answers the session's id, which is its pid
and the new group's number. Only a program that does not already lead a group may: one that does,
because a shell started it with `Group.New` or because it called `set_process_group()`, is
`NotPermitted` and stays where it was.

```sysl
import sysl.fs.IoError
import sysl.process.{new_session, set_process_group}

set_process_group().unwrap()

println(new_session().unwrap_err() == IoError.NotPermitted)
```

```output
true
```

**Starting a child in a session of its own is `spawn`'s `session = Session.New(terminal)`.** The
child calls `setsid` and makes `terminal` its controlling terminal before its program runs, and each
stream left at `Inherit` is that terminal — what a terminal emulator does for the shell it hosts on a
pseudo-terminal (`library/term.md § Being the terminal`). The session's one group is the child's, so
`Spawned.group()` is its pid; asking for `foreground` or `Join` as well is refused before anything
starts, `Other(22)`, and a terminal that is already another session's is `NotPermitted`.

```sysl
import sysl.process.{Session, spawn}
import sysl.posix.tty.open_pty

var pty = open_pty().unwrap()
var shell = spawn("sh", ["-c", "exit 0"], session = Session.New(pty.secondary)).unwrap()

pty.secondary.close().unwrap()

println(shell.group() == shell.pid())
println(shell.wait().unwrap().ok())
```

```output
true
true
```

### A job that stops, goes on, and ends

**A job is not only running or ended: Ctrl-Z stops it, and `fg` or `bg` sets it going again.** A
shell has to hear both, to take the terminal back when its foreground job stops and to list it as
stopped. `wait_change(of: Children, stops: bool = true) -> Result[(int, Change), IoError]` waits until
a child changes and answers which one, by pid, and how; `try_wait_change` takes the same arguments and
answers `Ok(None)` at once when nothing has changed.

| `Children` | waits for |
|---|---|
| `Pid(pid)` | the one child of that number |
| `InGroup(pgid)` | any child in that process group — every stage of a job |
| `Any` | any child of this program |

| `Change` | what happened |
|---|---|
| `Ended(status: Status)` | it ended, and it is reaped: `status` is what `Spawned.wait` would have answered |
| `Stopped(signal: int)` | a signal stopped it — `SIGTSTP` from Ctrl-Z, `SIGSTOP`, or `SIGTTIN`/`SIGTTOU` for a background job that touched the terminal |
| `Continued` | a `SIGCONT` set it going again |

Only `Ended` reaps: a stopped or continued child is still this program's, and is waited for again.
With `stops = false` a stop or a continue is waited past, and the answer is always `Ended`. A signal
arriving during the wait does not end it. Here a child stops itself, is continued, and exits:

```sysl
import sysl.process.{Change, Children, Status, spawn, wait_change}
import sysl.signal.{CONT, STOP, send}

val job = spawn("sh", ["-c", "kill -STOP $$; sleep 1; exit 7"]).unwrap().detach()

for _ in 0..<3
    val (pid, how) = wait_change(Children.Pid(job)).unwrap()

    println(pid == job, how match
        Stopped(n) -> if n == STOP then "stopped by SIGSTOP" else "stopped"
        Continued -> "continued"
        Ended(s) -> s"$s")

    if how == Change.Stopped(STOP) then send(i64(job), CONT).unwrap()
```

```output
true stopped by SIGSTOP
true continued
true exited 7
```

**A child reaped here must be one no handle holds**, so `detach` a `Spawned` first: a handle still
held would wait for a pid that is gone, and its destructor would signal one that may by then be
another program's. `InGroup` waits for whichever stage of a job changes first, so a shell waits for a
pipeline by its group until every stage has ended, and a wait for a pid or group with no child of this
program in it is `Other(10)`, POSIX's `ECHILD`. A `Pid` or `InGroup` of a number that is not above
zero is `Other(22)`, and so is `InGroup(1)`, whose number POSIX reads as "any child".

**Everything else a job-control shell does is already here.** In a group of its own
(`set_process_group()`), holding the terminal (`set_foreground_group(process_group())`), and ignoring
the signals that would stop it — `sysl.signal.ignore` of `TSTP`, `TTIN` and `TTOU`, which a job then
starts without — it starts each job with `Group.New` and `foreground = true`, signals a whole job with
`sysl.signal.send(-pgid, sig)`, and waits for it with `wait_change(Children.InGroup(pgid))`. The
terminal's own mode, which a stopped editor leaves as it set it, is saved and put back whole by
`sysl.tty`'s [`save_mode` and `restore_mode`](/library/term/#saving-a-whole-mode-and-putting-it-back).

## On a target with no C library

Everything the module asks of the machine goes through the hooks in `sysl.process.sys` — start a
program, say which file a name means, make a pipe, wait for it or ask whether it has ended (and what it cost), send it a signal, become one in place of
this program, copy this program into a child and end one at once, name a file for a captured stream, read or change who the program is, say which process
group it is in and which group has its terminal, and move it to a group or a session of its own. On a
hosted POSIX target
the library answers them; **on a target with no C library the program answers each one it reaches
with an `@export`**, over whatever its kernel provides, and `run`, `capture`, `start`, `spawn`,
`pipe`, `exec`, `find_program` and `fork` work unchanged above them:

| hook | what it answers |
|---|---|
| `sysl_proc_spawn(path, path_len, argv, argc, envp, envc, inherit_env, dir, dir_len, stdin_fd, stdout_fd, stderr_fd, started, pgid, foreground, terminal) -> i64` | the child's process id, the child started in group `pgid` (-1 this program's, 0 a new one, above zero that one) and, with `foreground` 1, that group given the terminal before the child's program runs; with `terminal` a descriptor rather than -1, the child the leader of a new session whose controlling terminal it is |
| `sysl_proc_pipe(read_end, write_end) -> int` | zero, having written the two descriptors, each closing when a program is started |
| `sysl_proc_wait(pid, started, timeout_ms, how, value) -> int` | zero, having written how it ended |
| `sysl_proc_poll(pid, how, value) -> int` | zero while the child runs, without waiting; one once it has ended, having reaped it and written how |
| `sysl_proc_wait_usage(pid, started, timeout_ms, how, value, usage) -> int` | what `wait` answers, having also written what the child cost into `usage` |
| `sysl_proc_poll_usage(pid, how, value, usage) -> int` | what `poll` answers, having also written what the child cost into `usage` once it has ended |
| `sysl_proc_kill(pid, signal) -> int` | zero |
| `sysl_proc_temp_path(into, room) -> isize` | the length of the path it wrote |
| `sysl_proc_user_name(id, into, room) -> isize` | the length of the user's name written to `into`; `ENOENT` negated for an id with no entry |
| `sysl_proc_group_name(id, into, room) -> isize` | the length of the group's name written to `into`; `ENOENT` negated for an id with no entry |
| `sysl_proc_user_id(name, len) -> i64` | the id of the user called `name`; `ENOENT` negated for a name with no entry |
| `sysl_proc_group_id(name, len) -> i64` | the id of the group called `name`; `ENOENT` negated for a name with no entry |
| `sysl_proc_user_account(id, into, room, entry) -> int` | zero, having written the user's name, home and shell into `into`, one after another, and the ids and lengths into `entry` (a `sysl.process.sys.UserEntry`) |
| `sysl_proc_user_account_named(name, len, into, room, entry) -> int` | the same for the user called `name` |
| `sysl_proc_get_id(which) -> i64` | the id: `which` is `id_user` 0 or `id_group` 1 (effective), `id_real_user` 2 or `id_real_group` 3 |
| `sysl_proc_set_id(which, id: u32) -> int` | zero, having made the program act as user or group `id` (`which` 0 or 1) |
| `sysl_proc_exec(path, path_len, argv, argc, envp, envc, inherit_env) -> int` | only a failure: a success does not return |
| `sysl_proc_find(path, path_len, envp, envc, inherit_env, dir, dir_len, into, room) -> isize` | the length of the path written to `into`: the file `spawn`, handed the same, would run; the failure `spawn` would answer where there is none |
| `sysl_proc_fork() -> i64` | in this program the child's process id, in the child zero, having written out what was buffered first |
| `sysl_proc_exit_now(code) -> never` | nothing: it writes out what was buffered and ends the program with `code`, running nothing else |
| `sysl_proc_getpgrp() -> i64` | the program's process group |
| `sysl_proc_tcgetpgrp() -> i64` | the controlling terminal's foreground group |
| `sysl_proc_tcgetpgrp_of(fd) -> i64` | the foreground group of the terminal at `fd`; `ENOTTY` negated where it is none |
| `sysl_proc_tcsetpgrp(pgid) -> int` | zero, having given the terminal to `pgid`, from the background too |
| `sysl_proc_setpgid(pgid) -> int` | zero, having moved the program into group `pgid`, or with 0 into a new group it leads |
| `sysl_proc_setsid() -> i64` | the new session's id, having made the program the leader of a new session and group |
| `sysl_proc_wait_change(pid, stops, how, value) -> i64` | the pid of the child that changed — `pid` read as `waitpid` reads it, `-pgid` a group and `-1` any — having written how: `0` exited, `1` signalled (reaped), and with `stops` 1 also `3` stopped (its signal) and `4` continued |
| `sysl_proc_poll_change(pid, stops, how, value) -> i64` | what `wait_change` answers, without waiting: zero while nothing has changed |
| `sysl_proc_get_open_files(soft, hard) -> int` | zero, having written how many descriptors the program may have open and the most it may make that, each the number the target really keeps, all bits set for no limit |
| `sysl_proc_set_open_files(to: u64) -> int` | zero, having set the first of those, for the program and what it starts; `EINVAL` negated above the second |
| `sysl_proc_raise_open_files(to: u64, now) -> int` | zero, having raised the limit to `to` or as near as it may go, never lowered it, and written the one in force to `now`; what the program starts is given the limit from before |

**Each answers zero or more for success and the `IoError` code negated for a failure**, and
`UNSUPPORTED` (`sysl.sys`, -38 on every platform, not the host's `ENOSYS`; `-1` is `EPERM`) for a
call the target cannot make at all — the contract of every `*.sys` module. Text crosses as a pointer and
a length, never a C string: `argv` and `envp` point at runs of `Text`, each a pointer and a length,
`envp`'s entries reading `NAME=VALUE`. A descriptor of `-1` leaves the child the stream this program
has. `wait` writes `0` into `how` for an exit (its code in `value`), `1` for a signal or a fault (its
number), and `2` for a child it stopped at its deadline; a supplier that cannot bound a wait answers
`UNSUPPORTED` when handed a timeout. A target with no users answers `get_id` and `set_id` with
`UNSUPPORTED`, and a refused `set_id` answers `-1`, `EPERM`, which comes back as `NotPermitted`. A
target with no process groups answers the five group and session hooks with `UNSUPPORTED` (and
`process_group()` is then 0); **they are reached only by a program that asks about groups, sessions or
the terminal**, so a kernel without them answers nothing it does not have. `poll` is reached only by
`try_wait`, and writes `how` and `value` as `wait` does, never `2`; a supplier that cannot ask without
blocking answers `UNSUPPORTED`. `wait_usage` and `poll_usage` are reached only by `wait_usage` and
`try_wait_usage`, and `wait_change` and `poll_change` only by `wait_change` and `try_wait_change`; `usage` points at a `sysl.process.sys.Usage` — `user_us` and `system_us`, the
processor time in microseconds counting the descendants the child reaped, and `peak_resident` in
bytes — and a supplier that cannot measure one writes zero there.
**`kill` and `wait` are reached by any program that reaches the module**, `Child`'s destructor being
kept wherever `sysl.process` is, so a program asking only who it is answers those two as well.
`sysl.process.sys`'s own comments say the rest.

A program that reaches a hook and leaves it unanswered is refused when it is compiled, naming every
hook it reached:

```
error: this program reaches 'sysl.process', and 'aarch64-freestanding' has no operating system under
it for the standard library to answer a process or a user with, so the program answers it: define
'sysl_proc_kill', 'sysl_proc_spawn', 'sysl_proc_temp_path', 'sysl_proc_wait' with '@export', each
taking what its 'extern' in 'sysl.process.sys' declares and answering a process id, a user or group
id, a length, one or zero, or the code of an 'IoError' negated
```

**A program answers only the hooks it reaches.** One that only calls `exec` answers `sysl_proc_exec`
and nothing else: `Child`'s destructor, which waits for a child, stops one and removes the file its
output was captured into, is kept only where the program makes a `Child`.

## What is not here

**Process *supervision*.** A running child can be held — that is `start` — sent a signal, and started
in a process group a shell can hand the terminal to, but no pid is handed out. That covers what a build
tool, an installer, a command-line front end or a shell's job control does, including one running
several compilers at once.
A program that wants to supervise children wants a different surface, and it would belong under
`sysl.posix`, where a binding goes when it *is* POSIX rather than merely implemented with it.

**And that is why this module is `sysl.process` rather than `sysl.posix.process`.** Starting a child
is the same idea on every hosted system — a program, its arguments, and how it ended — and only the
mechanism underneath differs. [`sysl.fs`](/library/fs/) made the same call for the same reason.
