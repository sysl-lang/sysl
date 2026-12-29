---
title: sysl.threads
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.threads
summary: "Threads of execution, and the two things a program does with one: start it, and wait for it -- with the lock, the condition variable and the channel threads share things through."
requires: "requires { os }"
---

**This module asks for `os` and nothing more.** A thread is something an operating system's
scheduler gives a program, and what starts one is whatever answers the hooks of
`sysl.threads.sys` -- pthreads on a hosted target, a kernel's own `@export`s over `clone` and
`futex` on a bare one, which needs neither POSIX nor a C library. `sysl.sync` stays below it,
requiring nothing: an atomic word is something a bare machine has whether or not anything
schedules threads on it.

`sysl.posix.threads` is the same API under its older name, kept for the programs that import it.

## Answered by whatever is underneath

**Every thread is started, joined and named through the hooks** -- `sysl_thread_spawn`,
`sysl_thread_join`, `sysl_thread_self` and `sysl_thread_yield` -- and **every wait sleeps on the
futex pair**, `sysl_futex_wait` and `sysl_futex_wake`. `SleepLock`, `Mutex[T]`, `Condvar` and
`Channel[T]` are written once, here, over `sysl.sync.Atomic[u32]` and those two hooks; nothing in
them is a C type.

## The library owns the stack, and the compiler owns the thread-local storage

**`spawn` makes one allocation per thread** holding the thread's id word, its block of
`@thread_local` storage and its stack, and `join` gives it back. A program with no heap starts a
thread on storage of its own with `spawn_on`. **The thread-local block is laid out from the
program's own template** -- the `.tdata` image and the `.tbss` size the linker made, which the
compiler's link names -- so a kernel answering `sysl_thread_spawn` only writes the thread pointer.
On a hosted target the C library lays each thread's storage itself and `spawn` passes the system no
stack, pthreads taking its own.

A **domain** is a thread (`reference/memory.md § Crossing a concurrency domain`), so everything
this module starts is a new one. `spawn` hands the new thread an **address**, and what is at that
address is then shared by two threads and needs a `Mutex[T]` beside it, or an `Atomic[T]` below.
**`spawn` is marked `@crossing(arg)`**, so every count the state reaches has to be atomic and the
compiler says so at the call (`reference/memory.md § @crossing`).

## Index

