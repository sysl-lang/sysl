---
title: sysl.tty.hosted
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.tty.hosted
requires: "requires { libc }, requires { os }"
---

## Index

[`supply_get`](#supply_get) [`supply_restore`](#supply_restore) [`supply_save`](#supply_save) [`supply_set`](#supply_set)

## Functions

### `supply_get`

```sysl
supply_get(fd: int, into: *Mode) -> int
```

### `supply_restore`

```sysl
supply_restore(fd: int, from: *SavedMode) -> int
```

### `supply_save`

```sysl
supply_save(fd: int, into: *SavedMode) -> int
```

### `supply_set`

```sysl
supply_set(fd: int, mode: *Mode) -> int
```
