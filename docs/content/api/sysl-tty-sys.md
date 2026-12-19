---
title: sysl.tty.sys
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.tty.sys
---

## Index

[`Mode`](#mode) [`SavedMode`](#savedmode)

## Types

### `Mode`

```sysl
struct Mode
    echo: bool
    canonical: bool
    signals: bool
    output: bool
    crlf: bool
    min: u8
    time: u8
```

The settings of a terminal a program changes, each named for what it does rather than for the
POSIX flag that does it.

- `echo` -- typed characters are shown as they arrive (`ECHO`).
- `canonical` -- input is released a whole line at a time, with the line editing the terminal
  does itself (`ICANON`); off, every byte is released as it arrives.
- `signals` -- Ctrl-C and its kin become signals rather than bytes (`ISIG`).
- `output` -- what is written is processed on its way out at all (`OPOST`).
- `crlf` -- a `\n` written goes out as `\r\n` (`ONLCR`), which only means something with `output`.
- `min` and `time` -- with `canonical` off, how many bytes a read waits for and how many tenths of
  a second it waits (`VMIN`, `VTIME`).

### `SavedMode`

```sysl
struct SavedMode
    words: [16]u64
```

A terminal's **whole** mode, every setting it has, held as the platform holds it -- for putting
back exactly, not for reading.

**It is storage, and what is in it is the answerer's**: a hosted POSIX one copies its `struct
termios` into `words` and back, and a freestanding one keeps whatever its console needs. 128 bytes
hold the `struct termios` of every platform this library builds for (72 on Darwin, 60 on Linux),
which the C answering it checks when it is compiled; what an answerer does not use stays zero, so two
saves of one mode are equal.
