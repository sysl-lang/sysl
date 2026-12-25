---
title: sysl.signal.hosted
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.signal.hosted
requires: "requires { libc }, requires { posix }"
---

## Index

[`sig_arrivals`](#sig_arrivals) [`sig_disposition`](#sig_disposition) [`sig_listen`](#sig_listen) [`sig_listen_close`](#sig_listen_close) [`sig_listen_finish`](#sig_listen_finish) [`sig_listen_take`](#sig_listen_take) [`sig_raise`](#sig_raise) [`sig_send`](#sig_send) [`sig_watch`](#sig_watch)

## Functions

### `sig_arrivals`

```sysl
sig_arrivals(sig: int) -> i64
```

### `sig_disposition`

```sysl
sig_disposition(sig: int, how: int) -> int
```

### `sig_listen`

```sysl
sig_listen(sig: int) -> int
```

### `sig_listen_close`

```sysl
sig_listen_close(fd: int, sig: int) -> int
```

### `sig_listen_finish`

```sysl
sig_listen_finish(fd: int, sig: int, seen: *i64) -> i64
```

### `sig_listen_take`

```sysl
sig_listen_take(fd: int, sig: int, seen: *i64) -> i64
```

### `sig_raise`

```sysl
sig_raise(sig: int) -> int
```

### `sig_send`

```sysl
sig_send(pid: i64, sig: int) -> int
```

### `sig_watch`

```sysl
sig_watch(sig: int) -> int
```
