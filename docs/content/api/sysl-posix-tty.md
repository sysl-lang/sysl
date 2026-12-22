---
title: sysl.posix.tty
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.posix.tty
summary: "Whether escapes should be written at all."
requires: "requires { libc }, requires { posix }"
---

`sysl.term` names the sequences and deliberately answers nothing about them, because the answer
needs the process and its environment and a capability requirement is module-wide -- one function
asking for `posix` beside those constants would have taken every one of them away from the
`@no_alloc` program that only wanted to name a colour, which is the case that module is arranged
for. So the question lives here instead, and the split is visible in the import: a hosted program
writes both, and a freestanding one writes neither this line nor this dependency.

**It is under `sysl.posix` rather than beside `sysl.term` because `isatty(3)` and `termios` are
what it is.** Everything in that namespace requires the same one capability, which is what makes
the path worth reading: a module there is a module a freestanding target does not get.

## What the answer is made of

Three questions, and a program that skips any of them gets it wrong in a way somebody eventually
files a bug about:

- **Is it a terminal at all?** Output redirected to a file or a pipe wants no escapes, and this is
  the one that matters most: a build log full of `ESC [ 3 1 m` is what not asking looks like.
- **Has the user said no?** `NO_COLOR` set to anything non-empty means no, whatever the terminal
  is. The convention is deliberately about the variable being *there* rather than about its value,
  so a program reading it as a boolean and looking for `"1"` has misread it.
- **Can the terminal do it?** `TERM=dumb` is a terminal that cannot, and Emacs' shell buffer is the
  one everybody meets.

`color()` asks all three about standard output, which is the ordinary case and the one worth
making a single word. The other three names exist because the ordinary case is not the only one: a
program colouring its diagnostics asks about standard error, and one drawing a progress bar wants
`is_tty` on its own, since a bar is worth suppressing on a pipe whether or not colour is.

**Ask once and keep the answer.** Every one of these is a system call or an environment scan, and
the answer cannot change under a running program in any way that matters:

    val paint = color()

    println(f"${if paint then red else ""}error${if paint then reset else ""}: ${msg}")

## Index