[`DEFAULT_STACK`](#default_stack) [`barrier`](#barrier) [`channel`](#channel) [`current`](#current) [`scope`](#scope) [`scope_in`](#scope_in) [`spawn`](#spawn) [`spawn_on`](#spawn_on) [`stack_bounds`](#stack_bounds) [`tls_place`](#tls_place) [`tls_room`](#tls_room) [`yield_now`](#yield_now) [`Barrier`](#barrier-1) [`Channel`](#channel-1) [`Condvar`](#condvar) [`Mutex`](#mutex) [`Scope`](#scope-1) [`ScopedThread`](#scopedthread) [`ScopeSlot`](#scopeslot) [`SleepLock`](#sleeplock) [`SlotScope`](#slotscope) [`StackBounds`](#stackbounds) [`Thread`](#thread) [Display for Barrier](#display-for-barrier) [Display for Channel\[T\]](#display-for-channelt) [Display for Condvar](#display-for-condvar) [Display for Mutex\[T\]](#display-for-mutext) [Display for Scope](#display-for-scope) [Display for ScopedThread\[R\]](#display-for-scopedthreadr) [Display for ScopeSlot](#display-for-scopeslot) [Display for SleepLock](#display-for-sleeplock) [Display for SlotScope](#display-for-slotscope) [Display for Thread](#display-for-thread) [Lock for SleepLock](#lock-for-sleeplock)

## Constants

### `DEFAULT_STACK`

```sysl
const DEFAULT_STACK: usize = 65536
```

The stack `spawn` gives a thread where nothing else is asked for: 64 KiB.

## Functions

### `barrier`

```sysl
barrier(n: usize) -> &sync Barrier
```

A barrier that waits for `n` threads in each phase. A barrier of one -- or of none -- never waits,
and every caller of its `wait` is the leader.

### `channel`

```sysl
channel[T](slots: []T) -> Channel[T]
```

Builds an empty channel over storage the caller supplies.

A function rather than an associated `new`, because the element type is inferred from the slots:
`channel(slots[..])` says everything, where `Channel[int].new(…)` would say the element type twice.

**The slice is read here and not kept**: what is stored is its address and its length, so that the
channel may cross a domain. The storage has to outlive every thread that holds the channel, which is
the same contract `spawn(&body, &state)` already has with whatever `state` points at: a module-level
`static var slots`, or a local array of the scope the threads are joined in. A slice of a local array, or
an array literal, that the channel would outlive is refused where the channel leaves; storage reached
through a `Buf` or a `[]T` parameter is the caller's to keep.

### `current`

```sysl
current() -> Thread
```

The calling thread's own handle, which is what a body compares against to learn it is not the
thread that spawned it. It cannot be joined: a thread waiting for itself would wait for ever.

### `scope`

```sysl
scope[R](body: *Scope -> R) -> R
```

Runs `body` with a `Scope`, joins every thread started on it, and answers what `body` answered.

The threads may borrow anything the caller can see -- a view of its array, a struct of views --
because none of them outlives this call:

```
scope((s) ->
    s.spawn(() -> for i in 0..<half do v[i] = 1)
    s.spawn(() -> for i in half..<v.len do v[i] = 2))
```

Each thread's record, closure and answer are on the heap. A program with no heap starts its
threads with `scope_in`, on records it lays out itself.

### `scope_in`

```sysl
scope_in[R](slots: []ScopeSlot, body: *SlotScope -> R) -> R
```

Runs `body` with a scope whose thread records are `slots`, joins every thread started on it, and
answers what `body` answered. **It allocates nothing**: `slots` is the caller's storage, usually an
array in its own frame, and its length is how many threads the scope may start.

```
var slots: [2]ScopeSlot = [ScopeSlot.new(); 2]

scope_in(slots[..], (s) ->
    s.start(&work, &left)
    s.start(&work, &right))
```

### `spawn`

```sysl
spawn[T](body: *extern(@lets_out *T) -> unit, arg: *T, stack: usize = DEFAULT_STACK) -> Option[Thread]
```

Starts `body` on a new thread, with `arg` as the address it is handed.

**On a bare target the library makes the thread's storage**: one allocation of `stack` bytes plus
the thread's id word and its block of `@thread_local` storage, given back by `join`. On a hosted
target nothing is allocated: pthreads makes the thread's stack, with its guard page, and the C
library its thread-local storage. **`stack` is a request there**: the thread's stack is `stack`
rounded up to a page or the system's default, whichever is larger, so the default argument changes
nothing and a deep recursion asks for the room it needs (as Rust's `Builder::stack_size` does).

**The body is a `*extern`, not a callable** (`reference/ffi.md § A function's address`): it is
what every system's thread start takes, and a closure would have to be boxed for the new thread to
reach it. A package with an allocator is free to take a `&sync Fn` and call it from a body of its
own -- `sh.sysl.libuv`'s thread pool does, and the capture check holds such a closure to the
crossing rule capture by capture.

**`T` is inferred from the body**, so `spawn(&work, &state)` is the whole of the call. An address
is always written, `null` included -- and `null` is the one thing that cannot be, since it takes
its type from its context and the context here is the `T` being inferred.

**`@crossing(arg)` is what holds a caller to the rule about what may reach another domain.** A
`*T` is on the crossable list because *it* carries no count, which says nothing about the object at
the far end -- and the object at the far end is what the new thread gets. The annotation is what
asks the compiler to look through it, so a state holding a plain `&T` is refused here rather than
racing later.

**So `spawn` keeps `arg`**: the new thread may go on reading it after the call returns, and
nothing the caller writes later takes it back. The address of a caller's local is refused here; a
thread that borrows the caller's frame is started on `scope`, which joins it before the scope
returns (`reference/memory.md § A thread borrows a frame only inside a scope`).

**The body's parameter is `@lets_out`**, because a thread runs past the call that started it: the
body may hand what it reads through `arg` to anything -- a worker's own deque, a queue every thread
shares -- and that is no more than `arg` already promises by being kept. It still may not keep the
address itself, but the object it adopts from it with `from_raw` is its own to keep. An unmarked body stands where a `@lets_out` one is asked for, so `&work` of a plain
`work(s: *State)` is the whole of the call either way
(`reference/types.md § What the callable reads may outlive the call`).

### `spawn_on`

```sysl
spawn_on[T](stack: []u8, body: *extern(@lets_out *T) -> unit, arg: *T) -> Option[Thread]
```

Starts `body` on a new thread whose storage is `stack`, which the program owns.

What a program with no heap writes: the slice holds the thread's id word, its block of
`@thread_local` storage and, in what is left, its stack -- so it has to outlive the thread, which is
the contract `spawn(&body, &state)` already has with whatever `state` points at. A module-level
`static var` of bytes, or a local of a `main` that joins before it returns, is the usual owner.

It answers `None` where the slice leaves no stack once the word and the thread-local block are
laid in it, and where the system would not start the thread. On a hosted target the stack is handed
to pthreads, which asks for at least its `PTHREAD_STACK_MIN` -- 16 KiB on macOS, 128 KiB under glibc
on aarch64 -- and is trimmed to whole 16 KiB pages first.

### `stack_bounds`

```sysl
stack_bounds() -> Option[StackBounds]
```

The bounds of the stack the calling thread is running on, or `None` where they are not known.

What a program that recurses as deeply as its input asks -- an interpreter, a parser -- compares the
address of a local with, to stop while there is room to say so:

```sysl
import sysl.threads.stack_bounds

val limit = stack_bounds().unwrap().low + 65536
var here: u8 = 0

println(usize(&here) > limit)
```

It answers for **any** thread: the main one, one `spawn` started, and one C made that called in. A
thread on storage the program gave it (`spawn_on`) is answered that storage, less the thread's own
word and what trimming to whole pages took.

**On a fiber's own stack the answer is `None`** (`sysl.fiber`), and so it is on any stack the system
did not give the thread, a signal handler's own among them: the system knows the thread's stack and
not the one it was switched to, so the answer is given only where the caller is running inside it. A
fiber's own bounds are its `Stack`'s `low()` and `high()`, which whoever started it holds.

**The main thread's stack is as large as its limit allows when this is called** (`ulimit -s`). On
Linux it is grown as it is used, so an unlimited one reaches down to the nearest mapping there is
now, and one made later may come closer.

The bounds of a thread do not move while it runs, that apart, so a program asks once per thread and
keeps the answer: on Linux the main thread's is read out of `/proc`. On a target with no C library
the program answers `sysl_thread_stack` itself (`sysl.threads.sys`).

### `tls_place`

```sysl
tls_place(room: []u8) -> Option[*u8]
```

Lays one thread's block of `@thread_local` storage out in `room` -- the template's initialized
bytes copied, the rest zeroed -- and answers the value the thread pointer holds while that thread
runs.

`Some(null)` where there is nothing to lay: the program has no thread-local storage, or the target
is hosted and the C library lays it. `None` where `room` is smaller than `tls_room()`.

**The layout is the processor's ABI for local-exec access, at the offsets the linker computed**: on
AArch64 the pointer is the start of a 16-byte control block the storage follows at its alignment; on
x86-64 the storage ends at the pointer, whose first word holds its own address; elsewhere the
storage starts at the pointer. The pointer is aligned to the storage's alignment in each.

### `tls_room`

```sysl
tls_room() -> usize
```

How many bytes one thread's block of `@thread_local` storage needs, slack for its alignment
included -- zero where the program has none, and **always zero on a hosted target**, where the C
library lays each thread's block down itself.

It is what a program running a thread `spawn` did not start -- its first one, on a bare target --
sets aside before laying the block with `tls_place`.

### `yield_now`

```sysl
yield_now() -> bool
```

Offers the processor to whatever else is ready to run, and answers whether the system took it.

This is a **hint**, not a wait: a thread that yields is still runnable and may be given the
processor straight back.

## Types

### `Barrier`

```sysl
struct Barrier
    private n: usize
    private arrived: Atomic[usize]
    private phase: Atomic[u32]
    private sleepers: Atomic[u32]
```

A meeting point for a fixed number of threads: each `wait` holds its caller until that many have
arrived, then all of them go on together.

It can be met again at once -- the threads that leave one phase may arrive at the next before the
slowest has woken from the last -- because a wait watches the phase it arrived in, not the count.
**Exactly one of each phase's waiters is told it is the leader**: the one whose arrival completed
the phase, and the one a program has do the work between phases that only one thread should do.

**An early arrival spins first and sleeps only after that.** It watches the phase word for about
as long as going to sleep and being woken would have cost -- where the others are close behind,
which is what a barrier between rounds of evenly divided work usually sees, they arrive while it
is still watching and nobody makes a system call -- and then sleeps on that same word, so a long
wait, or more threads than cores, does not burn a core waiting.

It is shared as a `&sync Barrier`, which is what `barrier` answers, so a scoped thread captures it
as it would any other atomically counted object.

| Member | Signature | Description |
|---|---|---|
| `wait` | `wait(*self) -> bool` | Holds the caller until `n` threads, this one included, have called `wait` in this phase, and answers whether this caller is the phase's leader: `true` for exactly one of them. |

### `Channel`

```sysl
struct Channel[T]
    private lock: SleepLock
    private has_room: Condvar
    private has_value: Condvar
    private ring: Ring[T]
    private closed: i32
```

A bounded queue two threads hand values across, and the one place the language's rule about what
may leave a concurrency domain is enforced on a *value* rather than on an address
(`library/sync.md`, `reference/memory.md § Crossing a concurrency domain`).

**It is what `Thread.join` says it does not have.** Everything else in this module shares by
*address*: `spawn` hands the new thread a `*T`, `Mutex[T]` hands a holder a `*T`, and what crosses
is a pointer whose far end both threads are looking at. A channel is the other shape — a value
goes in on one thread and comes out on another, and the two are never looking at one object.

**The storage is the caller's, which is this module's house style rather than a limitation.**
`Mutex[T]` wraps a value the caller built and `spawn` takes an address the caller has; a channel
takes the slots. What that buys is that the type needs no allocator, so a channel is available to a
program that has given the heap up, and its capacity is a number the program chose.

```
var slots: [8]int = [0; 8]
var ch = channel(slots[..])

spawn(&producer, &ch)

loop
    ch.receive() match
        Some(v) -> println(v)
        None -> break
```

**A waiter spins first and sleeps only after that**: a full `send` waits on one `Condvar` and an
empty `receive` on the other, each woken by the transfer that makes room or brings a value, and both
woken by `close`. It watches for that transfer for about as long as a sleep and a wake would cost --
where the other side is running, which is what a pipeline of busy threads sees, the hand-over
happens while it watches and nobody makes a system call -- and then sleeps, so a long wait, or more
threads than cores, does not burn a core waiting.

**A view goes in as a copy.** `send` and `try_send` are `@crossing(value)`, and a value crossing by
value is a copy, so a `[]u8`, a
`string`, a `[][]u8` or a struct holding views is copied at the call into storage of its own, at
every depth, and the receiver is handed bytes nothing on the sending side still reaches
(`reference/memory.md § Crossing a concurrency domain`). The sender may go on writing to what it
sent. The copy allocates, so a module that gave the allocator up sends values with no view in them.

**So a channel may be shared whatever it carries, so long as that may be handed over**: no two
domains ever reach one value in it at once, so `T` is asked to be `Send`, not `Share`, and a
`&sync Channel[[]u8]` or `&sync Channel[string]` is shared as freely as one of `int`.

| Member | Signature | Description |
|---|---|---|
| `capacity` | `capacity(*self) -> usize` | How many values the channel can hold at once, which is the storage it was given. |
| `len` | `len(*self) -> usize` | How many values are waiting to be taken. |
| `is_closed` | `is_closed(*self) -> bool` | Whether `close` has been called. |
| `close` | `close(*self)` | Stops the channel taking anything further, and lets every waiter go. |
| `send` | `send(*self, value: T) -> bool` | Puts a value in, waiting while the channel is full, and answers whether it went in. |
| `try_send` | `try_send(*self, value: T) -> bool` | Puts a value in if there is room, and answers whether it went. |
| `receive` | `receive(*self) -> Option[T]` | Takes a value out, waiting while the channel is empty. |
| `try_receive` | `try_receive(*self) -> Option[T]` | Takes a value out if there is one, and answers nothing where there is not. |

### `Condvar`

```sysl
struct Condvar
    private seq: Atomic[u32]
    private sleepers: Atomic[u32]
```

A place for threads to sleep until another says something has changed: a condition variable.

**It is a sequence number**, bumped by every `notify_one` and `notify_all`. A waiter reads the number
while it still holds the lock, lets the lock go, and sleeps in `sysl_futex_wait` only while the
number is still the one it read -- so a notification sent between the release and the sleep changes
the number, the futex finds it changed, and the waiter does not sleep through it. That is the whole
of what makes a condition variable correct, and it needs no queue of its own.

**A notification with nobody asleep makes no system call.** A waiter counts itself before it lets
the lock go, and a notifier calls `sysl_futex_wake` only where the count is not zero, so a producer
that notifies on every item costs one atomic add while its consumer is busy.

**A waiter sleeps at once; it does not spin.** It has just let the lock go, and what it waits for
is the work of a thread that has to take that lock first -- of no length the condition variable can
know. A spinning waiter would also see every notification, so `notify_one` would rouse every
spinner to fight over the lock.

**A wait can end with nothing having changed** -- a spurious wake, a notification meant for another
waiter -- so the condition is always re-checked in a loop, as with every condition variable:

```
val state = m.lock_raw()

while !state.ready
    cv.wait(&m)

m.unlock_raw()
```

| Member | Signature | Description |
|---|---|---|
| `new` | `new() -> Condvar` | A condition variable nobody is waiting on. |
| `wait` | `wait[T](*self, m: *Mutex[T])` | Releases `m`, which the caller holds, sleeps until notified, and takes `m` again before answering. |
| `wait_for` | `wait_for[T](*self, m: *Mutex[T], ns: i64) -> bool` | `wait`, for at most `ns` nanoseconds: answers `false` where the time ran out first. |
| `wait_raw` | `wait_raw(*self, l: *SleepLock)` | `wait` over a bare `SleepLock`, which the caller holds. |
| `notify_one` | `notify_one(*self)` | Wakes one waiter, if there is one. |
| `notify_all` | `notify_all(*self)` | Wakes every waiter. |

### `Mutex`

```sysl
struct Mutex[T]
    private inner: Guarded[SleepLock, T]
```

Mutual exclusion that **owns what it protects**, which is the difference `library/threads.md §
Mutex[T]` draws against `SpinLock`.

A spinlock is a flag beside the data and what the data is stays the programmer's to remember. This
holds the `T`, and both of its fields are private -- so there is no way to reach the value that
does not go through the lock, and no way to build one that skips the free state.

**`with` is the way in**: it takes the lock, hands a closure the address of the value, and releases
the lock when the closure returns. A closure borrows what it is handed for the call, so the compiler
holds it to letting the address go -- storing it, or passing it to something that keeps it, is
refused, which is the one mistake a returned address could not prevent: using it after the release.

```
m.with((n) -> *n += 1)
```

`lock_raw` and `unlock_raw` are the hold a block cannot express -- taken in one function and
released in another, or held across a `Condvar.wait`. Nothing ties their address to the hold,
which is what the name says.

**`@guards(value)` is what lets one cross into a `&sync`** whatever it holds (`reference/memory.md §
A guarded value crosses with its lock`): sharing the lock does not share the value, and what leaves
through `with` or `try_with` is held to the `&sync` rule instead -- an `int` or a `.copy()` of a
string, not the `Map` or a string still sharing the guarded one's count.

**The lock is a `SleepLock`, written in sysl over an `Atomic[u32]` and the futex hooks**, not a
`pthread_mutex_t`: a caller-allocated C struct's size is in a header and differs between libcs on
one platform, and the futex is what every system that has threads has underneath its own mutex. A
waiter sleeps; it neither spins nor yields.

**Underneath it is a `sysl.sync.Guarded[SleepLock, T]`** -- the record-and-its-own-lock every lock
shares -- so the two are one implementation and lay out alike. `Mutex[T]` is the name a hosted
program reaches for, and the one that picks the lock for it.

| Member | Signature | Description |
|---|---|---|
| `new` | `const new(value: T) -> Mutex[T]` | Builds a free lock around a value. |
| `with` | `with[R](*self, body: *T -> R) -> R` | Takes the lock, waiting until it is free, runs `body` with the address of what it protects, releases the lock, and answers what `body` answered. |
| `try_with` | `try_with[R](*self, body: *T -> R) -> Option[R]` | The same, if the lock is free: `Some` of what `body` answered, or `None` without waiting. |
| `lock_raw` | `lock_raw(*self) -> *T` | Takes the lock, waiting until it is free, and answers the address of what it protects. |
| `try_lock_raw` | `try_lock_raw(*self) -> Option[*T]` | Takes the lock if it is free, and answers what it protects where it did. |
| `unlock_raw` | `unlock_raw(*self)` | Releases the lock a `lock_raw` or `try_lock_raw` took. |

### `Scope`

```sysl
struct Scope
    private jobs: Mutex[Buf[&sync Job]]
```

The handle `scope` lends its body, through which the body starts threads that may borrow the
caller's frame.

**Every thread started through it is joined before `scope` returns**, whichever way the body
ends: by running off its end or by an early `return`, which leaves the body's closure and lands
back in `scope` like any other answer. A trap or a `panic` ends the whole program -- sysl does not
unwind -- so no thread outlives the frame it borrows on that path either.

The body is lent the scope as a `*Scope` for the call, so the compiler refuses storing it anywhere
that outlives the body (`reference/memory.md § A borrowed pointer cannot escape`). A scoped thread
may be handed it and start threads of its own on it; those are joined by the same `scope` call.

| Member | Signature | Description |
|---|---|---|
| `spawn` | `spawn[R](*self, f: &sync Fn() -> R) -> ScopedThread[R]` | Starts `f` on a thread of its own, and answers the handle that waits for it and carries back what `f` answered. |

### `ScopedThread`

```sysl
struct ScopedThread[R]
    private joiner: &sync Joiner
    private out: &sync Out[R]
```

A thread started by `Scope.spawn`, and the value its closure answers.

It holds the thread's joiner and the slot its answer is left in, and nothing of the closure, which
stays in the scope's own list -- so a handle is as plain to keep as the value it carries back. Copying
one copies the handle, and it may be handed to another scoped thread; joining any copy waits for the
one thread. Joining **is** checked here, unlike `Thread.join`: the scope does not join a thread that
is already joined, and a second join of a handle whose answer is `Share` -- an `int`, a tuple of
scalars, a `&sync T` -- answers the same value again without waiting.

**An answer that is not `Share` is moved out by the first join** -- a `string`, a `Buf`, a `&T`, a
struct or `Option` holding one. The thread has ended, so the slot is its one owner, and the join
hands that ownership over whole: no count is taken, and nothing is left behind for another domain
to touch. A second join of such a handle stops the program with a message, since the value it would
answer now belongs to whoever joined first.

| Member | Signature | Description |
|---|---|---|
| `join` | `join(self) -> R` | Waits for the thread to finish, and answers what its closure answered. |
| `is_finished` | `is_finished(self) -> bool` | Whether the thread's closure has answered, without waiting for it. |

### `ScopeSlot`

```sysl
struct ScopeSlot
    private joiner: Joiner
    private room: []u8
```

One thread's record for `scope_in`, in storage the caller lays out: an array of them is the
scope's whole capacity.

```
var slots: [4]ScopeSlot = [ScopeSlot.new(); 4]
```

| Member | Signature | Description |
|---|---|---|
| `new` | `new() -> ScopeSlot` | A free slot, whose thread runs on the stack the system makes for it: what a hosted program writes. |
| `on` | `on(stack: []u8) -> ScopeSlot` | A free slot whose thread runs on `stack`: its id word, its block of `@thread_local` storage and, in what is left, its stack, as `spawn_on` lays them out. |

### `SleepLock`

```sysl
struct SleepLock
    private state: Atomic[u32]
```

A lock that sleeps, and guards nothing of its own: the classic three-state futex lock.

**The word is zero when free, one when held, and two when held with a thread asleep on it**, so an
uncontended `lock` and `unlock` are one atomic operation each and never reach the system, and only
an `unlock` that may have a sleeper to wake calls `sysl_futex_wake`. A waiter sleeps in
`sysl_futex_wait` rather than spinning or yielding, so a contended lock costs nothing while it waits.
Spinning first loses for this lock: with short sections the holder takes it again while the others
sleep, and waiters watching the word would fight the holder for it instead.

It is what `Mutex[T]` and `Channel[T]` are built on, and it is public for the hold neither of them
expresses: a lock beside data the program names itself, as `SpinLock` is, for code that may sleep.
It implements `sysl.sync.Lock`, so `Guarded[SleepLock, T]` is a record with a sleeping lock of its
own.

| Member | Signature | Description |
|---|---|---|
| `new` | `const new() -> SleepLock` | A free lock. |
| `lock` | `lock(*self)` | Takes the lock, sleeping until it is free. |
| `try_lock` | `try_lock(*self) -> bool` | Takes the lock if it is free, and answers whether it did. |
| `unlock` | `unlock(*self)` | Releases the lock, waking one sleeper where there may be one. |

### `SlotScope`

```sysl
struct SlotScope
    private slots: []ScopeSlot
    private used: Atomic[usize]
```

The handle `scope_in` lends its body: a scope whose records are the caller's slots, so that starting
a thread on it allocates nothing.

Every thread started through it is joined before `scope_in` returns, on every way the body leaves,
exactly as for `Scope`.

| Member | Signature | Description |
|---|---|---|
| `start` | `start[T](*self, body: *extern(*T) -> unit, arg: *T)` | Starts `body` on a thread of its own in the next free slot, handing it `arg`, which may be the address of the caller's local: the thread is joined before the `scope_in` call that lent `self` returns, which is the promise `@scoped(arg)` writes. |

### `StackBounds`

```sysl
struct StackBounds
    low: usize
    size: usize
```

Where a thread's stack is, as `stack_bounds` answers it.

| Member | Signature | Description |
|---|---|---|
| `high` | `high(self) -> usize` | The address just past the stack's highest byte. |

### `Thread`

```sysl
struct Thread
    id: u64
    private word: *u64
    private room: *Room
```

A thread that has been started, and may be waited for.

It is a handle rather than the thread: copying one copies the handle, and joining either copy
joins the one thread. Joining **twice** is not checked here -- the second join would give the
thread's storage back a second time -- for the reason `SpinLock.unlock` gives about the releasing
thread: the word it would take to notice is paid by every correct program. A thread never joined
keeps its storage for the rest of the program.

| Member | Signature | Description |
|---|---|---|
| `join` | `join(self) -> bool` | Waits for the thread to finish, and answers whether it was waited for. |

## Implementations

### Display for Barrier

```sysl
impl Display for Barrier
```

A barrier shows as how many threads it waits for, `Barrier(n: 4)`: the counters beside that change
under the reader.

### Display for Channel\[T\]

```sysl
impl[T] Display for Channel[T]
```

A channel shows as its name: what it holds may be read only under its lock, which a rendering does
not take.

### Display for Condvar

```sysl
impl Display for Condvar
```

A condition variable shows as its name: its counters change under the reader and mean nothing out
of their protocol.

### Display for Mutex\[T\]

```sysl
impl[T] Display for Mutex[T]
```

A mutex shows as its name: what it protects may be read only under the lock, which a rendering
does not take, so it is not shown.

### Display for Scope

```sysl
impl Display for Scope
```

A scope shows as its name: the threads it waits for are behind its lock.

### Display for ScopedThread\[R\]

```sysl
impl[R] Display for ScopedThread[R]
```

A scoped thread shows as its name: its answer is behind a lock until it is joined.

### Display for ScopeSlot

```sysl
impl Display for ScopeSlot
```

A slot shows as how many bytes of room it lends a thread, `ScopeSlot(room: 4096)`, rather than as
the bytes.

### Display for SleepLock

```sysl
impl Display for SleepLock
```

A lock shows as its name. Its state word is the lock's own business and changes under the reader.

### Display for SlotScope

```sysl
impl Display for SlotScope
```

A slot scope shows as how many slots it has, `SlotScope(slots: 4)`, rather than as their storage.

### Display for Thread

```sysl
impl Display for Thread
```

A thread shows as its id, `Thread(id 4242)`: the word and storage beside it are `join`'s to give
back, not text of its own.

### Lock for SleepLock

```sysl
impl Lock for SleepLock
```
