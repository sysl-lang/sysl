---
title: sysl.process.hosted
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.process.hosted
requires: "requires { libc }, requires { posix }"
---

## Index

[`meminfo_available`](#meminfo_available) [`meminfo_field`](#meminfo_field) [`proc_available_memory`](#proc_available_memory) [`proc_exec`](#proc_exec) [`proc_exit_now`](#proc_exit_now) [`proc_find`](#proc_find) [`proc_fork`](#proc_fork) [`proc_get_id`](#proc_get_id) [`proc_get_open_files`](#proc_get_open_files) [`proc_getpgrp`](#proc_getpgrp) [`proc_group_id`](#proc_group_id) [`proc_group_name`](#proc_group_name) [`proc_hostname`](#proc_hostname) [`proc_kill`](#proc_kill) [`proc_list`](#proc_list) [`proc_pipe`](#proc_pipe) [`proc_poll`](#proc_poll) [`proc_poll_change`](#proc_poll_change) [`proc_poll_usage`](#proc_poll_usage) [`proc_raise_open_files`](#proc_raise_open_files) [`proc_resident`](#proc_resident) [`proc_set_id`](#proc_set_id) [`proc_set_open_files`](#proc_set_open_files) [`proc_setpgid`](#proc_setpgid) [`proc_setsid`](#proc_setsid) [`proc_spawn`](#proc_spawn) [`proc_tcgetpgrp`](#proc_tcgetpgrp) [`proc_tcgetpgrp_of`](#proc_tcgetpgrp_of) [`proc_tcsetpgrp`](#proc_tcsetpgrp) [`proc_temp_path`](#proc_temp_path) [`proc_total_memory`](#proc_total_memory) [`proc_user_account`](#proc_user_account) [`proc_user_account_named`](#proc_user_account_named) [`proc_user_id`](#proc_user_id) [`proc_user_name`](#proc_user_name) [`proc_wait`](#proc_wait) [`proc_wait_change`](#proc_wait_change) [`proc_wait_usage`](#proc_wait_usage) [`vm_available`](#vm_available)

## Functions

### `meminfo_available`

```sysl
meminfo_available(text: string) -> Option[u64]
```

What `/proc/meminfo`'s text says is available, in bytes: `MemAvailable`, or `MemFree + Buffers +
Cached` where the kernel (before 3.14) has no such line. `None` where neither can be had.

### `meminfo_field`

```sysl
meminfo_field(text: string, name: string) -> Option[u64]
```

The value of the `/proc/meminfo` line `name` (`MemFree`, say) in bytes: the line reads
`Name:   <n> kB`, and the count is in kibibytes. `None` where no line has that name or its number is
missing or does not fit.

### `proc_available_memory`

```sysl
proc_available_memory(bytes: *u64) -> int
```

### `proc_exec`

```sysl
proc_exec(path: *const u8, path_len: usize, argv: *const Text, argc: usize, envp: *const Text, envc: usize, inherit_env: int) -> int
```

### `proc_exit_now`

```sysl
proc_exit_now(code: int) -> never
```

### `proc_find`

```sysl
proc_find(path: *const u8, path_len: usize, envp: *const Text, envc: usize, inherit_env: int, dir: *const u8, dir_len: usize, into: *u8, room: usize) -> isize
```

### `proc_fork`

```sysl
proc_fork() -> i64
```

### `proc_get_id`

```sysl
proc_get_id(which: int) -> i64
```

### `proc_get_open_files`

```sysl
proc_get_open_files(soft: *u64, hard: *u64) -> int
```

### `proc_getpgrp`

```sysl
proc_getpgrp() -> i64
```

### `proc_group_id`

```sysl
proc_group_id(name: *const u8, len: usize) -> i64
```

### `proc_group_name`

```sysl
proc_group_name(id: u32, into: *u8, room: usize) -> isize
```

### `proc_hostname`

```sysl
proc_hostname(into: *u8, room: usize) -> isize
```

### `proc_kill`

```sysl
proc_kill(pid: i64, signal: int) -> int
```

### `proc_list`

```sysl
proc_list(which: int, id: i64, into: *int, room: usize) -> isize
```

### `proc_pipe`

```sysl
proc_pipe(read_end: *int, write_end: *int) -> int
```

### `proc_poll`

```sysl
proc_poll(pid: i64, how: *int, value: *int) -> int
```

### `proc_poll_change`

```sysl
proc_poll_change(pid: i64, stops: int, how: *int, value: *int) -> i64
```

### `proc_poll_usage`

```sysl
proc_poll_usage(pid: i64, how: *int, value: *int, usage: *Usage) -> int
```

### `proc_raise_open_files`

```sysl
proc_raise_open_files(to: u64, now: *u64) -> int
```

### `proc_resident`

```sysl
proc_resident(pid: i64, bytes: *u64) -> int
```

### `proc_set_id`

```sysl
proc_set_id(which: int, id: u32) -> int
```

### `proc_set_open_files`

```sysl
proc_set_open_files(to: u64) -> int
```

### `proc_setpgid`

```sysl
proc_setpgid(pgid: i64) -> int
```

### `proc_setsid`

```sysl
proc_setsid() -> i64
```

### `proc_spawn`

```sysl
proc_spawn(path: *const u8, path_len: usize, argv: *const Text, argc: usize, envp: *const Text, envc: usize, inherit_env: int, dir: *const u8, dir_len: usize, stdin_fd: int, stdout_fd: int, stderr_fd: int, started: *i64, pgid: i64, foreground: int, terminal: int) -> i64
```

### `proc_tcgetpgrp`

```sysl
proc_tcgetpgrp() -> i64
```

### `proc_tcgetpgrp_of`

```sysl
proc_tcgetpgrp_of(fd: int) -> i64
```

### `proc_tcsetpgrp`

```sysl
proc_tcsetpgrp(pgid: i64) -> int
```

### `proc_temp_path`

```sysl
proc_temp_path(into: *u8, room: usize) -> isize
```

### `proc_total_memory`

```sysl
proc_total_memory(bytes: *u64) -> int
```

### `proc_user_account`

```sysl
proc_user_account(id: u32, into: *u8, room: usize, entry: *UserEntry) -> int
```

### `proc_user_account_named`

```sysl
proc_user_account_named(name: *const u8, len: usize, into: *u8, room: usize, entry: *UserEntry) -> int
```

### `proc_user_id`

```sysl
proc_user_id(name: *const u8, len: usize) -> i64
```

### `proc_user_name`

```sysl
proc_user_name(id: u32, into: *u8, room: usize) -> isize
```

### `proc_wait`

```sysl
proc_wait(pid: i64, started: i64, timeout_ms: i64, how: *int, value: *int) -> int
```

### `proc_wait_change`

```sysl
proc_wait_change(pid: i64, stops: int, how: *int, value: *int) -> i64
```

### `proc_wait_usage`

```sysl
proc_wait_usage(pid: i64, started: i64, timeout_ms: i64, how: *int, value: *int, usage: *Usage) -> int
```

### `vm_available`

```sysl
vm_available(free: u64, speculative: u64, file_backed: u64, purgeable: u64) -> u64
```

The pages macOS has free or can drop, from its own counts of pages: the free ones, the file-backed
ones and the purgeable ones. `free` and `file_backed` both count the `speculative` pages (read from
a file ahead of need), so they are taken off once.
