---
title: The io module
summary: "`sysl.io` — `Reader`, the one trait input travels through; `FdReader` and `stdin()`; `lines()`, the cursor that borrows what it reads from; `ReadAt`/`WriteAt`, reading and writing at an offset; and `sysl.io.wait`, waiting for a descriptor with a time limit."
weight: 40
---

**Every declaration in `sysl.io`, with its signature:** [the generated API page](/api/sysl-io/#index). This page is the argument — what the module is for, and how its pieces fit; that one is the list.

`sysl.io` is the **input** half of the byte surface. It is a module rather than part of the core for a
reason that reads as an asymmetry and is not: `println` is a name of the core module, which every
program sees without an import, because nearly every program writes a line — while **nothing in the
language desugars onto reading**. A program that never takes input never has these names, and one
that does said so.

```sysl
trait Reader: Fallible
    read(*self, into: []u8) -> []const u8

struct FdReader
    fd: int
    bad: bool

fd_reader(fd: int) -> FdReader
stdin() -> FdReader

find_byte(b: []const u8, c: u8) -> Option[usize]
line_text(b: []const u8) -> Result[string, Utf8Error]

read_all(r: *Reader) -> Buf[u8]
read_all_text(r: *Reader) -> Result[string, Utf8Error]
read_exact(r: *Reader, into: []u8) -> []const u8

enum LineEnding
    Lf
    CrOrLf

struct Lines
    getline(*self) -> Option[string]
    try_getline(*self) -> Option[Result[string, Utf8Error]]
    error(self) -> Option[Utf8Error]

lines(r: *Reader) -> Lines
console_lines(r: *Reader) -> Lines
lines_ending(r: *Reader, ending: LineEnding) -> Lines

trait Positioned
    type Error
    extent(*self) -> Result[u64, Self::Error]

trait ReadAt: Positioned
    read_at(*self, offset: u64, into: []u8) -> Result[[]const u8, Self::Error]

trait WriteAt: Positioned
    write_at(*self, offset: u64, bytes: []const u8) -> Result[usize, Self::Error]
    sync(*self) -> Result[unit, Self::Error] = Ok(())

read_exact_at[S: ReadAt](s: *S, offset: u64, into: []u8) -> Result[[]const u8, S::Error]
write_all_at[S: WriteAt](s: *S, offset: u64, bytes: []const u8) -> Result[unit, S::Error]

bytes_at(b: []const u8) -> BytesAt
bytes_at_most(b: []const u8, most: usize) -> BytesAt
slice_at(b: []u8) -> SliceAt
slice_at_most(b: []u8, most: usize) -> SliceAt
enum MemoryError
    NoRoom
```

That is the whole module; the second half is reading and writing at an offset, below. Its shape is [`Writer`](/library/core/) turned around, deliberately: one
method on bytes, a latch rather than a `Result`, and `*self` on both so a source can be stateful and
still object-safe for a raw trait object — which is what lets a reader need no allocator.

## Reading the lot, and filling a slice

`read` answers whatever **one** call could fill, and a short answer is not the end of anything — a
pipe with one write in it so far, a socket, and a terminal all answer short routinely. So *"read
once"* and *"fill this"* are different requests, and three functions are the loops that turn one into
the other:

```sysl
import sysl.io.{bytes_reader_at_most, read_all, read_all_text, read_exact}

main()
    var r = bytes_reader_at_most("hello".bytes, 2)
    var into: [3]u8 = [0; 3]

    println(read_exact(&r, into).len)
    println(read_all(&r).len())

    var t = bytes_reader_at_most("hello".bytes, 1)

    read_all_text(&t) match
        Ok(s) -> println(s)
        Err(e) -> println("not text at byte", e.offset)
```

```output
3
2
hello
```

`bytes_reader_at_most` is what poses the case: it hands back at most that many bytes per call
whatever it was offered. Nothing in the block above would notice the difference against a reader that
always fills, which is exactly why the loops are worth having written once — the two mistakes in a
hand-rolled version are stopping at the first short read, and taking the length from the slice you
offered rather than from the one you were handed.

`read_all_text` answers bytes that are not UTF-8 as an `Err` whose offset is into the whole stream.
**Nothing in `sysl.io` stops the program over its input** — a line that is not text is answered
too, as below.

`read_exact` hands back a prefix of `into` exactly as `read` does, so a caller compares `got.len`
against what it asked for rather than being given a count it might forget to apply.

## The latch is required, not declared

`Reader` requires `Fallible` rather than declaring a `failed` of its own, and so does `Writer`. That
is what lets **one type be a reader and a writer at once**: a trait's members become the implementing
type's, so two traits each declaring their own `failed` could not both be implemented for one file.
An open file is both, which is why [`sysl.fs`](/library/fs/) works at all.

Leaving it out is caught at the `impl`, with the line to write:

```sysl
import sysl.io.Reader

struct Memory
    src: []const u8
    at: usize

impl Reader for Memory
    read(*self, into: []u8) -> []const u8 = into[0..<0]
```

```error
'Reader' requires 'Fallible', so 'Memory' has to implement that too — write 'impl Fallible for Memory'
```

`failed` **defaults to `false`**, so a source that cannot fail — an in-memory buffer, a fixed device —
writes `impl Fallible for X` with no block at all and says nothing about failure.

## `read` answers with the prefix it filled

```sysl
import sysl.io.Reader

struct Memory
    src: []const u8
    at: usize

impl Fallible for Memory

impl Reader for Memory
    read(*self, into: []u8) -> []const u8
        var n = self.src.len - self.at

        if n > into.len then n = into.len

        for i in 0..<n do into[i] = self.src[self.at + i]

        self.at += n
        into[0..<n]
    end read
end Reader

var m = Memory("alpha\nbeta".bytes, 0)
var r: *Reader = &m
var window: [4]u8

var got = r.read(window)

println(got.len, got[0], got[3])

var more = r.read(window)

println(more.len, more[0])
println(m.failed())
```

```output
4 97 104
4 97
false
```

**It hands back a slice rather than a count, and that is the one place this surface improves on
`read(2)`.** A slice already *is* a length and a pointer: `got.len` is the count and `got` is what to
look at, so there is no way to be handed the one and forget to apply it to the other — which is the
mistake `read(2)`'s signature invites every time it is called. It costs nothing, since a view is three
words either way.

The caller supplies the storage, and it has to be writable:

```sysl
import sysl.io.{Reader, stdin}

var r = stdin()
var frozen: []const u8 = "hi".bytes

var bad = r.read(frozen)
```

```error
a '[]const byte' views elements it may not write, and a '[]byte' is a licence to write them — so the one does not become the other
```

That is the [read-only view rule](/reference/types/) in the direction it does not travel. A `[]T` goes
where a `[]const T` is wanted; the reverse would be a licence nobody granted.

## Empty means the end; `failed` means it ended badly

**Reading empty says end of input and says only that.** Whether input ended *badly* is a separate
question, and the two are separate because a caller who does not care should not have to ask, and a
caller who does should not have to unwrap a `Result` at every read to find out.

That mapping is `read(2)`'s own — zero for the end, `-1` for a failure — so nothing is being conflated
to make the surface tidy.
A descriptor in non-blocking mode has a third answer, [nothing yet](#nothing-yet-a-descriptor-that-does-not-wait).

```sysl
import sysl.io.{Reader, lines}

struct Flaky
    left: int
    bad: bool

impl Fallible for Flaky
    override failed(*self) -> bool = self.bad

impl Reader for Flaky
    read(*self, into: []u8) -> []const u8
        if self.left <= 0
            self.bad = true
            return into[0..<0]

        self.left -= 1
        into[0] = u8('x')
        into[1] = 10
        into[0..<2]
    end read
end Reader

var f = Flaky(2, false)
var n = 0

for line in lines(&f)
    n += 1

println(n, f.failed())
```

```output
2 true
```

**The loop ended and the question is still answerable.** That is the whole reason the next section's
cursor is shaped the way it is.

## `lines` borrows its reader

```sysl
import sysl.io.{Reader, lines}

struct Memory
    src: []const u8
    at: usize

impl Fallible for Memory

impl Reader for Memory
    read(*self, into: []u8) -> []const u8
        var n = self.src.len - self.at

        if n > into.len then n = into.len
        if n > 6 then n = 6

        for i in 0..<n do into[i] = self.src[self.at + i]

        self.at += n
        into[0..<n]
    end read
end Reader

var text = "alpha\nbeta\r\ngamma"
var m = Memory(text.bytes, 0)

for line in lines(&m)
    prints("[")
    prints(line)
    prints("]")

prints("\n")
println(m.failed(), m.at)
```

```output
[alpha][beta][gamma]
false 17
```

This reader hands back at most six bytes at a time, so `"beta\r\n"` spans two reads and `"gamma"`
arrives with no newline after it at all. Both come out whole, and the `\r` is gone.

**A trailing `\r` leaves with the `\n`**, so text written on either system reads the same. That is
`bufio.Scanner`'s choice rather than C `getline`'s, and it is the right one for a language whose
`string` is bytes: a program that did not strip it would find `line == "beta"` false on half the
world's files.

`lines` takes a `*Reader`, and the `&` is not decoration:

```sysl
import sysl.io.{lines, stdin}

var r = stdin()

for line in lines(r)
    println(line)
```

```error
a *Reader points at a value, so it needs an address — write '&' in front of the FdReader to take one
```

**A `for` iterates a *copy* of its iterator.** A `Lines` that owned its reader would latch a failure
onto a copy the caller cannot reach, and `failed` would be decorative — you could ask it, and the
answer would be about a cursor that no longer exists. Borrowing leaves the reader named in the
caller's scope, which is what makes `r.failed()` answerable *after* the loop, the only moment the
question matters. The price is one line at the call site.

### Three more decisions inside the cursor

**It scans the slice `read` returned, not the one it offered.** Those are the same memory for a reader
that fills what it was given, so the distinction is free — and it is what lets a reader hand back a
view of a buffer of *its own*, never touching the offered one, and still be read correctly. Taking the
*length* from the answer and the *bytes* from the offer is how the two could have disagreed, and there
is nowhere for them to.

**A line that fits in one read is never copied.** The cursor scans its buffer in place; only a line
spanning two reads is gathered, into a `Buf[u8]` that is then reused. So the cost is proportional to
the input rather than to the input times the number of refills.

**A line is found with `memchr`**, through `find_byte` — libc's scans a word at a time where a sysl
loop could not:

```sysl
import sysl.io.find_byte

println(find_byte("a,b".bytes, u8(',')).unwrap(), find_byte("abc".bytes, u8('z')).is_none())
```

```output
1 true
```

That function is [what pointer difference is for](/reference/memory/): `memchr` answers *where* with
an address, and an index is that address minus the first. It is public because a program scanning for
a delimiter of its own wants exactly it. On a freestanding target it does not ask for `memchr` —
not even where the manifest grants a C library (`libc`), since the choice is made when the library is
compiled for the machine — so there it walks the bytes, and the answer is the same.

**An empty read ends the cursor for good.** A caller reading again past the end gets `None` every
time rather than a second chance, which is right for the sources `read(2)` serves.

### Validation happens where the bytes arrive

`getline` yields a `string`, not bytes — so input is checked for well-formed UTF-8 at the boundary it
came in at, which is [where the language puts that check](/reference/types/). **A line that is not
text ends the cursor rather than the program**: `getline` answers `None` there and on every call
after, and the cursor's `error()` says which byte of that line was wrong. A `for` loop over a cursor
therefore stops at the bad line with every line before it handed over, and a program that wants to
know why names the cursor and asks once the loop is done:

```sysl
import sysl.io.{bytes_reader, lines}

val input: []const u8 = [u8('o'), u8('k'), 10, u8('a'), 255, u8('b'), 10, u8('z'), 10]

var r = bytes_reader(input)
var c = lines(&r)

for line in c
    println("[", line, "]")

c.error() match
    Some(e) -> println("not UTF-8 at byte", e.offset, "of the line")
    None -> println("all text")
```

```output
[ ok ]
not UTF-8 at byte 1 of the line
```

**It does not read past the bad line** — `z` is never handed over — because a loop that skipped one
silently would give a program a file with a line missing. Stopping the *program* was the old answer,
and it was the wrong one: on a freestanding target `exit` is a halt with no supervisor to notice it,
so one mistyped byte on a serial port hung the board. `error()` is `None` for a cursor that simply
reached the end; `failed()` on the reader stays the question for input that ended badly.

`line_text` is the conversion on its own, for a program doing its own framing: the `\r` handling and
the validation, answered as a `Result`.

### Reading past a line that is not text

`try_getline` is the same walk answering each line's own verdict and carrying on past a bad one. Two
answers nest — the `Option` says whether there was a line at all, the `Result` says whether it was
text, and an input that ends partway through a sequence answers `Err` with `truncated` set:

```sysl
import sysl.io.{lines, stdin}

var r = stdin()
var c = lines(&r)

loop
    c.try_getline() match
        None -> break
        Some(line) ->
            line match
                Ok(s) -> println("[", s, "]")
                Err(e) -> println("not text, at byte", e.offset)
```

`getline` is written in terms of it, so there is one place that decides where a line ends and one
that decides what to do about bytes that are not text.

### A terminal does not end a line the way a file does

`lines()` splits on `\n`, which is right for a file and for a pipe. **A terminal sends a bare `\r`
when Enter is pressed**, so a cursor splitting on LF never sees a line at all: it waits forever,
prints nothing, and looks hung, with nothing to grep for, because nothing has gone wrong — the line
has not ended.

**`console_lines` is the same cursor taking CR, LF and CRLF alike.** Which is right is a property of
where the bytes came from, which the library cannot know: a `\r` in the middle of a pipe's line is a
`\r`, and a `\r` from a console is a line. So the caller says, and `lines()` is unchanged.

```sysl
import sysl.io.*

struct Typed
    src: []const u8
    at: usize

impl Fallible for Typed

impl Reader for Typed
    read(*self, into: []u8) -> []const u8
        var n: usize = 0

        while n < into.len && self.at < self.src.len
            into[n] = self.src[self.at]
            self.at += 1
            n += 1

        into[0..<n]

var keys = Typed("one\rtwo\r\nthree\n".bytes, 0)

for line in console_lines(&keys)
    println("[", line, "]")
```

```output
[ one ]
[ two ]
[ three ]
```

**A bare `\r` ends the line immediately rather than waiting to see whether an `\n` follows**, because
on a bare-CR terminal it never does and waiting inside the read would hang until the next keystroke.
What that costs is that the `\n` of a `\r\n` may arrive in a *later read* than its `\r`, so the cursor
remembers it is owed one across the refill — which is the case a hand-rolled console reader gets
wrong, producing a spurious empty line between every pair.

`lines_ending(r, e)` is the two written out, for a caller holding the policy as a value.

**Echo and editing are not a line cursor's business** — one is about the *terminal* and the other
about the *line* — and they have to come from somewhere, because a terminal in raw mode shows nothing
as it is typed and a mistake cannot be corrected without them.

They come from [`sysl.term.edit`](/library/term/#reading-a-line-sysl-term-edit), which is this trait's
other consumer: it edits where nothing else will, and hands back whole lines the same way a `Lines`
does — an `Iterate` whose `Item` is `string`. **So the two are interchangeable at a call site**, as a
`*Iterate[string]`, and which one a
program wants is decided by whether anything else is already doing the editing — the kernel, on a
cooked terminal, and nothing at all over a serial cable.

## Reading from memory, and writing to it — `bytes_reader` and `bytes_writer`

Every `Reader` and every `Writer` above is a file descriptor, and for a long time that was all there
was — which made a whole class of code awkward to reach: anything taking a `*Reader` could only be
exercised by arranging for real input to arrive on a real descriptor.

```sysl
import sysl.io.{bytes_reader, bytes_writer, lines}
import sysl.text.from_utf8

main()
    var src = bytes_reader("one\ntwo\n".bytes)
    var out = bytes_writer()

    for line in lines(&src)
        out.write(line.bytes)
        out.write("|".bytes)

    println(from_utf8(out.view()).unwrap_or("?"))
```

```output
one|two|
```

A `bytes_reader` **borrows** what it reads rather than copying it, so one over a large buffer costs
three words; what that asks is that the bytes outlive the reader, which is the ordinary rule for a
slice. A `bytes_writer` grows to fit, and `view()` hands back everything written so far — a caller
wanting text calls `from_utf8` on that view and gets to decide what an ill-formed sequence means,
which is right here, because whatever wrote those bytes is the thing under suspicion.

**`bytes_reader_at_most(b, n)` hands back at most `n` bytes per read, however much room it was
offered**, and it earns its place: anything reading a stream has cases that arise *only* when a unit
of input straddles two reads — the two bytes of a `\r\n`, an escape sequence, the continuation bytes
of one character. Those are exactly the cases a hand-rolled reader gets wrong, and a reader that
always empties itself in one go can never produce them. It is also what a slow source honestly looks
like: a serial port hands over what has arrived, not what was asked for.

## Reading and writing at an offset — `ReadAt` and `WriteAt`

A `Reader` is a stream: it has one position, and every read moves it. A binary format, a filesystem
and a block device want something else — **N bytes at offset X**, every time. A WAV header is patched
after the samples are written, a FAT volume reads one cluster at a time, a littlefs block is written
wherever the allocator put it. These two traits are that surface, the shape of Go's `io.ReaderAt` and
`io.WriterAt`, so a store written once — a file, a flash partition, a slice of memory — serves every
library written against them, and none of those libraries defines a private adapter of its own.

```sysl
import sysl.io.{ReadAt, read_exact_at, write_all_at, slice_at_most}

// A little-endian u32 at an offset, from any store at all.
le32[S: ReadAt](s: *S, at: u64) -> Result[u32, S::Error]
    var b: [4]u8 = [0; 4]
    val got = read_exact_at(s, at, b)?

    if got.len < 4 then return Ok(0)
    Ok(u32(b[0]) | (u32(b[1]) << 8) | (u32(b[2]) << 16) | (u32(b[3]) << 24))

main()
    var storage: [16]u8 = [0; 16]
    // At most three bytes per call, as a device reading a little at a time does.
    var disk = slice_at_most(storage, 3)

    write_all_at(&disk, 4, [0x78, 0x56, 0x34, 0x12]).unwrap()
    println(le32(&disk, 4).unwrap() == 0x12345678)
    println(disk.write_at(16, [1]))
```

```output
true
Err(MemoryError.NoRoom)
```

**`read_at` hands back the prefix of `into` it filled**, as `read` does, and may answer short whenever
it likes; an **empty** answer to a non-empty request means the offset is at or past the end, which is
not an error — it is how a caller finds the end. `read_exact_at` is the loop round a short answer:
it reads until `into` is full or the store ends, and the caller compares `got.len` with what it asked
for, exactly as with `read_exact`. **`write_at` answers how many bytes it took**, and may take fewer
than it was given, but a store that can take nothing answers an error rather than `Ok(0)`;
`write_all_at` loops the short writes, and stops the program if a store breaks that contract, since
there is no error of the store's own it could make up. `sync` makes what was written durable; its
default says there is nothing to do, which is true of memory.

**The error is an associated type, so each store keeps its own.** A file reports an
[`IoError`](/library/fs/), the two stores over memory a `MemoryError`, and a codec's own store the
codec's error; a generic function bounded on `ReadAt` hands `S::Error` back unchanged. **A library
with an error of its own fixes the store's in the bound**
([`reference/traits.md`](/reference/traits/#a-bound-may-fix-the-associated-type-too)), and `?` then
converts it through the library's `From`:

```sysl
import sysl.io.{ReadAt, MemoryError, read_exact_at, bytes_at}

enum WavError
    Truncated
    Store(why: MemoryError)

impl From[MemoryError] for WavError
    from(e: MemoryError) -> WavError = Store(e)

// The format's own error comes back, whatever the store reported.
channels[S: ReadAt[Error = MemoryError]](s: *S) -> Result[u16, WavError]
    var b: [2]u8 = [0; 2]
    val got = read_exact_at(s, 22, b)?

    if got.len < 2 then return Err(Truncated)
    Ok(u16(b[0]) | (u16(b[1]) << 8))

main()
    var header: [24]u8 = [0; 24]
    header[22] = 2
    var store = bytes_at(header)
    println(channels(&store).unwrap())

    var short = bytes_at([1, 2, 3])
    println(channels(&short))
```

```output
2
Err(WavError.Truncated)
```

A store that chose another error — a `File`, which reports an `IoError` — is refused at the call.

**`Positioned` is the part the two directions share**, for the reason `Fallible` is: an associated
type is named off the type rather than the trait, so a type may implement only one trait declaring an
`Error`, and a file is both read and written at offsets. `extent` is how many bytes the store holds.
It is not called `size` because `File` already has a `size` of its own, answering a `long`, and a
trait's member at a type's own member's name and parameters is one no call could tell from it.

`bytes_at` is a read-only store over bytes in hand; `slice_at` reads and writes storage the caller
owns, cuts a write short at its end and answers `NoRoom` to one starting there. Their `_at_most`
twins handle at most `n` bytes per call, which is what tests a caller's loop. **Nothing here allocates
or needs an operating system**: the traits, the helpers and both memory stores build for a bare-metal
target. A [`File`](/library/fs/) is a positioned store on a host.

## `FdReader` and `stdin`

```sysl
import sysl.io.{lines, stdin}

var r = stdin()

for line in lines(&r)
    println(line)

if r.failed() then println("input ended badly")
```

`stdin()` names the descriptor a program is started with, so a caller does not have to know it is
zero, and `fd_reader(fd)` takes any other. `FdReader` is the **only** reader the library supplies —
the mirror of [`ByteSink`](/library/buf/) being the only writer that keeps what it is given.

**That symmetry is what makes the freestanding story short.** `FdReader` reads through one hook,
`sysl_io_read` in `sysl.io.sys`, and `flush` pushes standard output out through another,
`sysl_io_flush`; on a hosted target the library answers both over C's `read` and `fflush`. A
freestanding target answers them itself — a C library its manifest grants (`libc`) being no operating
system, it changes nothing here — with an `@export` each, beside the `putchar` that `println`
writes through — a `read` system call is usually the whole of the first, and the second answers zero
where nothing is held back:

```sysl
@export("sysl_io_read")
console_read(fd: int, into: *u8, room: usize) -> isize = 0

@export("sysl_io_flush")
console_flush(fd: int) -> int = 0
```

Each answers what it did — a count of bytes, or zero — or the code of what went wrong, negated, so a
kernel call that already answers a negative error number is the hook as it stands; the one status
`UNSUPPORTED` (`sysl.sys`, -38 on every platform, not the host's `ENOSYS`) means the target cannot
make the call at all, and `-1` is `EPERM`. That is the contract of every hook module (`sysl.fs.sys`,
`sysl.process.sys`, `sysl.net.sys` and `sysl.env.sys` answer the same way). **A hook the program
reaches and leaves unanswered is refused when it is compiled**, naming every such hook and only those
it reaches, rather than surfacing at the link as a symbol nobody wrote. Everything above the hooks is
unchanged: every renderer, every `Display`, the whole of `lines`, and every `impl Reader` a program
wrote for itself.

### Nothing yet: a descriptor that does not wait

A descriptor in non-blocking mode — put there by [`File.non_blocking`](/library/fs/), by C, or by
another program sharing it — answers a read at once when nothing has arrived. **That is not the end
of the input and not a failure.** The read is empty and `failed` is true, as for a `File`, and two
calls say why: `would_block()` on the reader, and `read_failure()`, which `sysl.fs.ReadFailure` adds
with the same `IoError` a `File` answers. Neither stays: the next read tries again.

```sysl
import sysl.fs.ReadFailure
import sysl.io.{Reader, fd_reader}
import sysl.process.pipe

var (r, w) = pipe().unwrap()

r.non_blocking().unwrap()

var input = fd_reader(r.fd().unwrap())
var window: [8]u8

println(input.read(window).len, input.would_block(), input.read_failure().unwrap().would_block())

w.write_some("abc".bytes).unwrap()
println(input.read(window).len, input.failed())

w.close().unwrap()
println(input.read(window).len, input.failed())
```

```output
0 true true
3 false
0 false
```

| after an empty read | `failed()` | `would_block()` | `read_failure()` |
|---|---|---|---|
| the input has ended | false | false | `None` |
| nothing has arrived yet | true, until the next read | true | an error whose `would_block()` is true |
| the read failed | true, for good | false | that failure |

**`lines`, `read_all`, `read_all_text` and `read_exact` stop at any empty read**, so none of them
spins on a source with nothing yet, and none of them waits for it either: what they had is what they
answer, and a last line may be a part of one. Use them over a descriptor that waits, or ask the reader
afterwards which it was and wait with [`sysl.io.wait`](#waiting-with-a-time-limit-sysl-io-wait).
`read_failure` needs the `os` capability, as `sysl.fs` does; `would_block` needs nothing, so a board
whose `sysl_io_read` hook answers `EWOULDBLOCK` negated gets the same three answers.

## Waiting with a time limit — `sysl.io.wait`

A `read` waits for as long as it takes. A program that reads one stream **and also keeps time** — a
server that gathers edits arriving close together, a terminal program telling a lone `Escape` from the
start of a key sequence, a loop with work of its own to do between inputs — needs to ask first whether
a read would wait, and for how long it is prepared to hear "not yet". That is `sysl.io.wait`:

```sysl
enum Interest
    Readable
    Writable

ready(fd: int, interest: Interest, timeout: Duration) -> Result[bool, IoError]

trait Wait
    readable(self, timeout: Duration) -> Result[bool, IoError]
    writable(self, timeout: Duration) -> Result[bool, IoError]

impl Wait for FdReader
impl Wait for File
```

`ready` answers `true` as soon as the descriptor is ready, and `false` once `timeout` has passed and
it is not. `Wait` asks the same of what a program already holds — standard input's reader, or an open
[`File`](/library/fs/) such as a pipe's end:

```sysl
import sysl.io.wait.Wait
import sysl.process.pipe
import sysl.time.millis

val (r, w) = pipe().unwrap()
var g = w

println(r.readable(millis(20)))

g.write("hello".bytes)
g.flush().unwrap()

println(r.readable(millis(20)))
println(g.writable(millis(0)))
```

```output
Ok(false)
Ok(true)
Ok(true)
```

- **It never answers `false` early.** The time is rounded up to the system's unit, and a signal that
  arrives during the wait does not cut it short: the wait is asked for again with whatever of the
  timeout is still owed. A timeout of zero, or less, asks once and does not wait.
- **The end of the input is readable.** A pipe whose every writer has gone is ready, and the `read`
  that follows answers nothing — which is what tells a program its input has ended, rather than that
  it has nothing yet. A pipe whose reader has gone is writable, and the write is what reports it.
- **A descriptor that is not open is `Err(NotOpen)`**, a closed `File` included. A terminal or another
  character device is waited on like a pipe, although Darwin's `poll` cannot do that itself.
- **One descriptor, one direction.** It is `poll(2)` on a single descriptor — the `Interest` that mio
  registers, with no set to manage. A program waiting on many descriptors at once wants
  [`sysl.io.poll`](/library/poll/), the kernel's readiness set.

**A module of its own, because of what it fails with.** The error is
[`sysl.fs.IoError`](/library/fs/), and `sysl.fs` is built on `sysl.io`, so the reading surface
cannot name the filesystem's error without the two modules depending on each other. `ready` is
`@needs(os)`, and a `@no_os` module that reaches it is refused at the call:

```sysl
@no_os

import sysl.io.wait.{Readable, ready}
import sysl.time.millis

println(ready(0, Readable, millis(0)).is_ok())
```

```error
this reaches 'sysl.io.wait.ready', which needs 'os', and this module declared '@no_os'
```

On a hosted target the library answers its hook, `sysl_io_wait` in `sysl.io.sys`, over `poll`. A
freestanding program reaching it answers it with an `@export` of its own, or is refused by name when
it is compiled, as with the other two hooks:

```sysl
@export("sysl_io_wait")
console_wait(fd: int, writable: int, micros: long) -> int = 1
```

It answers one when the descriptor is ready within `micros` microseconds, zero when the time ran out
first, or the code of what went wrong, negated.

---

Next: [`sysl.fs`](/library/fs/) — files and paths, and the capability that gates them.
