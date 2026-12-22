---
title: sysl.fs.hosted
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.fs.hosted
requires: "requires { libc }, requires { os }"
---

## Index

[`supply_access`](#supply_access) [`supply_advise`](#supply_advise) [`supply_chdir`](#supply_chdir) [`supply_chmod`](#supply_chmod) [`supply_chown`](#supply_chown) [`supply_close`](#supply_close) [`supply_closedir`](#supply_closedir) [`supply_dir_open`](#supply_dir_open) [`supply_fchmod`](#supply_fchmod) [`supply_fstat`](#supply_fstat) [`supply_ftruncate`](#supply_ftruncate) [`supply_full_sync`](#supply_full_sync) [`supply_getcwd`](#supply_getcwd) [`supply_getxattr`](#supply_getxattr) [`supply_lchown`](#supply_lchown) [`supply_link`](#supply_link) [`supply_listxattr`](#supply_listxattr) [`supply_lock`](#supply_lock) [`supply_lock_now`](#supply_lock_now) [`supply_map`](#supply_map) [`supply_map_shared`](#supply_map_shared) [`supply_mkdir`](#supply_mkdir) [`supply_mkdir_beneath`](#supply_mkdir_beneath) [`supply_msync`](#supply_msync) [`supply_non_blocking`](#supply_non_blocking) [`supply_open`](#supply_open) [`supply_open_beneath`](#supply_open_beneath) [`supply_opendir`](#supply_opendir) [`supply_page_size`](#supply_page_size) [`supply_pread`](#supply_pread) [`supply_pwrite`](#supply_pwrite) [`supply_read`](#supply_read) [`supply_readdir`](#supply_readdir) [`supply_readlink`](#supply_readlink) [`supply_realpath`](#supply_realpath) [`supply_removexattr`](#supply_removexattr) [`supply_rename`](#supply_rename) [`supply_rename_beneath`](#supply_rename_beneath) [`supply_rename_no_replace`](#supply_rename_no_replace) [`supply_rename_no_replace_beneath`](#supply_rename_no_replace_beneath) [`supply_rmdir`](#supply_rmdir) [`supply_rmdir_beneath`](#supply_rmdir_beneath) [`supply_seek`](#supply_seek) [`supply_set_modified`](#supply_set_modified) [`supply_set_times`](#supply_set_times) [`supply_setxattr`](#supply_setxattr) [`supply_space`](#supply_space) [`supply_stat`](#supply_stat) [`supply_stat_beneath`](#supply_stat_beneath) [`supply_symlink`](#supply_symlink) [`supply_sync`](#supply_sync) [`supply_sync_data`](#supply_sync_data) [`supply_temp_dir`](#supply_temp_dir) [`supply_temp_file`](#supply_temp_file) [`supply_temp_root`](#supply_temp_root) [`supply_truncate`](#supply_truncate) [`supply_unlink`](#supply_unlink) [`supply_unlink_beneath`](#supply_unlink_beneath) [`supply_unmap`](#supply_unmap) [`supply_watch_add`](#supply_watch_add) [`supply_watch_close`](#supply_watch_close) [`supply_watch_open`](#supply_watch_open) [`supply_watch_read`](#supply_watch_read) [`supply_watch_remove`](#supply_watch_remove) [`supply_write`](#supply_write)

## Functions

### `supply_access`

```sysl
supply_access(path: *const u8, len: usize, how: int) -> int
```

### `supply_advise`

```sysl
supply_advise(at: *u8, len: usize, advice: int) -> int
```

### `supply_chdir`

```sysl
supply_chdir(path: *const u8, len: usize) -> int
```

### `supply_chmod`

```sysl
supply_chmod(path: *const u8, len: usize, mode: u32) -> int
```

### `supply_chown`

```sysl
supply_chown(path: *const u8, len: usize, owner: u32, group: u32) -> int
```

### `supply_close`

```sysl
supply_close(fd: int) -> int
```

### `supply_closedir`

```sysl
supply_closedir(dir: usize) -> int
```

### `supply_dir_open`

```sysl
supply_dir_open(path: *const u8, len: usize, fd: *int) -> int
```

### `supply_fchmod`

```sysl
supply_fchmod(fd: int, mode: u32) -> int
```

### `supply_fstat`

```sysl
supply_fstat(fd: int, out: *Stat) -> int
```

### `supply_ftruncate`

```sysl
supply_ftruncate(fd: int, length: long) -> int
```

### `supply_full_sync`

```sysl
supply_full_sync(fd: int) -> int
```

### `supply_getcwd`

```sysl
supply_getcwd(into: *u8, room: usize, got: *usize) -> int
```

### `supply_getxattr`

```sysl
supply_getxattr(path: *const u8, len: usize, name: *const u8, name_len: usize, follow: int, into: *u8, room: usize, got: *usize) -> int
```

### `supply_lchown`

```sysl
supply_lchown(path: *const u8, len: usize, owner: u32, group: u32) -> int
```

### `supply_link`

```sysl
supply_link(existing: *const u8, existing_len: usize, fresh: *const u8, fresh_len: usize) -> int
```

### `supply_listxattr`

```sysl
supply_listxattr(path: *const u8, len: usize, follow: int, into: *u8, room: usize, got: *usize) -> int
```

### `supply_lock`

```sysl
supply_lock(fd: int, how: int) -> int
```

### `supply_lock_now`

```sysl
supply_lock_now(fd: int, how: int) -> int
```

### `supply_map`

```sysl
supply_map(fd: int, len: usize, at: **u8) -> int
```

### `supply_map_shared`

```sysl
supply_map_shared(fd: int, len: usize, at: **u8) -> int
```

### `supply_mkdir`

```sysl
supply_mkdir(path: *const u8, len: usize, mode: u32) -> int
```

### `supply_mkdir_beneath`

```sysl
supply_mkdir_beneath(dir: int, path: *const u8, len: usize, mode: u32) -> int
```

### `supply_msync`

```sysl
supply_msync(at: *u8, len: usize, wait: int) -> int
```

### `supply_non_blocking`

```sysl
supply_non_blocking(fd: int, on: int) -> int
```

### `supply_open`

```sysl
supply_open(path: *const u8, len: usize, flags: u32, mode: u32, fd: *int) -> int
```

### `supply_open_beneath`

```sysl
supply_open_beneath(dir: int, path: *const u8, len: usize, flags: u32, mode: u32, fd: *int) -> int
```

### `supply_opendir`

```sysl
supply_opendir(path: *const u8, len: usize, dir: *usize) -> int
```

### `supply_page_size`

```sysl
supply_page_size() -> usize
```

### `supply_pread`

```sysl
supply_pread(fd: int, into: *u8, room: usize, offset: long, got: *usize) -> int
```

### `supply_pwrite`

```sysl
supply_pwrite(fd: int, from: *const u8, len: usize, offset: long, put: *usize) -> int
```

### `supply_read`

```sysl
supply_read(fd: int, into: *u8, room: usize, got: *usize) -> int
```

### `supply_readdir`

```sysl
supply_readdir(dir: usize, into: *u8, room: usize, got: *usize) -> int
```

### `supply_readlink`

```sysl
supply_readlink(path: *const u8, len: usize, into: *u8, room: usize, got: *usize) -> int
```

### `supply_realpath`

```sysl
supply_realpath(path: *const u8, len: usize, into: *u8, room: usize, got: *usize) -> int
```

### `supply_removexattr`

```sysl
supply_removexattr(path: *const u8, len: usize, name: *const u8, name_len: usize, follow: int) -> int
```

### `supply_rename`

```sysl
supply_rename(from: *const u8, from_len: usize, to: *const u8, to_len: usize) -> int
```

### `supply_rename_beneath`

```sysl
supply_rename_beneath(dir: int, from: *const u8, from_len: usize, to: *const u8, to_len: usize) -> int
```

### `supply_rename_no_replace`

```sysl
supply_rename_no_replace(from: *const u8, from_len: usize, to: *const u8, to_len: usize) -> int
```

### `supply_rename_no_replace_beneath`

```sysl
supply_rename_no_replace_beneath(dir: int, from: *const u8, from_len: usize, to: *const u8, to_len: usize) -> int
```

### `supply_rmdir`

```sysl
supply_rmdir(path: *const u8, len: usize) -> int
```

### `supply_rmdir_beneath`

```sysl
supply_rmdir_beneath(dir: int, path: *const u8, len: usize) -> int
```

### `supply_seek`

```sysl
supply_seek(fd: int, offset: long, whence: int, at: *long) -> int
```

### `supply_set_modified`

```sysl
supply_set_modified(path: *const u8, len: usize, micros: long) -> int
```

### `supply_set_times`

```sysl
supply_set_times(path: *const u8, len: usize, follow: int, accessed: long, modified: long, given: int) -> int
```

### `supply_setxattr`

```sysl
supply_setxattr(path: *const u8, len: usize, name: *const u8, name_len: usize, value: *const u8, value_len: usize, follow: int) -> int
```

### `supply_space`

```sysl
supply_space(path: *const u8, len: usize, total: *u64, free: *u64, available: *u64) -> int
```

### `supply_stat`

```sysl
supply_stat(path: *const u8, len: usize, follow: int, out: *Stat) -> int
```

### `supply_stat_beneath`

```sysl
supply_stat_beneath(dir: int, path: *const u8, len: usize, out: *Stat) -> int
```

### `supply_symlink`

```sysl
supply_symlink(target: *const u8, target_len: usize, link: *const u8, link_len: usize) -> int
```

### `supply_sync`

```sysl
supply_sync(fd: int) -> int
```

### `supply_sync_data`

```sysl
supply_sync_data(fd: int) -> int
```

### `supply_temp_dir`

```sysl
supply_temp_dir(prefix: *const u8, len: usize, into: *u8, room: usize, got: *usize) -> int
```

### `supply_temp_file`

```sysl
supply_temp_file(prefix: *const u8, len: usize, into: *u8, room: usize, got: *usize, fd: *int) -> int
```

### `supply_temp_root`

```sysl
supply_temp_root(into: *u8, room: usize, got: *usize) -> int
```

### `supply_truncate`

```sysl
supply_truncate(path: *const u8, len: usize, length: long) -> int
```

### `supply_unlink`

```sysl
supply_unlink(path: *const u8, len: usize) -> int
```

### `supply_unlink_beneath`

```sysl
supply_unlink_beneath(dir: int, path: *const u8, len: usize) -> int
```

### `supply_unmap`

```sysl
supply_unmap(at: *u8, len: usize) -> int
```

### `supply_watch_add`

```sysl
supply_watch_add(handle: usize, path: *const u8, len: usize) -> int
```

### `supply_watch_close`

```sysl
supply_watch_close(handle: usize) -> int
```

### `supply_watch_open`

```sysl
supply_watch_open(handle: *usize) -> int
```

### `supply_watch_read`

```sysl
supply_watch_read(handle: usize, into: *u8, room: usize, more: *i32) -> isize
```

### `supply_watch_remove`

```sysl
supply_watch_remove(handle: usize, id: int) -> int
```

### `supply_write`

```sysl
supply_write(fd: int, from: *const u8, len: usize, put: *usize) -> int
```
