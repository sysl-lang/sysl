---
title: sysl.threads
summary: Starting a thread, waiting for one, and the lock, condition variable and channel above the spinlock — the half of concurrency that needs a scheduler.
weight: 80
---

**Every declaration in `sysl.threads`, with its signature:** [the generated API page](/api/sysl-threads/#index). This page is the argument — what the module is for, and how its pieces fit; that one is the list.

`sysl.threads` is where the capability lands. Everything on the [`sysl.sync`](/library/sync/) page is
reachable from a module that has given up its allocator and its operating system; nothing here is,
because creating a thread needs a scheduler underneath it.

```sysl
@no_os

import sysl.sync.*
import sysl.threads.spawn

var a = Atomic(0)

println(a.load())
```

```error
this reaches 'sysl.threads', which requires 'os', and this module declared 'no os'
```

Note where that lands: **at the import**, not at the call. A capability a module has given up decides
which modules exist for it, so a program that cannot spawn is a program whose author never sees the
name — and the `sysl.sync` import on the line above is untouched, which is the split working exactly
as it is meant to.

The module asks for an operating system and **nothing more** — not POSIX, not a C library:

```
module sysl.threads
@requires(os)
```

**A thread is something a scheduler gives a program, and what starts one is whatever answers the
hooks** of `sysl.threads.sys`, as `sysl.fs` reaches files through `sysl.fs.sys`. On a hosted target the
library answers them itself, over pthreads and the platform's futex; on a target with no C library a
kernel answers them with an `@export` each, over its own `clone` and `futex` — see [On a target with
no C library](#on-a-target-with-no-c-library). `sysl.posix.threads` is the same API under the name it
had when it was pthreads by symbol, kept for the programs that import it.

| name | what it is |
|---|---|
| `spawn(body, arg)` | starts a thread, answering `Option[Thread]` |
| `spawn_on(stack, body, arg)` | the same, on storage the program owns |
| `Thread.join` | waits for one, answering whether it waited |
| `scope(body)`, `Scope.spawn(f)` | threads that borrow the caller's frame, all joined before `scope` returns |
| `ScopedThread[R].join` | waits for a scoped thread, answering what its closure answered |
| `scope_in(slots, body)`, `SlotScope.start(&body, arg)` | the same, on `ScopeSlot` records the caller lays out, allocating nothing |
| `barrier(n)`, `Barrier.wait` | `n` threads meeting phase by phase, one leader each phase |
| `current()` | the calling thread's own handle |
| `stack_bounds()` | where the running thread's stack is, answering `Option[StackBounds]` |
| `yield_now()` | offers the processor away — a hint, not a wait |
| `SleepLock` | a sleeping lock that guards nothing of its own, and implements `sysl.sync.Lock` |
| `Mutex[T]` | mutual exclusion that owns what it protects |
| `Guarded[SleepLock, T]` | one record with a lock of its own, for a table locked record by record (`sysl.sync`) |
| `Condvar` | sleeping until another thread says something changed |
| `Channel[T]` | a bounded queue two threads hand values across |
| `tls_room()`, `tls_place(room)` | one thread's block of `@thread_local` storage, laid by hand |

## `spawn` takes an address, not a callable

```sysl
import sysl.threads.*

struct Job
    input: i32
    output: i32

square(j: *Job)
    j.output = j.input * j.input

var job = Job(12, 0)
var t = spawn(&square, &job).unwrap()

t.join()

println(job.input, job.output)
```

```output
12 144
```

`&square` is the address of a named function, and the parameter's type is
`*extern(@lets_out *T) -> unit` — C's own shape, because what is underneath is a system's thread
start: `pthread_create` on a hosted target, a kernel's `clone` on a bare one. The
[`@lets_out`](/reference/types/#what-the-callable-reads-may-outlive-the-call-lets_out) says the body
may hand on what it reads through its argument, as a thread that runs past its start may well do; a
body that does not, like `square`, stands there all the same. **A closure will not do**, and the refusal is
worth seeing in both of the ways a reader will hit it. Written bare, the argument has nothing to
infer its parameter type from, because `T` is what is being inferred:

```sysl
import sysl.sync.*
import sysl.threads.*

var counter = Atomic(0)
var c = spawn(a -> a.add(1), &counter)

println(c.is_some())
```

```error
'a' has no type here — nothing says what this closure takes, so write it
```

Write the type in and the real mismatch surfaces:

```sysl
import sysl.sync.*
import sysl.threads.*

var counter = Atomic(0)
var c = spawn((a: *Atomic[i32]) -> a.add(1), &counter)

println(c.is_some())
```

```error
'body' of 'sysl.threads.spawn' is *extern(@lets_out *Atomic[int]) -> unit, but a closure was given
```

Two reasons, and neither is a limitation waiting to be lifted. A closure would have to be **boxed**
for the new thread to reach it, which needs an allocator this module could otherwise do without; and
its **captures** would be values crossing a domain boundary through a box whose shape says nothing
about what is in it. The address of a named function has neither problem, and what travels beside it
is an ordinary parameter — which is what lets the crossing rule be asked at all.

### A body with nothing to read is passed `null`

`spawn` is generic in what the body reads, so `T` is inferred from the body and the `ptr_cast` to
C's shape happens once, inside. A body with nothing of its own writes `null`, and the type it would
otherwise have had to invent is one the *body's* own signature already gave:

```sysl
import sysl.threads.*

quiet(state: *int)
    println("nothing to read")

spawn(&quiet, null).unwrap().join()
```

```output
nothing to read
```

`null` has no type of its own, so at a parameter still being solved it is set aside until the
arguments that have one are read — here the `&quiet`, whose `*extern(*int) -> unit` says `T` is
`int`. It is refused only where *nothing* says: a call with no other argument to read is an error
asking for the type rather than a guess.

### `join` does not carry the result back

It answers a `bool` — whether it waited — and nothing else. That is the crossing rule rather than an
oversight: **a result coming out of another domain is a value crossing a boundary**, which is what a
[channel](#channelt) is for. So a body that has something to say writes it through the address it was
given, or sends it, which is what the `Job` above does. A [scoped thread](#scoped-threads) is the
exception, because its scope holds the caller until it is joined: its `join` answers the closure's value.

The `Thread` value is a **handle rather than the thread**. Copying one copies the handle, and
joining either copy joins the one thread; joining **twice** is not checked — the second join would give
the thread's storage back a second time — for the same reason `SpinLock.unlock` checks nothing: the
word it would take to notice is paid by every correct program. A thread never joined keeps its storage
for the rest of the program. The `id` field is public: the `pthread_t` on a hosted target, which a
program can hand to a POSIX call this module does not wrap, and the kernel's thread id on a bare one.

### The library owns the stack

**`spawn` makes one allocation per thread** — its id word, its block of `@thread_local` storage, and
its stack, 64 KiB unless the call asks for another size — and `join` gives it back. On a hosted target
nothing is allocated: pthreads makes the stack, with its guard page, and the C library the thread-local
block. There `stack` is a request: the thread gets it rounded up to a page, or the system's default if
that is larger, so a deep recursion on a worker asks for the room it needs. A program with
no heap starts a thread on storage of its own with `spawn_on`, which lays the same three things out of
a slice it is handed:

```sysl
import sysl.threads.*

static var stack: [262144]u8 = [0; 262144]

shout(n: *int)
    *n *= 2

var n = 21

spawn_on(stack[..], &shout, &n).unwrap().join()

println(n)
```

```output
42
```

The slice has to outlive the thread — the contract `spawn(&body, &state)` already has with whatever
`state` points at. On a hosted target the stack is handed to pthreads, which asks for at least its
`PTHREAD_STACK_MIN` (16 KiB on macOS, 128 KiB under glibc on aarch64) and is trimmed to whole 16 KiB
pages first; a slice with no room left once the word and the thread-local block are laid answers
`None`.

## Sharing the thing at the address

The pointer *is* the sharing. Two threads reading and writing what is at that address is a data race
unless something orders them, and the two things that order them are on the
[`sysl.sync`](/library/sync/) page.

### What may be at that address

`spawn` is declared `@crossing(arg)`, which is how a facility says a parameter hands a value to
another concurrency domain ([memory](/reference/memory/)). It is why the state a thread is given is
**checked** rather than taken on trust: a raw pointer carries no refcount of its own, and the
annotation is what asks the compiler to look through it at the object that actually crossed.

A crossing `*T` is also **kept**: the thread may read it after `spawn` has returned, and joining the
handle later does not take that back. So a function may not hand a plain `spawn` the address of one
of its own locals, joined or not; a thread that borrows the caller's frame is started on a
[scope](#scoped-threads), which joins it before the scope returns
([memory § A thread borrows a frame only inside a scope](/reference/memory/#a-thread-borrows-a-frame-only-inside-a-scope)).
The examples here are a program's own statements, whose frame outlives every thread.

```sysl
import sysl.threads.*

double(n: *int)
    *n *= 2

twice() -> int
    var n = 21

    spawn(&double, &n).unwrap().join()
    n

println(twice())
```

```error
'spawn' keeps its parameter 'arg' (it reaches another concurrency domain), and '&n' is the address of a local of 'twice' — a thread that borrows the frame of 'twice' is started on 'sysl.threads.scope'
```

The same function on a scope is accepted, and needs no `*extern` body:

```sysl
import sysl.threads.scope

twice() -> int
    var n = 21
    val p = &n

    scope((s) -> s.spawn(() -> *p *= 2))
    n

println(twice())
```

```output
42
```

```sysl
import sysl.threads.*

struct Cell
    n: int

struct State
    cell: &Cell

look(s: *State)
    println(s.cell.n)

var c: &Cell = Cell(1)
var st = State(c)

println(spawn(&look, &st).is_some())
```

```error
what 'arg' of 'sysl.threads.spawn' points at reaches another concurrency domain, so every count inside it has to be atomic
```

A plain `&Cell` has a **non-atomic** count, so two threads retaining it is exactly the race the model
exists to prevent — and until the annotation existed, this program compiled and ran. Writing
`&sync Cell` in the field and at the allocation is the whole fix: the count becomes atomic, and the
same program is accepted.

Nothing here is special to this module. A package binding FreeRTOS or Zephyr writes the same line
above the wrapper it already has, and gets the same refusal at its own callers' calls.

```sysl
import sysl.sync.*
import sysl.threads.*

bump(a: *Atomic[i32])
    for i in 0..<10000
        a.add(1)

var counter = Atomic(0)
var t1 = spawn(&bump, &counter).unwrap()
var t2 = spawn(&bump, &counter).unwrap()
var j1 = t1.join()
var j2 = t2.join()

println(j1, j2)
println(counter.load())
```

```output
true true
20000
```

A `SpinLock` works across real threads exactly as it does in the single-threaded program on the
other page, and this is where its "guards nothing by construction" becomes concrete — the lock is a
field beside the data, and remembering that `total` is what `guard` guards is the programmer's job:

```sysl
import sysl.sync.*
import sysl.threads.*

struct Shared
    guard: SpinLock
    total: i32

add_up(s: *Shared)
    for i in 0..<10000
        s.guard.with(() -> s.total = s.total + 1)

var sh = Shared(SpinLock(0), 0)
var s1 = spawn(&add_up, &sh).unwrap()
var s2 = spawn(&add_up, &sh).unwrap()

s1.join()
s2.join()

println(sh.total)
```

```output
20000
```

### Take the atomic away and it is a race

```sysl
import sysl.threads.*

racy(p: *i32)
    for i in 0..<100000
        *p = *p + 1

var n = 0
var r1 = spawn(&racy, &n).unwrap()
var r2 = spawn(&racy, &n).unwrap()

r1.join()
r2.join()

println(n)
```

That program is a data race by definition: two threads, one word, no synchronization. **On the run
that produced this page it printed `200000` — the right answer.** It is not on the site as a checked
program for exactly that reason, and the reason is the lesson: a race that gives the right answer on
the machine you tested it on is why the model is built out of things you can *grep for* rather than
things you can test for. `*T` is one of the two spellings that share on purpose, and it is the
unchecked one.

## `Mutex[T]`

`Mutex[T]` **owns what it protects**, which is the whole difference against `SpinLock`. Underneath
it is a `sysl.sync.Guarded[SleepLock, T]` — the record-beside-its-lock every lock in the library
shares (`library/sync.md`) — held in one private field, and `Guarded` keeps its own `value` private
in turn, so there is no way to reach the value that does not go through the lock:

```sysl
import sysl.threads.*

var m = Mutex.new(7)

println(m.inner)
```

```error
field 'inner' of 'Mutex' is private to 'library/sysl/threads/mutex.sysl', the file that declares it
```

Private is the entirety of what "owns" means here. With the value public, reading it would be an
unsynchronized read of the very thing the type exists to synchronize, and the type would be a
spinlock with a suggestion attached.

The private field does a second job: it puts the **positional constructor** out of reach, so
`Mutex.new` is the only way in and there is no way to build one that starts out held.

```sysl
import sysl.sync.Guarded
import sysl.threads.*

var built: Mutex[int] = Mutex(Guarded.new(SleepLock.new(), 5))

built.with((p) -> println(*p))
```

```error
the constructor names every field of 'Mutex' in order, and 'inner' is private to 'library/sysl/threads/mutex.sysl', the file that declares it — build it through an associated function of its own
```

### `with` lends the value for one call

`m.with(body)` takes the lock, calls `body` with the **address** of the value, releases the lock when
`body` returns, and answers whatever `body` answered:

```sysl
import sysl.threads.*

inc(m: *Mutex[i32])
    for i in 0..<10000
        m.with((n) -> *n += 1)

var mx = Mutex.new(0)
var a1 = spawn(&inc, &mx).unwrap()
var a2 = spawn(&inc, &mx).unwrap()

a1.join()
a2.join()

println(mx.with((n) -> *n))
```

```output
20000
```

**The address is lent, and the compiler holds the closure to giving it back.** A closure
[borrows what it is handed for the call](/reference/memory/#a-borrowed-pointer-cannot-escape), so
the one passed to `with` may read and write through the address, and hand it to a function that only
uses it, but may not keep it — the mistake an address returned from `lock` could never be protected
from:

```sysl
import sysl.threads.*

static var spare = 0
static var kept: *int = &spare

var m = Mutex.new(1)

m.with((n) -> kept = n)
println(*kept)
```

```error
a closure borrows what it is handed for the call, and this one keeps its parameter 'n' (it is stored in 'kept')
```

Rust answers the same question with a guard whose destruction releases the lock. A sysl
[destructor](/reference/memory/) runs for a value behind a `&T`, so a guard would be a heap allocation
per hold — on the one path where the point is to hold a lock for as few instructions as possible. The
closure costs nothing: `body` is a type parameter, so each call is a direct call of that closure's own
body, and `with` is usable under `@no_alloc`.

`try_with` never waits, and answers an `Option` of what `body` answered — `None` where the lock was
held:

```sysl
import sysl.threads.*

var q = Mutex.new(5)
val qp = &q

println(q.try_with((v) -> *v).unwrap())
println(q.with((v) -> qp.try_with((w) -> *w).is_none()))
```

```output
5
true
```

### `lock_raw` is the hold a block cannot express

Some holds are not a block: a lock taken in one function and released in another, or handed from one
thread to the next with the processor. `lock_raw` answers the address and `unlock_raw` releases it,
and **nothing ties the address to the hold** — which is what the name says, and why `with` is the one
to reach for wherever the hold does fit a block. `defer` is the idiom for a raw hold, as it is for
[`sysl.fs`](/library/fs/)'s `close`:

```sysl
import sysl.threads.*

var m = Mutex.new(3)
var p = m.lock_raw()

*p = *p * 2
m.unlock_raw()

var g = m.try_lock_raw()

println(g.is_some(), m.try_lock_raw().is_none())

m.unlock_raw()
println(m.with((v) -> *v))
```

```output
true true
6
```

None of these takes an `Ordering`, because **a lock's orderings are fixed by what a lock means**. The
exchange that takes it is an acquire and the store that frees it is a release, and that pairing is
what publishes everything the holder wrote to whichever thread takes the lock next. It is the whole of
what makes the data safe to touch.

### It is a futex lock written in sysl, not a `pthread_mutex_t`

The lock under `Mutex[T]` is a `SleepLock`: one `Atomic[u32]` and the two futex hooks, **the classic
three-state lock**. The word is zero when free, one when held, and two when held with somebody asleep
on it; an uncontended take and release are one atomic operation each and never reach the system, a
contended take marks the word two and sleeps in `sysl_futex_wait`, and only a release that finds a
two calls `sysl_futex_wake`. **A waiter sleeps** — it neither spins nor yields — so a contended lock
costs nothing while it waits. Spinning first was measured and loses here: with short sections the
holder takes the lock again while the others sleep, which is what keeps a contended lock near 16 ns a
section at 2 to 36 threads, and waiters that watch the word instead fight the holder for it — from
1.3 to 7 times slower at four threads and more, however long they watch.

A `pthread_mutex_t` was never the answer, and the reason is a **build property**: its size lives in
a header and differs between two libcs on the *same* platform — 64 bytes on Darwin, 40 under glibc on
x86-64, 48 on aarch64, 40 again under musl — and the standard library reads no header. The futex is
what every system that has threads keeps underneath its own mutex, so it is one word the library
lays out itself, and the same `SleepLock` runs on a kernel answering the hooks as on a hosted target.

`SleepLock` is public for the hold `Mutex[T]` does not express — a lock beside data the program names
itself, as `SpinLock` is, for code that may sleep:

```sysl
import sysl.threads.*

var l = SleepLock.new()

println(l.try_lock(), l.try_lock())
l.unlock()
println(l.try_lock())
```

```output
true false
true
```

### A table locked record by record is `Guarded[L, T]`

`Mutex[T]` is one lock over one value. **A table whose every record has a lock of its own** — a
buffer cache, an inode table — is an array of `sysl.sync.Guarded[L, T]`: the record and its lock
side by side, inline, with no box. `L` is any type implementing `sysl.sync.Lock` (`acquire`,
`try_acquire`, `release`), and `SleepLock` and `SpinLock` both do. `with` takes the record's own lock,
hands the closure the record in place, and releases on every way out; two threads holding two
records run at once:

```sysl
import sysl.sync.Guarded
import sysl.threads.*

struct Slot
    hits: int

var slots: [2]Guarded[SleepLock, Slot] = [Guarded.new(SleepLock.new(), Slot(0)),
                                          Guarded.new(SleepLock.new(), Slot(0))]

bump(t: *[2]Guarded[SleepLock, Slot])
    for _ in 0..<1000
        (*t)[0].with((s) -> s.hits += 1)
        (*t)[1].with((s) -> s.hits += 2)

val a = spawn(&bump, &slots).unwrap()
val b = spawn(&bump, &slots).unwrap()

a.join()
b.join()
println(slots[0].with((s) -> s.hits), slots[1].with((s) -> s.hits))
```

```output
2000 4000
```

The table crosses because each record is `@guards(value)` and an array is shared element by element
— the rule is `reference/memory.md` § *A table whose every record has its own lock*.

## `Condvar`

**A place to sleep until another thread says something changed.** It is a sequence number every
`notify_one` and `notify_all` bumps: a waiter reads it while it still holds the lock, lets the lock go
and sleeps only while the number is still the one it read — so a notification sent between the release
and the sleep is never slept through. A waiter counts itself asleep before it lets the lock go, and a
notification makes the wake call only where that count is not zero, so notifying a condition nobody
waits on is one atomic add. **A waiter sleeps at once; it does not spin**: what it waits for is the
work of a thread that must take the lock it just let go, for no length the condition variable can
know, and a spinning waiter would see every notification, so `notify_one` would rouse every spinner
to fight over the lock. A wait may end with nothing changed, so the condition is re-checked in a loop,
as with every condition variable:

```sysl
import sysl.threads.*

struct Rally
    m: Mutex[int]
    turn: Condvar

answer(r: *Rally)
    for i in 0..<3
        val n = r.m.lock_raw()

        while *n % 2 == 0
            r.turn.wait(&r.m)

        *n += 1
        r.m.unlock_raw()
        r.turn.notify_all()

var r = Rally(Mutex.new(0), Condvar.new())
var t = spawn(&answer, &r).unwrap()

for i in 0..<3
    val n = r.m.lock_raw()

    while *n % 2 == 1
        r.turn.wait(&r.m)

    *n += 1
    r.m.unlock_raw()
    r.turn.notify_all()

t.join()
println(r.m.with((n) -> *n))
```

```output
6
```

`wait_for(&m, ns)` is the same with a limit, answering `false` where the time ran out first, and
`wait_raw(&lock)` waits over a bare `SleepLock`.

## `Channel[T]`

**A bounded queue two threads hand values across**, and the one place the rule about leaving a
concurrency domain is asked of a **value** rather than of an address. Everything else on this page
shares by address — `spawn` hands a `*T`, `Mutex[T]` hands a `*T` — and what crosses is a pointer
whose far end both threads are looking at. A channel is the other shape: a value goes in on one
thread and comes out on another, and the two are never looking at one object.

```sysl
import sysl.threads.*

var slots: [4]int = [0; 4]
var ch = channel(slots[..])

println(ch.capacity(), ch.len(), ch.is_closed())
println(ch.try_send(1), ch.try_send(2))
println(ch.try_receive(), ch.try_receive(), ch.try_receive())
```

```output
4 0 false
true true
Some(1) Some(2) None
```

| | |
|---|---|
| `channel(slots)` | an empty channel over storage the caller supplies |
| `ch.send(v)` | puts a value in, waiting while full; `false` only if closed |
| `ch.try_send(v)` | the same without waiting |
| `ch.receive()` | takes one out, waiting while empty; `None` once closed **and drained** |
| `ch.try_receive()` | the same without waiting |
| `ch.close()` | no more will arrive; what already has is still taken |
| `ch.capacity()`, `ch.len()`, `ch.is_closed()` | what it holds and whether it is shut |

**The storage is the caller's**, which is this module's house style rather than a limitation —
`Mutex[T]` wraps a value the caller built and `spawn` takes an address the caller has. What it buys
is that a channel needs no allocator at all, so it is available to a program that gave the heap up,
and its capacity is a number the program chose. The storage has to outlive every thread holding the
channel, which is the contract `spawn(&body, &state)` already has with whatever `state` points at.

```sysl
import sysl.threads.*

struct Feed
    ch: Channel[int]

feeder(f: *Feed) -> unit
    for i in 1..5
        f.ch.send(i)

    f.ch.close()

var slots: [2]int = [0; 2]
var f = Feed(channel(slots[..]))
var running = spawn(&feeder, &f) match
    Some(t) -> t
    None -> panic("the thread did not start")

var total = 0

loop
    f.ch.receive() match
        Some(v) -> total += v
        None -> break

println(running.join(), total)
```

```output
true 15
```

Five values go through a ring of two, so the producer really does fill it and really is woken.

### `@crossing(value)` is written on `send`, and marking the way in is the whole check

`send` and `try_send` are the two operations that put a value in, so they carry
[`@crossing(value)`](/reference/memory/) — which is what holds a caller to the rule about what may
reach another domain. `receive` carries nothing and needs nothing: **nothing can be taken out that
was not put in**, so a channel whose sends are held to the rule can hold nothing that breaks it.

They were **free functions** taking the channel by address until sysl let a member carry an
annotation about a parameter, because the word had to go on a wrapper a caller already went through.
That left a channel's queries as methods and its transfers as functions, which is an asymmetry a
reader had to learn and no longer has to.

```sysl
import sysl.threads.*

struct Node
    n: int

var slots: [2]&Node = [Node(0); 2]
var ch = channel(slots[..])

println(ch.send(Node(1)))
```

```error
reaches another concurrency domain, so every count inside it has to be atomic
```

### A waiter watches, then sleeps

A full `send` waits on one `Condvar` and an empty `receive` on the other, each woken by the transfer
that makes room or brings a value, and `close` wakes both — so a waiter is not woken for a transfer
that cannot help it.

**It watches for the transfer before it sleeps**, for about as long as a sleep and a wake would cost
(some 8 µs on an Apple M5). The other side's `send` or `receive` is a few dozen instructions under the
lock whenever that side is running, so between busy threads the hand-over happens while the waiter is
still watching, and nobody makes a system call: a value bounced between two threads through one-slot
channels goes round in about 0.2 µs where sleeping at once took about 3–4 µs. Past that it sleeps, so
a long wait, or more threads than cores, does not burn a core waiting.

### The ring is a pointer, and that is the crossing rule

The slots are held as a `*T` and a count rather than as a `[]T`, and it is not a preference: **a
struct holding a view may not reach another domain at all**, because a view owns its elements through
a count that is not atomic. A channel that kept the slice would have been refused at the `spawn` that
shares it — one line before the first `send`, and for the only thing the type is for. A raw pointer
carries no count, so it crosses; the caller writes a slice at `channel(…)` and never sees the pointer.

**The ring is [`Ring[T]`](/library/ring/#the-storage-is-a-pointer-and-that-is-the-crossing-rule)
rather than four fields of this struct's own**, which it was until that module existed. A bounded
queue over caller-supplied storage is what a channel is made of and is also a thing on its own, so
what is left in this file is the lock and the closed flag; the wrapping arithmetic is over there and
tested there. The pointer-and-count shape travelled with it for exactly the reason this section
gives, which is why a channel can embed one.

### A view goes in as a copy

`value` crosses by value, so the call hands `send` **a fresh copy of every view the value holds, at
every depth** — a `[]u8`, a `string`, a `[][]u8`, a struct with views in it — so the
receiver gets storage of its own and the sender's count never crosses. The sender may go on writing
to what it sent, or drop it, and the receiver sees the bytes as they were at the `send`:

```sysl
import sysl.threads.*

var rows: [2][][]u8 = [[]; 2]
var ch = channel(rows[..])
var a: [2]u8 = [1, 2]
var b: [3]u8 = [3, 4, 5]
var outer: [2][]u8 = [a[..], b[..]]

println(ch.try_send(outer[..]))
a[0] = 9
outer[1] = a[..]

val got = ch.try_receive().unwrap()

println(got[0][0], got[1].len)
```

```output
true
1 3
```

What the elements hold is still asked: a view of `&Node`s is copied as a view, but the copy holds the
same `&Node`s, whose counts are not atomic, so it is refused in the words above. A view of `&sync
Node`s crosses. **The copy allocates**, so a module that declared `@no_alloc` is told so at the call,
and sends values that hold no view.

## Scoped threads

**`scope(body)` lends `body` a `Scope`, and every thread started on it with `s.spawn(f)` is joined
before `scope` returns.** Because none of them outlives the call, a closure written at `spawn` may
borrow the caller's frame — a view of its array, a struct of views and the scalars that read them,
the address of a local — which a plain `spawn(body, arg)` keeps and so is refused. It is the shape of a
threaded loop over one array: split the work, let each thread write its own part, and read the whole
once `scope` has answered.

```sysl
import sysl.threads.scope

struct Matrix
    data: []int
    rows: usize
    cols: usize

fill(m: Matrix)
    scope((s) ->
        for r in 0..<m.rows
            s.spawn(() ->
                for c in 0..<m.cols do m.data[r * m.cols + c] = int(r * 10 + c)))

var cells = [0; 6]

fill(Matrix(cells[..], 2, 3))
println(cells[0], cells[2], cells[3], cells[5])
```

```output
0 2 10 12
```

`s.spawn(f)` answers a `ScopedThread[R]`, and **its `join` carries back what `f` answered** — the
value comes out of the thread the scope was holding anyway, so nothing crosses that a scoped closure
could not already have reached. The answer may be anything the closure can answer: a `string`, a
`Buf`, a `&T`, a struct or `Option` holding one. **An answer that is not `Share` is moved out by the
first join**, since the ended thread's slot is its one owner, so nothing it shares a count with is
left behind; joining such a handle a second time stops the program with a message. A `Share` answer —
an `int`, a tuple of scalars, a `&sync T` — joined twice answers the same value without waiting again,
and the scope does not join a thread that is already joined. `scope` answers what `body` answered:

```sysl
import sysl.threads.scope

sum(v: []const int) -> int
    var t = 0

    for x in v do t += x
    t

halves(v: []const int) -> int
    scope((s) ->
        val lo = s.spawn(() -> sum(v[..<v.len / 2]))
        val hi = s.spawn(() -> sum(v[v.len / 2..]))

        lo.join() + hi.join())

val xs = [1, 2, 3, 4, 5, 6, 7, 8]

println(halves(xs[..]))
```

```output
36
```

**What a scoped closure may capture is what `@scoped(f)` allows**
([attributes § `@scoped(f)`](/reference/attributes/#scopedf--a-member-that-finishes-what-it-starts-before-its-scope-closes)):
scalars, arrays, `&sync T`, raw pointers, the scope itself, views, and strings — a string is not lent
but [shared](/reference/memory/#a-string-crosses-into-a-shared-object), copied once into bytes with
an atomic count. A `&T`, a `Buf`, a `Map`, a view of references, and a struct of them are
[lent](/reference/memory/#a-scoped-thread-may-be-lent-a-reference): every count on what they reach
changes atomically until the scope has joined the thread, and what a thread reads it may keep. What
they reach is read-only until the scope returns — in every thread and in the scope's body — and a
write to it is refused where it is written:

```sysl
import sysl.buf.{Buf, buf}
import sysl.threads.scope

val names: Buf[string] = buf()
names.push("a")

val n: int = scope((s) ->
    val a = s.spawn(() -> int(names.len()))
    names.push("b")
    a.join())
```

```error
this 'push' writes through 'names', which this scope lends to the thread spawned at 8:21
```

A closure made earlier and handed in is refused — only one written at the call borrows or is lent. Storing a borrowed view where it outlives the scope is refused the way module storage reached
from another domain always is:

```sysl
import sysl.threads.scope

static var kept: []int = []

keep(v: []int)
    scope((s) -> s.spawn(() -> kept = v))

var a = [1, 2, 3]

keep(a[..])
```

```error
the module storage 'kept' it reaches is a '[]int'
```

The scope is lent to `body` for the call, so it cannot be kept either:

```sysl
import sysl.threads.{Scope, scope}

static var idle: Option[*Scope] = None

scope((s) -> idle = Some(s))
```

```error
this one keeps its parameter 's' (it is stored in 'idle')
```

**Every way out of `body` joins.** An early `return` leaves the body's closure and lands back in
`scope` like any other answer, so the threads already started are joined and their writes are the
caller's. A trap or a `panic` ends the program — sysl does not unwind — so no thread outlives the frame
it borrows on that path either. A scoped thread may be handed `s` and start threads of its own on it;
the scope joins those too, and a handle may be joined from a sibling. Where the system will not start
another thread, `spawn` stops the program with a message rather than answer `None`: running a child
inline instead could leave its siblings waiting at a barrier for ever.

**A thread borrows only what outlives the `scope` call.** `body` is a frame of its own, and it has
returned by the time the scope joins, so a local of the body — or of a block inside it, or a temporary
made there — is gone while the thread may still be using it. That is refused, naming the local:

```sysl
import sysl.sync.*
import sysl.threads.*

count() -> int
    scope((s) ->
        var n = 0
        val p = &n

        s.spawn(() -> atomic_add(p, 1, SeqCst))
        n)

println(count())
```

```error
a thread started on a scope may borrow only storage that outlives the 'scope' call, and 'n' does not; declare 'n' before 'scope'
```

Declared before `scope`, `n` belongs to the frame that called it, which the scope does not leave until
every thread is joined, as in the pool below. The same holds for a helper handed `s`, which
returns before the scope joins, and for `scope_in`'s `start`. A nested scope's threads may borrow the
outer body's locals, since the outer body outlives the inner `scope` call.

**A handle holds the thread's joiner and the slot its answer is left in, and nothing of the closure**,
which stays in the scope's own list. So a handle is kept wherever the body likes — a slice made with
`[None; n]`, a `Buf` — and a pool sized at run time is written as it reads:

```sysl
import sysl.sync.*
import sysl.threads.*

count(threads: int) -> int
    var n = 0
    val p = &n

    scope((s) ->
        var pool: []Option[ScopedThread[int]] = [None; threads]

        for i in 0..<threads
            pool[i] = Some(s.spawn(() -> atomic_add(p, 1, SeqCst)))

        for t in pool
            if t is Some(h) then h.join())

    n

println(count(4))
```

```output
4
```

### On the caller's slots: `scope_in`

**`scope_in(slots, body)` is a scope whose thread records are the caller's**, an array of
`ScopeSlot`s laid out where the caller likes, so starting a thread on it allocates nothing — the form
for a kernel, a bare target with no heap, or an `@no_alloc` function. Its body is lent a
`SlotScope`, whose `start(&body, arg)` takes a function's address and a pointer, as `spawn` does, and
may be handed the address of the caller's local: `start` is `@scoped(arg)`, and every thread it
started is joined before `scope_in` returns, on every way out of the body. The pointer is still held to
the [crossing rule](/reference/memory/), since `start` is `@crossing(arg)` as well.

```sysl
import sysl.threads.{ScopeSlot, scope_in}

put(p: *int)
    *p += 1

@no_alloc
twice() -> int
    var n = 0
    var m = 10
    val pn = &n
    val pm = &m
    var slots: [2]ScopeSlot = [ScopeSlot.new(); 2]

    scope_in(slots[..], (s) ->
        s.start(&put, pn)
        s.start(&put, pm))

    n + m

println(twice())
```

```output
12
```

**The slice's length is the capacity, and a start past it stops the program**, naming the scope: the
capacity is the caller's own choice, written where the array is, so running out is a mistake in the
program — as an index past an array's end is — and a refusal would leave the caller nothing to do but
stop. `ScopeSlot.new()` runs its thread on the stack the system makes; a bare target has none to give,
so there a slot is made with `ScopeSlot.on(stack)`, a slice of the program's own storage that the
thread's id word, thread-local block and stack are laid out in, as `spawn_on` lays them. A `start`'d
thread has no handle: the scope joins it, and a body with something to say writes it through `arg`.

## `Barrier`

**`barrier(n)` answers a `&sync Barrier` that holds each caller of `wait` until `n` have arrived**,
then lets all of them go together, and can be met again at once. `wait` answers `true` to exactly one
caller per phase — the leader, which is where work that only one thread should do between phases goes.
An early arrival spins on the phase for about as long as sleeping and being woken would cost, then
sleeps on it, so threads that arrive close together never make a system call and a long wait does
not burn a core. It is shared the way any `&sync` object is, so a scoped thread captures it directly:

```sysl
import sysl.sync.{Atomic, Relaxed}
import sysl.threads.{barrier, scope}

val b = barrier(4)
val leaders: &sync Atomic[int] = Atomic(0)
val total: &sync Atomic[int] = Atomic(0)
var slots = [0; 4]
val v = slots[..]

scope((s) ->
    for me in 0..<4
        s.spawn(() ->
            v[me] = int(me) + 1

            if b.wait() then leaders.add(1, Relaxed)

            total.add(v[(me + 1) % 4], Relaxed)

            if b.wait() then leaders.add(1, Relaxed)))

println(leaders.load(Relaxed), total.load(Relaxed))
```

```output
2 10
```

The second phase reads a slot another thread wrote in the first, which is safe only because no thread
leaves the first `wait` until every slot is written. A barrier of one never waits, and its every
caller leads.

## `yield_now` and `current`

```sysl
import sysl.threads.*

println(yield_now())

var me = current()
var mine = current()

println(me.id == mine.id)
```

```output
true
true
```

`yield_now` is a **hint, not a wait**. A thread that yields is still runnable and may be handed the
processor straight back. It answers whether the system took the offer.

`current()` is what a body compares against to learn that it is not the thread that spawned it. Its
`id` is the one `spawn` answered for the thread; it cannot be joined, a thread waiting for itself
waiting for ever.

## `stack_bounds`

**`stack_bounds()` answers where the running thread's stack is**, as an `Option[StackBounds]`: `low`,
the lowest address the thread may use, above any guard page; `size`, the bytes from there to the
stack's high end; and `high()`, the address just past it. A stack grows down, so a program that
recurses as deeply as its input asks — an interpreter, a parser — compares the address of a local with
`low`, and stops while there is still room to say so:

```sysl
import sysl.threads.*

struct Walk
    floor: usize
    stopped: bool

descend(w: *Walk, n: int) -> int
    var here: [64]int = [n; 64]

    if usize(&here[0]) < w.floor
        w.stopped = true
        return 0

    descend(w, n + 1) + here[63] - n
end descend

walk(w: *Walk)
    w.floor = stack_bounds().unwrap().low + 65536
    descend(w, 0)

var w = Walk(0, false)

spawn(&walk, &w).unwrap().join()

println(w.stopped)
```

```output
true
```

It answers for any thread: the main one, one `spawn` started, and one C made that called in. A thread
on storage of the program's own (`spawn_on`) is answered the part of that storage its stack is in.
Bounds do not move while a thread runs, except the main thread's as described below, so a program asks
once per thread and keeps the answer.

**The main thread's stack is as large as its limit allows when the call is made** (`ulimit -s`). Linux
grows it as it is used and stops short of the mapping below it; the bounds leave that distance out, and
under an unlimited one they reach down to the nearest mapping there is at the time.

**On a [fiber](/library/fiber/)'s own stack the answer is `None`**, as it is on any stack the system did
not give the thread. The system knows the thread's stack and not the one it was switched to, and the
thread's bounds would be wrong for the code asking. A fiber's own are its `Stack`'s `low()` and
`high()`, which whoever started it holds.

## On a target with no C library

**Everything above is written over seven hooks**, the `extern`s of `sysl.threads.sys` — the shape
`sysl.fs.sys` and `sysl.env.sys` already have. On a hosted target `sysl.threads.hosted` answers them
over pthreads and the platform's futex (`futex(2)` on Linux and Android, `os_sync_wait_on_address` on
macOS 14.4 and iOS 17.4, and later); a program for a target with no C library answers each one it
reaches with an `@export`, and one it leaves unanswered is refused when it is compiled, naming it:

| hook | answers | over Linux's numbers |
|---|---|---|
| `sysl_thread_spawn(entry, arg, stack, stack_len, tls, tid: *u64) -> int` | zero, after writing the id to `*tid` | `clone` with `CLONE_SETTLS`, `CLONE_PARENT_SETTID` and `CLONE_CHILD_CLEARTID` on `tid`; the child calls `entry(arg)` then `exit` |
| `sysl_thread_join(tid: *u64) -> int` | zero once the thread is off its stack | `futex(FUTEX_WAIT)` on `tid` until the kernel has cleared it |
| `sysl_thread_self() -> u64` | the running thread's id | `gettid` |
| `sysl_thread_stack(low: *usize, size: *usize) -> int` | zero, after writing the running thread's lowest usable address and the bytes from there to its stack's high end | nothing: the `stack` and `stack_len` the spawn hook was handed |
| `sysl_thread_yield() -> int` | zero | `sched_yield` |
| `sysl_futex_wait(addr: *u32, expected: u32, timeout_ns: i64) -> int` | zero on any return the caller re-checks, one where the time ran out | `futex(FUTEX_WAIT_PRIVATE)` |
| `sysl_futex_wake(addr: *u32, n: int) -> int` | how many it woke | `futex(FUTEX_WAKE_PRIVATE)` |

**The stack and the thread-local block are the library's to lay out.** `spawn` hands the hook a
16-aligned stack and, in `tls`, the value the thread pointer holds while the thread runs, the block
behind it already laid out of the program's template: every bare image's link names the template's
bounds (`__sysl_tls_data`, `__sysl_tls_data_end`, `__sysl_tls_end`, `__sysl_tls_align`), and the
library copies the initialized part and zeroes the rest at the offsets the linker wrote into every
access. So a kernel's spawn hook only writes the register — `CLONE_SETTLS`. The first thread is the
one the library did not start; a program with `@thread_local` storage lays its block itself with
`tls_room()` and `tls_place(room)` ([`@thread_local`](/reference/attributes/#on-a-bare-aarch64-machine-the-program-may-own-the-thread-pointer)).
On a hosted target `tls` is always null: the C library lays every thread's storage down itself.

**A `build-c` archive leaves the four template symbols undefined**: the link that makes the image is
the C project's, and it defines them — with the same `--defsym`s, or in its linker script.

## Threads and tasks

Threads are one of two ways sysl does two things at once. The other is the
[task](/reference/async/): an `async` function's call hands back a `Task[T]` without running it,
`await` runs one to its result inside another, and something outside the tasks — `block_on`, or an
executor written against `step` and `park` — decides which one runs next. Nothing on this page
changes because tasks exist: a thread is still a thread, and every rule above still holds.

**The two compose rather than compete.** A task is a value, so it can be handed to a thread like any
other — `spawn`'s `@crossing(arg)` asks of the task's frame what it asks of everything else at that
address, and the thread runs it with an executor of its own:

```sysl
import sysl.threads.spawn

struct Job
    t: Task[int]
    out: int

run(j: *Job)
    j.out = block_on(j.t)

async checksum(n: int) -> int
    var total = 0

    for i in 0..<n
        await yield_now()
        total += i

    total
end checksum

var job = Job(checksum(1000), 0)
val worker = spawn(&run, &job).unwrap()
val mine = block_on(checksum(2000))

worker.join()
println(job.out, mine)
```

```output
499500 1999000
```

A task whose frame holds a `string`, an ordinary `&T` across an `await`, a value a statement computed
before its `await`, or a `park` is refused at that `spawn`, exactly where the same things would be
refused inside a plain struct — the rule is
[on the reference page](/reference/async/#a-task-crossing-a-concurrency-domain).

**Note the import.** This module's `yield_now` is the *thread's* — a hint to the system that answers
a `bool` — and the task's `yield_now` is a form the compiler supplies, so the module's declaration is
the nearer name wherever the module is imported whole; awaiting it is refused, the refusal naming
`sysl.threads.yield_now` as what shadowed the task form. A file that runs tasks imports what it
uses from here by name, as the program above imports `spawn`.

**What a task changes is where interleaving can happen.** Two tasks driven by one executor run on one
thread and never at the same instant, so they cannot race on a plain `var` — but each `await` is a
point where the task stops and others run, so state read before an `await` may have changed after
it. A thread has the opposite pair of properties: no stopping point is written down, and anything it
shares is shared at every instruction. Blocking stays honest on both sides — a thread that waits is a
thread that waits, and a task that waits says so with `await` at the place it does.

**There is no task runtime in this module or anywhere in the standard library.** The compiler
supplies `block_on` and the executor contract; an event loop that drives many tasks is a package —
[`kairos`](https://github.com/sysl-lang/kairos) for a microcontroller, with its async face planned,
and one over [`libuv`](https://github.com/sysl-lang/libuv) planned for a host.

## How strong this is

Honestly weaker than Rust or Swift 6, and worth saying plainly rather than implying a guarantee the
language cannot keep.

| | checked | not checked |
|---|---|---|
| crossing a domain | what a `@crossing` parameter is handed, structurally | a boundary **nobody marked** — no annotation, no question |
| refcount races | what a `&sync T` may hold, structurally | — |
| mutating shared state | — | **use a `Mutex`; nothing enforces it** |
| the kernel tier | — | `*T`, spinlocks, orderings — as in C |

**This module is where the first row stops being theoretical.** `spawn` is declared
`@crossing(arg)`, so the pointer it takes is looked *through* and a state whose counts are not all
atomic is refused where the call is written. That is also why this API takes an address rather than a
value: **a `spawn` taking a `T` would be claiming the *copying* half of the crossing rule**, which
belongs to a channel and is still not written — `Channel[T]` above assigns a slot rather than copying,
so it refuses a view exactly as `spawn` does.

The unchecked half of that row is where the annotation is **absent**. A facility with no
`@crossing` on it is a boundary the compiler was never told about, and there is no way to guess one:
a scheduler in a package looks like any other function until somebody writes the line.

So a data race requires you to have shared something on purpose. Sharing takes `&sync` or `*T`, both
of which are greppable and neither of which is what an ordinary value is. What remains permanent is
the race you can write by putting a mutable field in a `&sync T`, because it is the cost of not
having a borrow checker.

---

Next: [`sysl.args`](/library/args/) — how `argc` and `argv` become a `[]string`, and the two layers
that read options out of them.
