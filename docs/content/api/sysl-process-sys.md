---
title: sysl.process.sys
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.process.sys
---

## Index

[`changed_continued`](#changed_continued) [`changed_stopped`](#changed_stopped) [`ended_exited`](#ended_exited) [`ended_signalled`](#ended_signalled) [`ended_timed_out`](#ended_timed_out) [`files_unlimited`](#files_unlimited) [`group_inherit`](#group_inherit) [`group_new`](#group_new) [`id_group`](#id_group) [`id_process`](#id_process) [`id_real_group`](#id_real_group) [`id_real_user`](#id_real_user) [`id_user`](#id_user) [`list_group`](#list_group) [`list_children`](#list_children) [`Text`](#text) [`Usage`](#usage) [`UserEntry`](#userentry)

## Constants

### `changed_continued`

```sysl
const changed_continued: int = 4
```

What `wait_change` writes into `how` for a stopped child a `SIGCONT` set going again: `value` is
zero.

### `changed_stopped`

```sysl
const changed_stopped: int = 3
```

What `wait_change` writes into `how` for a child a signal stopped: `value` is the signal's number.

### `ended_exited`

```sysl
const ended_exited: int = 0
```

What `wait` writes into `how` for a child that exited: `value` is its exit code.

### `ended_signalled`

```sysl
const ended_signalled: int = 1
```

What `wait` writes into `how` for a child that a signal ended: `value` is the signal's number.

**A child a kernel ended for a fault is reported this way too**, with the number POSIX raises for
that fault -- 11 (`SIGSEGV`) for an address it could not touch, 4 (`SIGILL`) for an instruction it
could not run, 7 (`SIGBUS`), 8 (`SIGFPE`) -- so that `Status.Signalled(11)` means what it means on
every POSIX host.

### `ended_timed_out`

```sysl
const ended_timed_out: int = 2
```

What `wait` writes into `how` for a child it stopped because its deadline passed.

### `files_unlimited`

```sysl
const files_unlimited: u64 = 18446744073709551615
```

What the open-file hooks read and write for "no limit".

### `group_inherit`

```sysl
const group_inherit: i64 = -1
```

What `spawn` is handed as `pgid` to leave the child in this program's process group.

### `group_new`

```sysl
const group_new: i64 = 0
```

What `spawn` is handed as `pgid` to make the child the leader of a new group, numbered by its pid.

### `id_group`

```sysl
const id_group: int = 1
```

The group the program acts as: the effective group.

### `id_process`

```sysl
const id_process: int = 4
```

The program itself: its process id, which no other program running beside it has. Only `get_id`
is asked it; `set_id` refuses it as it refuses any `which` it does not take.

### `id_real_group`

```sysl
const id_real_group: int = 3
```

The group of the user who started the program: the real group.

### `id_real_user`

```sysl
const id_real_user: int = 2
```

The user who started the program -- the **real** user. It differs from `id_user` only in a
program that changed who it acts as, a set-user-ID one or one that called `set_id`; on a target
that keeps one user per process the two are the same number.

### `id_user`

```sysl
const id_user: int = 0
```

What `get_id` and `set_id` are asked about: the user the program acts as -- the **effective** user,
the one a filesystem checks a permission against and makes a new file's owner.

### `list_group`

### `list_children`

```sysl
const list_group: int = 0
const list_children: int = 1
```

`list_group` asks for the processes in the group `id`; `list_children` for those whose parent is `id`.

## Types

### `Text`

```sysl
struct Text
    ptr: *const u8
    len: usize
```

A run of bytes, lent: where it starts and how many there are. Laid out as C lays out a pointer
followed by a `size_t`, which is what a supplier written in C reads it as.

### `Usage`

```sysl
struct Usage
    user_us: i64
    system_us: i64
    peak_resident: u64
```

What a reaped child cost, as `wait_usage` and `poll_usage` write it: the processor time it spent
running its own code (`user_us`) and the kernel's on its behalf (`system_us`), in microseconds, each
counting every descendant it reaped itself -- what POSIX's `wait4` answers in its `rusage` -- and
the most memory it held at once (`peak_resident`), in bytes. Laid out as C lays out two `int64_t`s
and a `uint64_t`. A supplier that cannot measure one writes zero there.

### `UserEntry`

```sysl
struct UserEntry
    id: u32
    group: u32
    name: usize
    home: usize
    shell: usize
```

A user database entry, beside the bytes of its strings: the two ids, and how long the name, the
home directory and the login shell are. Laid out as C lays out two `uint32_t` and three `size_t`.
