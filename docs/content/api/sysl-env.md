---
title: sysl.env
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.env
summary: "Reading the environment a program was started with."
requires: "requires { os }"
---

**A module of its own, following `sysl.fs`.** `sysl.sys` is the printing-and-reading core and
carries no capability, so a symbol that needs an operating system filed there would be a
requirement written where nothing declares one -- which is the argument `sysl.posix.tty` already
makes about its own `isatty`.

It asks for `os` and nothing more: an environment is something an operating system hands a process,
and what reads it is whatever answers the hooks below -- a C library's `getenv` and `environ` on a
hosted target, a kernel's own `@export`s on a bare one, which needs neither POSIX nor a C library.

## Answered by whatever is underneath

**Every read goes through the hooks of `sysl.env.sys`** -- `sysl_env_get`, `sysl_env_count` and
`sysl_env_entry` -- and through nothing else, as `sysl.fs` goes through `sysl.fs.sys`. On a hosted
target `sysl.env.hosted` answers them over `getenv` and `environ`; on a target with no C library the
program answers the ones it reaches with `@export`s, a kernel handing its process the environment it
was started with, and one it leaves unanswered is refused by name when it is compiled.

## Reading only

**Nothing here sets a variable, and that is a decision rather than an omission.** `setenv` mutates
state the whole process shares, is not thread-safe against a concurrent `getenv`, and is the
mechanism this library went out of its way to avoid in `sysl.posix.time` -- naming a time zone by
setting `TZ` is exactly the trap that made a zone reader worth writing. A program that genuinely
needs to hand a child a different environment wants that at the spawn, which is `process`'s
business and not this module's.

## Unset, empty, and not text are three different answers

`get` folds two of them together and `is_set` is what tells them apart, because the two questions
have different callers. Most callers want a value and treat "unset" and "empty" alike -- a search
path, a directory override, a home. The convention-driven ones do not: `NO_COLOR` disables colour
by being **present**, whatever it contains, so `NO_COLOR=0` means no colour and a caller asking
`get` would get that backwards.

## Index

[`current_exe`](#current_exe) [`get`](#get) [`get_or`](#get_or) [`is_set`](#is_set) [`vars`](#vars)

## Functions

### `current_exe`

```sysl
current_exe[P: PathLike = string]() -> Option[P]
```

The absolute path of the running executable with every symbolic link resolved, or `None` where the
target cannot say or the path is not UTF-8.

**It is the file itself, not the name the program was started under**: a binary run from the search
path or through a symlink (a Homebrew `bin/` entry) answers the real file, so a program can find
what is installed beside it. macOS asks the loader and Linux reads `/proc/self/exe`; both are then
passed through `realpath`. Any other target answers `None`.

`current_exe[[]u8]()` answers the path's bytes, so a path that is not UTF-8 is answered too.

### `get`

```sysl
get[P: PathLike](name: P) -> Option[P]
```

What a name is set to, or `None` where it is unset.

**A value that is not UTF-8 answers `None` as well**, which folds a third case into the second and
is the honest thing for a function whose result is a `string`: the bytes are somebody's
environment rather than the program's input, so there is no encoding to negotiate and nothing
useful to report. A caller that must tell "unset" from "not text" asks `is_set` too.

**A name given as bytes is answered with bytes**, exactly as the environment holds them, so
`get("FILE".bytes)` answers a value that is not text -- a file name, most often. `get_or` answers
the same way.

### `get_or`

```sysl
get_or[P: PathLike](name: P, fallback: P) -> P
```

What a name is set to, or a value of the caller's where it is not.

This is the shape most callers actually want -- a default that is a real value rather than a case
to match -- and it is the one `sysl.posix.time` uses to let `TZDIR` redirect a lookup.

### `is_set`

```sysl
is_set[P: PathLike](name: P) -> bool
```

Whether a name is present at all, whatever it holds.

**Set-to-empty answers `true` here and `Some("")` from `get`**, which is what makes the two
functions worth having separately: `VAR=` is a name that is set, and a convention reading presence
rather than content is entitled to say so.

### `vars`

```sysl
vars[P: PathLike = string]() -> Buf[(P, P)]
```

Every variable in the environment, as `(name, value)` pairs, in the order the process holds them.

**It goes through the `sysl_env_count` and `sysl_env_entry` hooks and needs nothing beyond them.**
On a hosted target their answer is POSIX's `environ`, ISO C having no way to say which names there
are, so a hosted target without POSIX answers an empty list; a kernel answering the two hooks lists
its own.

**The value is everything after the FIRST `=`**, so `A=b=c` is `("A", "b=c")` -- a name cannot hold
an `=` and a value can. `VAR=` is kept as `("VAR", "")`, set-to-empty being a variable that is set,
as `is_set` says. An entry with no `=` at all names nothing and is passed over, and so is one whose
name or value is not UTF-8, which is `get`'s answer to the same bytes. **`vars[[]u8]()` answers the
bytes of both halves**, and passes over none of those.

**Both halves are copied out**: what the hook lends is the process's own storage, and a later
`setenv` from C may move or free it, so nothing returned here is a view of it. A target that cannot
list its environment (its `sysl_env_count` answering a failure) answers an empty list.
