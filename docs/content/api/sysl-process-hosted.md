---
title: sysl.process.hosted
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.process.hosted
requires: "requires { libc }, requires { posix }"
---

## Index

[`proc_exec`](#proc_exec) [`proc_exit_now`](#proc_exit_now) [`proc_fork`](#proc_fork) [`proc_get_id`](#proc_get_id) [`proc_get_open_files`](#proc_get_open_files) [`proc_getpgrp`](#proc_getpgrp) [`proc_group_id`](#proc_group_id) [`proc_group_name`](#proc_group_name) [`proc_hostname`](#proc_hostname) [`proc_kill`](#proc_kill) [`proc_list`](#proc_list) [`proc_pipe`](#proc_pipe) [`proc_poll`](#proc_poll) [`proc_poll_change`](#proc_poll_change) [`proc_poll_usage`](#proc_poll_usage) [`proc_raise_open_files`](#proc_raise_open_files) [`proc_resident`](#proc_resident) [`proc_set_id`](#proc_set_id) [`proc_set_open_files`](#proc_set_open_files) [`proc_setpgid`](#proc_setpgid) [`proc_setsid`](#proc_setsid) [`proc_spawn`](#proc_spawn) [`proc_tcgetpgrp`](#proc_tcgetpgrp) [`proc_tcsetpgrp`](#proc_tcsetpgrp) [`proc_temp_path`](#proc_temp_path) [`proc_total_memory`](#proc_total_memory) [`proc_user_id`](#proc_user_id) [`proc_user_name`](#proc_user_name) [`proc_wait`](#proc_wait) [`proc_wait_change`](#proc_wait_change) [`proc_wait_usage`](#proc_wait_usage)

## Functions

### `proc_exec`

```sysl
proc_exec(path: *const u8, path_len: usize, argv: *const Text, argc: usize, envp: *const Text, envc: usize, inherit_env: int) -> int
```

### `proc_exit_now`

```sysl
proc_exit_now(code: int) -> never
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