[`tty_sink`](#tty_sink) [`color`](#color) [`color_err`](#color_err) [`color_on`](#color_on) [`color_wanted`](#color_wanted) [`cooked`](#cooked) [`flush`](#flush) [`hidden`](#hidden) [`is_tty`](#is_tty) [`open_pty`](#open_pty) [`raw`](#raw) [`set_window_size`](#set_window_size) [`size`](#size) [`tty_writer`](#tty_writer) [`window_size`](#window_size) [`Pty`](#pty) [`TtyWriter`](#ttywriter) [`WindowSize`](#windowsize) [Fallible for TtyWriter](#fallible-for-ttywriter) [Writer for TtyWriter](#writer-for-ttywriter)

## Values

### `tty_sink`

```sysl
val tty_sink: *TtyWriter = ptr_cast(0)
```

The one `TtyWriter`: a null pointer, since the writer holds no state and `write` never reads
through `self`. `tty_writer` hands it out as a `*Writer`.

## Functions

### `color`

```sysl
color() -> bool
```

Standard output, which is where a program that prints its results writes them.

### `color_err`

```sysl
color_err() -> bool
```

Standard error, which is where a program that prints diagnostics writes those -- and the two
genuinely differ, since `prog > file` leaves one a file and the other a terminal.

### `color_on`

```sysl
color_on(fd: int) -> bool
```

All three questions, about whichever descriptor is asked about.

### `color_wanted`

```sysl
color_wanted() -> bool
```

The environment's half of the answer: whether colour is wanted here at all, said without reference
to any descriptor.

It is public rather than folded into `color_on` because the two halves are genuinely separate
questions and a program can want this one alone -- a `--color=always` flag overrides the
descriptor and not the user's `NO_COLOR`, which is exactly this function. It is also the half that
can be asked without a terminal, which is what makes it answerable in a test.

### `cooked`

```sysl
cooked()
```

Put back what `raw` or `hidden` changed, and only what they changed -- `sysl.tty.cooked`.

### `flush`

```sysl
flush()
```

Push out everything the C library is holding, on every stream.

**A caller needs this for its own prompt.** The editor's sink below flushes what the *editor*
writes; a prompt printed by the program before handing over is the program's own output, and
nothing has written a newline after it. `prints("ogol> ")` then `flush()` is the whole idiom.

### `hidden`

```sysl
hidden() -> bool
```

Put the terminal into password mode: whole lines, nothing echoed -- `sysl.tty.hidden`.

### `is_tty`

```sysl
is_tty(fd: int) -> bool
```

Whether a descriptor is attached to a terminal.

This is the whole of what C answers, and it is separate from the colour question because a program
can want it on its own: a progress bar, a spinner, a prompt, and a full-screen redraw are all worth
suppressing when output is a pipe, and none of them is about colour.

### `open_pty`

```sysl
open_pty() -> Result[Pty, IoError]
```

A new pseudo-terminal pair (`Pty`), unsized: `set_window_size` before starting a program on it, or
a full-screen program starts out drawing into zero rows and zero columns.

Its failures are the system's: `TooManyOpenFiles`, or `Other` with the code for a system out of
pseudo-terminals (`EAGAIN`, 35 on macOS and 11 on Linux); **a target with no pseudo-terminals**
fails with `UNSUPPORTED`. Nothing is left open by a failure.

### `raw`

```sysl
raw() -> bool
```

Put the terminal into cbreak mode: keystrokes arrive as they are typed and nothing is echoed --
`sysl.tty.raw`. **Answers whether it worked**; it fails where there is no terminal to change.

    if raw()
        var ed = editor(&input, &output)
        for line in ed do ...
        cooked()

### `set_window_size`

```sysl
set_window_size(fd: int, size: WindowSize) -> Result[unit, IoError]
```

The terminal at a descriptor told it is `size` -- `window_size`'s counterpart.

**It is how a terminal emulator tells the program it hosts that its window changed**: set on either
side of a pseudo-terminal, it is what `window_size` then reads on both, and when the size is new the
kernel sends `WINCH` to the terminal's foreground process group. The pixel size the terminal
holds is kept.

Rows from 1 to 32767 and columns from 1 to 65535 are set -- the sizes `window_size` reads back --
and any other is refused as `Other(22)` before the terminal is touched. A descriptor that is not a
terminal is the system's `ENOTTY`, `Other(25)`; **a target with no terminals to size** fails with
`UNSUPPORTED`.

### `size`

```sysl
size() -> Option[WindowSize]
```

The size of the terminal standard output is drawn on.

### `tty_writer`

```sysl
tty_writer() -> *Writer
```

The flushing standard-output sink as a `*Writer`, for an editor or prompt that writes through a
`Writer`. Every `write` to it pushes the bytes out and then flushes the C library's buffers.

### `window_size`

```sysl
window_size(fd: int) -> Option[WindowSize]
```

The size of the terminal at a descriptor, or `None` where it is not a terminal -- or is one that
reports no size, as a pseudo-terminal nobody has sized does (zero rows and zero columns, which no
program could draw into).

**The size changes while a program runs**, whenever the window is resized, and the kernel says so
with `WINCH`: a full-screen program watches it (`sysl.signal.watch(WINCH)`) and asks again before
its next redraw, rather than asking once at the start.

## Types

### `Pty`

```sysl
struct Pty
    controller: File
    secondary: File
    name: string
```

A pseudo-terminal: a terminal with no screen and no keyboard, whose screen and keyboard are another
program -- a terminal emulator, a test driving a full-screen program, `script` or `ssh`.

**Two open files and the terminal's name.** `secondary` is the terminal: a program run on it (a
shell, given it by `sysl.process.spawn(.., session = Session.New(pty.secondary))`) sees a
terminal like any other, `is_tty` and all. `controller` is the other side: what that program writes is read from it,
and what is written to it reaches the program as if typed -- through the terminal's line
discipline, so a written `\r` is the Enter key and a `^C` byte is an interrupt. `name` is the
secondary's path (`/dev/ttys004`, `/dev/pts/3`), what `tty` prints inside it.

**When the program on the secondary ends, reading the controller says so** -- end-of-file, or the
system's `EIO` -- but only once nothing holds the secondary open, this program's copy included: close
`secondary` once the program has its own, as with a pipe's end.

**Read the controller to its end, or close it, before waiting for the program.** macOS holds a
program in its exit until what it wrote to the terminal has been read, so a `wait` -- or a dropped
`Spawned`, which waits -- with output unread and the controller open does not return, and no
signal ends it. Closing the controller hangs the terminal up: the output is discarded and the
session is sent `HUP`.

**A `File`'s `read` waits until the slice it is given is full** or the input ends, so a program
taking a shell's output as it comes reads the controller through `sysl.io.fd_reader(fd)`, whose
`read` answers what one system call does -- up to a sliceful, as soon as there is anything. A
program with a loop of its own puts the controller in non-blocking mode instead
(`File.non_blocking`) and types with `File.write_some`, so neither direction can stop it.

Neither file is inherited by a child that is not handed it, and opening one made neither this
program's controlling terminal.

### `TtyWriter`

```sysl
struct TtyWriter
end TtyWriter
```

Standard output as a sink that **flushes what it is given**, which is what an editor must write
through on a hosted terminal.

It carries no state for the reason `Stdout` does not: a destination fixed at compile time keeps
none, so the pointer the sink is built on addresses nothing and `write` never looks at `self`.

A program on a board passes its own port's writer and needs none of this. That asymmetry is real
and is the only one in the whole facility: the board has no buffer to defeat.

### `WindowSize`

```sysl
struct WindowSize
    rows: int
    cols: int
```

A terminal's size in character cells.

## Implementations

### Fallible for TtyWriter

```sysl
impl Fallible for TtyWriter
```

### Writer for TtyWriter

```sysl
impl Writer for TtyWriter
```
