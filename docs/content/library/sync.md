---
title: sysl.sync
summary: Atomics, the five memory orderings, and a spinlock — the concurrency a target has before it has a scheduler.
weight: 70
---

**Every declaration in `sysl.sync`, with its signature:** [the generated API page](/api/sysl-sync/#index). This page is the argument — what the module is for, and how its pieces fit; that one is the list.

`sysl.sync` is a handful of types and functions, and the most important thing about it is what it does
**not** require. There is no `requires` clause on the module at all, so a program that has given up
its allocator and its operating system can still reach every name in it:

```sysl
@no_alloc
@no_os

import sysl.sync.*

var hits = Atomic(0)
var guard = SpinLock(0)

guard.lock()
hits.add(1)
guard.unlock()

println(hits.load(), guard.held)
```

```output
1 0
```

That is the whole reason this module exists apart from [`sysl.threads`](/library/threads/). A word the
processor can touch indivisibly is something a bare machine has; a *thread* is not, because creating
one needs a scheduler underneath. A module's capability requirement is module-wide, so putting one
type that needed `os` in here would have taken `Atomic[T]` out of reach of the allocator, the
scheduler, and the interrupt handler — the three pieces of code that need a lock before there is
anything to schedule.

| name | what it is |
|---|---|
| `Ordering` | the five C11 orderings — `Relaxed`, `Acquire`, `Release`, `AcqRel`, `SeqCst` |
| `Atomic[T]` | one word, and the nine operations that touch it indivisibly |
| `SpinLock` | mutual exclusion held by spinning rather than by sleeping |
| `IrqLock` | mutual exclusion on one Cortex-M core, held by masking interrupts — the lock an Armv6-M core has |
| `Lock` | the trait every lock implements — `acquire`, `try_acquire`, `release` — whatever it waits by |
| `Guarded[L, T]` | one record and its own lock, inline: a table of them is locked record by record, and constant data even on a board ([memory](/reference/memory/#a-table-whose-every-record-has-its-own-lock)); `with`/`try_with` for a hold that is a block, `lock_raw`/`unlock_raw` for one that is not. `sysl.threads.Mutex[T]` is one over a `SleepLock` |
| `spin_hint()` | the processor's own instruction for "this loop is waiting" |
| `load_relaxed` / `store_relaxed` | a plain-data value copied a word at a time, each word a relaxed atomic: a copy another thread may be writing over without a race |
| `SeqLock[T]` | a plain-data value readers copy without writing anything, retrying when a write lands under them |

This is the `*T` tier of concurrency in the same sense `*T` is the unsafe tier of memory: nothing
here is checked, everything is greppable, and it is how a kernel is written. What sits above it —
`Mutex[T]`, `spawn`, and the crossing rule — is on the [`sysl.threads`](/library/threads/) page.

## `Ordering`

An ordering is **not a property of the value**. Every ordering reads the same bits; what differs is
the promise about what *else* is guaranteed to have happened around the read. That is why it is an
argument rather than something fixed on the variable: the same word is read with `Relaxed` in a
statistics counter and with `Acquire` in the handoff that publishes a structure, and only the
operation knows which it is.

**These are C11's and LLVM's, named the same way.** Nothing here is sysl's invention, so the
standards text and the machine documentation a reader already has apply unchanged.

| ordering | what it promises |
|---|---|
| `Relaxed` | nothing but indivisibility — correct for a counter read once at the end |
| `Acquire` | everything the releasing thread wrote before its release is visible here afterwards |
| `Release` | everything written before this becomes visible to whoever acquires it |
| `AcqRel` | both, for a read-modify-write that is a handoff in each direction at once |
| `SeqCst` | every thread agrees on one order for all `SeqCst` operations in the program |

`SeqCst` is the strongest and the slowest, and it is what every method here defaults to, because it
is the one that makes an ordinary program behave the way its author read it.

### A load and a store take three of the five

A release publishes the writes that came before it, and **a load makes none**; an acquire sees what
a release published, and **a store reads nothing**. So `Release` and `AcqRel` name loads that do not
exist, `Acquire` and `AcqRel` name stores that do not exist, and no machine has an instruction for
any of them. `Ordering` answers the question directly, which is what lets a wrapper taking an
ordering as a *value* check it:

```sysl
@no_alloc
@no_os

import sysl.sync.*

println(SeqCst.orders_a_load(), Release.orders_a_load(), AcqRel.orders_a_load())
println(SeqCst.orders_a_store(), Acquire.orders_a_store(), AcqRel.orders_a_store())
```

```output
true false false
true false false
```

Read the two rows against each other: `SeqCst` is in both, and it is worth being clear that this is
not a special case. It is stronger than an acquire rather than a release in disguise, and stronger
than a release rather than an acquire in disguise, so it orders either operation. `AcqRel` is in
neither, because it is exactly the ordering that asks for both halves at once.

This is a fact about what the operations *are*, not about any particular machine, and **a stronger
processor would not lift it**.

## The ordering is written at the call

Below `Atomic[T]` sit nine forms in the language's raw tier, beside `sizeof` and `ptr_cast`. Each is
one machine instruction that no sysl body could have written, and each takes an **address**:

```
atomic_load(p, ord)                  atomic_swap(p, v, ord)
atomic_store(p, v, ord)              atomic_cas(p, expected, desired, ord)
atomic_add / _sub / _and / _or / _xor(p, v, ord)
atomic_fence(ord)
```

**The values are of the type the address points at**, as they are in `*p = v`: through a `*Id`, where
`Id` is a [`new` type](/reference/errors/#new-is-what-makes-it-a-type) over `u32`, `v` is an `Id` and
so is the answer. A `u32` is refused there.

The ordering on one of these has to be **one of `Ordering`'s names, spelled there**, because it
becomes a keyword in the emitted instruction rather than a value the instruction reads. An ordering
held in a variable is well-typed sysl that cannot be lowered:

```sysl
import sysl.sync.*

var q = Atomic(0)
var ord = Acquire

println(atomic_load(&q.v, ord))
```

```error
'atomic_load' spells its ordering into the instruction, so it has to be one of Ordering's names written here — not a value carrying one. Where a caller chooses, branch on their choice and write a call per ordering
```

The last clause is the whole implementation strategy of the module above: each method on `Atomic[T]`
is a match from the ordering it was *given* to the ordering it *writes*, one arm per name. That is
also what `core::sync::atomic` does in Rust, for the same reason.

**And it costs nothing.** At every ordinary call the scrutinee is a constant, so the match folds
away and the method call becomes the single instruction it names. Measured on AArch64 at `-O1`:
`a.add(1)` is `ldaddal`, `a.add(1, Relaxed)` is `ldadd`, `a.load(Acquire)` is `ldapr`, and
`a.store(v, Release)` is `stlr`.

### The module is the gate

The five names live in `sysl.sync` and nowhere else, and none of the nine forms accepts a name a
program declared for itself. So a program that never imported the module has **no ordering it can
write**, and the raw tier is closed to it by the ordinary rules about names rather than by a rule of
its own. Importing the type is not importing the names:

```sysl
import sysl.sync.Atomic

var a = Atomic(0)

println(a.load(Relaxed))
```

```error
undefined name 'Relaxed'
```

`import sysl.sync.*` is therefore the ordinary way to reach this module — there are eight names in
it, five of them are orderings, and a program using `Atomic` or `SpinLock` almost always wants some
of the five.

### A fence has no wrapper, and the omission is deliberate

`atomic_fence(ord)` **is** the fence. It is a barrier the whole thread passes through rather than an
operation on any one location, so there is no value for it to be a member of and nothing for a
struct to hold. What a free function beside it could add is the default — and the default is what it
could not survive, because `Relaxed` is refused:

```sysl
import sysl.sync.*

atomic_fence(Relaxed)
```

```error
a fence is nothing but its ordering, so 'Relaxed' would ask for a barrier that orders nothing — write 'Acquire', 'Release', 'AcqRel' or 'SeqCst', or drop the fence
```

A wrapper taking an `Ordering` would need a `Relaxed` arm, and the only two things that arm could do
are call a form that refuses it or quietly do nothing. Softening that diagnostic is worse than
writing the form out, so the form is what a program writes.

### What no ordering reaches

**The five orderings relate memory accesses to memory accesses, and nothing else.** A kernel also
orders memory against things that are not accesses: a write to a system register that raises an
interrupt on another core, a translation-table walk, a TLB invalidation, a device in a wider
shareability domain than the cores. No ordering — `SeqCst` and `atomic_fence(SeqCst)` included —
says any of those, and on AArch64 the answer is a barrier, `dsb(ishst)` before the register write
and the rest: [System registers and
barriers](/reference/inline-assembly/#what-the-compiler-orders-and-what-the-processor-still-needs)
has the table. The compiler keeps program order around those forms; the barrier is what makes the
processor keep it too.

**Which instructions an atomic becomes is the build's, not the call's.** An AArch64 core with the
LSE extension does a read-modify-write in one instruction (`ldadd`, `swp`, `cas`), and without it in
a load-exclusive/store-exclusive loop; an Armv8.0 row assumes the loop, and a project whose cores all
have LSE says so in its manifest, `codegen { extensions = ["lse"] }`
([packages](/reference/packages/#a-processors-extensions)). The orderings mean the same either way.

## `Atomic[T]`

`Atomic[T]` is an **ordinary struct with one field**, and its methods take the address of that field
and hand it to the forms above. There is nothing else to it, and that is the point: the type a
program reaches for lives in the library where a reader can open it, rather than inside the compiler
where they cannot.

```sysl
@no_alloc
@no_os

import sysl.sync.*

var a = Atomic(0)

a.store(7)

var was = a.swap(9)

println(was, a.load())
```

```output
7 9
```

**Every method takes a `*self` receiver, including `load`** — and that is worth stating, because a
read looks like it should not need one. A `self` receiver is handed a **copy** of the struct, and
the address of a copy is not the address the other threads are writing to. It would compile, it
would be atomic, and it would read the wrong word.

### Every read-modify-write answers what was there before

That is the property, and it is what makes an atomic increment usable as a **ticket**: every caller
gets a different number and none of them is skipped.

```sysl
@no_alloc
@no_os

import sysl.sync.*

var next = Atomic(0)
var t1 = next.add(1)
var t2 = next.add(1)
var t3 = next.add(1)

println(t1, t2, t3, next.load())
```

```output
0 1 2 3
```

The same shape covers the bitwise members. `or` is how a flag is set in a word other threads are
setting their own flags in, and the answer tells the caller whether it was the one that set it:

```sysl
@no_alloc
@no_os

import sysl.sync.*

var flags = Atomic(0b1100)
var o = flags.or(0b0011)
var n = flags.and(0b0110)
var x = flags.xor(0b1111)

println(o, n, x, flags.load())
```

```output
12 15 6 9
```

### `cas` answers the value it found

Not a `bool`, and not an `Option`. A caller learns whether it swapped by comparing the answer
against what it expected — one comparison it was going to make anyway — and **on failure the answer
is the value to retry against**, so the whole retry loop is one line:

```sysl
@no_alloc
@no_os

import sysl.sync.*

var slot = Atomic(1)
var seen = slot.load()

while slot.cas(seen, seen * 10) != seen
    seen = slot.load()

println(seen, slot.load())
```

```output
1 10
```

Nothing else is running here, so the exchange succeeded the first time round and the body never
ran — which is the ordinary case, and the reason the loop is worth writing this way rather than as a
`bool` plus a second load.

### Naming another ordering

An ordering on the surface is a parameter with a default, and this is the one place in the design
where the ordering is not written at the raw call — it is written at *this* call, one level up:

```sysl
@no_alloc
@no_os

import sysl.sync.*

var stats = Atomic(0)

for i in 0..<5
    stats.add(1, Relaxed)

println(stats.load(Acquire))
```

```output
5
```

### What `T` may be

**An integer of 8, 16, 32 or 64 bits, a `bool`, or a pointer** — what the machine has an instruction for,
and on a 32-bit board that stops at 32 (below). Nothing in the declaration says so, and there is no bound that could: sysl's integers are an
[open family](/reference/generics/), so `u12` is a type a program may name and no `impl` list could
have covered it. What refuses the type is the **instantiation**, at the line that names it:

```sysl
import sysl.sync.*

var wide = Atomic(0u12)

println(wide.load())
```

```error
'Atomic[u12]' cannot be made: a machine has one atomic instruction for 8, 16, 32 and 64 bits, and u12 is 12
```

**A [constrained type](/reference/errors/#constrained-types) over one of those keeps its promise.**
`add`, `sub`, `and`, `or` and `xor` on an `Atomic[Age]` check the value they arrive at before the word
is written, so no thread ever reads one the type refuses. That is a compare-and-swap, tried again
where another thread wrote the word in between, rather than the one instruction; a type that checks
nothing keeps the instruction.

**A [`new` type](/reference/errors/#new-is-what-makes-it-a-type) over one of those is a type like any
other here.** Each member takes and answers `Id`s, a value of the base is refused as it is anywhere
else, and a literal is read as an `Id`. `add` and `sub` are there because `+` and `-` are operations
a derivation [inherits](/reference/errors/#a-derivation-inherits-its-bases-behaviour-and-may-replace-none-of-it):

```sysl
import sysl.sync.*

type Id = new u32

var next = Atomic(Id(100))
val mine: Id = next.add(1)

println(mine, next.load())
```

```output
100 101
```

```sysl
import sysl.sync.*

type Id = new u32

var last = Id(1)
var n = 7u32

atomic_store(&last, n, SeqCst)
```

```error
'atomic_store' operates at the type its address points at, so argument 2 is a Id — this one is a uint
```

An aggregate is refused for a different reason and with a different message, because it is a
different mistake — there is no width to round to, and what the author wanted was a lock:

```sysl
import sysl.sync.*

struct Point
    x: i32
    y: i32

var here = Atomic(Point(1, 2))

println(here.load().x)
```

```error
'Atomic[Point]' cannot be made: an atomic instruction reaches a word the machine can touch indivisibly — an integer of 8, 16, 32 or 64 bits, a 'bool', or a pointer — and Point is none of them. An aggregate is what a 'SpinLock' or a '&sync Mutex[T]' is for
```

A float is in the same position, and it is the one people are most surprised by — a `real` is 64
bits wide and there is still no instruction that loads one atomically as a float:

```sysl
import sysl.sync.*

var f = Atomic(1.5)

println(f.load())
```

```error
'Atomic[real]' cannot be made: a machine's atomic instructions work on integers and pointers, and real is a float
```

**How wide is the build's, too.** Every 64-bit processor sysl targets, and 32-bit x86 and wasm, has a
64-bit atomic. **A 32-bit Arm M-profile core does not** — Armv7-M and Armv8-M stop at a 32-bit
`ldrex`/`strex`, Armv6-M has no exclusive pair at all ([below](#armv6-m-changes-nothing-atomically)),
and RV32's atomics are a word — so there an `Atomic[i64]` would be a call
into `__atomic_fetch_add_8`, which no board's runtime defines. It is refused where the instruction
would have been chosen, naming the target, and a `usize` or a pointer is the machine's own word and
always fits:

```sysl target=thumbv7em-freestanding
import sysl.sync.*

var ticks: Atomic[i64] = Atomic(0)

@export("tick")
tick() -> i64 = ticks.add(1, Relaxed)
```

```error
'atomic_add' is one machine instruction, and 'thumbv7em-freestanding' has one for 32 bits at most — long is 64, so there is nothing to emit
```

**The arithmetic members are refused on a pointer**, and for a third reason again: an address plus a
number is a question the raw tier does not answer.

```sysl
import sysl.sync.*

var raw: *u8 = null
var ap = Atomic(raw)
var sum = ap.add(raw)

println(sum == null)
```

```error
'add' is arithmetic, and what an address plus a number means is the question the raw tier does not answer — use 'swap' or 'cas' to change a pointer, or do the arithmetic on a 'usize' beside it
```

**A `bool` is atomic as the byte it is stored in**, as C's `atomic_bool` and Rust's `AtomicBool`
are. It takes `load`, `store`, `swap`, `cas` and the bitwise `and`, `or` and `xor` — setting, clearing
and toggling a flag — and the stored byte is only ever 0 or 1. Adding to a flag means nothing, so
`add` and `sub` are refused:

```sysl
import sysl.sync.*

var ready = Atomic(false)

ready.store(true)

println(ready.or(false), ready.cas(true, false), ready.xor(true), ready.load())
```

```output
true true false true
```

```sysl
import sysl.sync.*

var ready = Atomic(false)

println(ready.add(true))
```

```error
'add' is arithmetic, and a 'bool' is a flag rather than a number
```

**Read where those diagnostics point.** An element type no instruction exists for is refused at the
line that names `Atomic[T]`, once. A member refused on a pointer or a flag is refused at the call
that wrote it (`flag.add(1)`), once, and the method is never instantiated, so no caret lands in
`library/sysl/sync/atomic.sysl`.

### The narrowing on `load` and `store` lands at run time

This is the one check in the module that does, and the reason is exactly the boundary the module
sits on. The **form** refuses a releasing load where the name is written, and it cannot see a name
that arrived in a variable — which is precisely what a method taking an `Ordering` hands it. So
`load` and `store` carry a `require` over the two predicates above.

```sysl
import sysl.sync.*

var a = Atomic(0)

println(a.load(Release))
```

That compiles, and the process **traps** when it runs: the contract clause lowers to a trap
instruction, so there is no message and no unwinding, the shell reports signal 5, and anything still
sitting in the output buffer never reaches the terminal. It folds away entirely wherever the
ordering was written at the call, which is every ordinary use.

What the check buys is that an ordering that cannot be honoured **stops the program** rather than
being quietly promoted to `SeqCst`. Promotion would be sound — it is strictly stronger — and it is
not what the author asked for, which is the more useful thing to find out.

### Reading the field directly

`Atomic[T].v` is **not hidden**, and that is deliberate rather than an oversight:

```sysl
@no_alloc
@no_os

import sysl.sync.*

var done = Atomic(0)

done.store(1, Release)

println(done.v)
```

```output
1
```

A thread that knows it is alone with the value — the one that built it, or the one left after every
other has been joined — is entitled to the cheap read, and hiding it would only have meant a method
doing the same thing less visibly. Everywhere else it is a data race, and it is **greppable**, which
is the bargain the whole `*T` tier makes.

## `SpinLock`

The lock a kernel has before it has a scheduler. Blocking means handing the processor to something
else, which means there is something else to hand it to — and the allocator, the scheduler's own run
queue, and an interrupt handler are all code that has to take a lock before any of that exists.

```sysl
@no_alloc
@no_os

import sysl.sync.*

var lk = SpinLock(0)
var first = lk.try_lock()
var second = lk.try_lock()

println(first, second, lk.held)

lk.unlock()

var third = lk.try_lock()

println(lk.held, third)

lk.unlock()
lk.lock()

println(lk.held)

lk.unlock()
```

```output
true false 1
1 true
1
```

`try_lock` never spins and answers whether it took the lock; `lock` spins until it is free. Neither
takes an `Ordering` and there is no overload that does, because **a lock's orderings are fixed by
what a lock means**: the exchange that takes it is an acquire, the store that frees it is a release,
and that pairing is the whole of what makes the guarded data safe to touch.

**Where the hold fits a block, `with` is the form to write**: it takes the lock, runs a closure,
releases the lock and answers what the closure answered, so the release cannot be forgotten or
skipped by an early `return`. `try_with` is the same without spinning, answering `None` where the
lock was held. The closure is a direct call, so both work under `@no_alloc`:

```sysl
@no_alloc
@no_os

import sysl.sync.*

var lk = SpinLock(0)
val lp = &lk
var count = 0
val total = lk.with(() -> count + 41)
val busy = lk.with(() -> lp.try_with(() -> 1).is_none())

println(total, busy, lk.held)
```

```output
41 true 0
```

`lock` and `unlock` stay for the hold a block cannot express — a scheduler's run-queue lock taken on
one thread and released on the next, after the switch. A spinlock hands out no address, so unlike
[`Mutex[T]`](/library/threads/#mutext) there is nothing the raw pair could let outlive the hold.

### Three things it will not do for you

**It guards nothing by construction.** A spinlock is a flag beside the data, and what the data is
stays the programmer's to remember. That is the difference against
[`Mutex[T]`](/library/threads/#mutext), which owns what it protects — and it is deliberate, because
the code that needs a spinlock is code that is also reaching through raw pointers, where a type that
owned its contents would have nothing coherent to own.

**Nothing checks that the releasing thread is the one that took it**, or that it was held at all.
That would be a second word to maintain on every take, paid by every correct program, to diagnose a
bug the discipline below already asks the reader to hold to.

**A thread that spins burns its processor for as long as it waits.** So this is right only where the
hold is short and bounded: a few instructions under the lock, no allocation, no system call, and
above all no second lock. Where a wait may be long, or where the holder might be descheduled
mid-hold, the answer is a `Mutex[T]` and a real blocking primitive underneath it. **On one processor
with no preemption a spin is a deadlock outright** — nothing can release what nothing else is
running to release.

### Why the flag is not an `Atomic[i32]`

It is used as exactly that, and it is written as three raw calls anyway. `SpinLock` is declared in
the same file as `Atomic[T]`, and a lock whose entire implementation is three atomic operations
reads better as those three than as a wrapper around a wrapper.

The implementation is worth reading for one detail, which is that `lock` **does not spin on the
exchange**:

```sysl
while atomic_swap(&self.held, 1, Acquire) != 0
    var busy = atomic_load(&self.held, Relaxed)

    while busy != 0
        spin_hint()
        busy = atomic_load(&self.held, Relaxed)
```

A read-modify-write has to take the cache line exclusively every time round, so waiters spinning on
the exchange itself fight each other for the line — and worse, they fight the holder trying to write
the release, which is the one thread whose progress everybody is waiting on. A relaxed load spins in
a shared line and costs nobody anything, and [`spin_hint()`](#spin_hint) on each round tells the
processor that is what it is doing.

## Armv6-M changes nothing atomically

**An Armv6-M core — a Cortex-M0 or M0+ — reads and writes a word indivisibly, and that is all.** It
has no `ldrex`/`strex`, so `load` and `store` of up to 32 bits are a plain `ldr` and `str` with the
barriers their ordering needs, and every read-modify-write — `swap`, `cas`, `add` and the rest — would
be a call into `__sync_*_4`, which no board's runtime defines. A program that reaches one is refused
at its own call, a `SpinLock` included, since its flag is taken with an exchange:

```sysl target=thumbv6m-freestanding
import sysl.sync.*

var ticks: Atomic[u32] = Atomic(0)

@export("tick")
tick() -> u32 = ticks.add(1, Relaxed)
```

```error
this reaches 'sysl.sync.Atomic.add', which changes memory with an atomic read-modify-write, and 'thumbv6m-freestanding' has no instruction for one — use an 'IrqLock' where the code runs on one core, or a board's hardware lock (the RP2040's SIO spinlocks) through 'Guarded[L, T]'
```

```sysl target=thumbv6m-freestanding
import sysl.sync.*

var guard: SpinLock = SpinLock(0)

@export("enter")
enter() = guard.lock()
```

```error
'SpinLock' takes its flag with an atomic exchange, and 'thumbv6m-freestanding' has no instruction for one
```

The refusal is of what the program *reaches*, not of what the standard module holds: the module is
built whole for every target, and its `SpinLock` is there on an M0+ for a program that never takes
it.

## `IrqLock`

**Mutual exclusion on one Cortex-M core, held by masking interrupts.** `lock` saves PRIMASK and runs
`cpsid i`; `unlock` puts PRIMASK back as `lock` found it, so holds nest — an inner hold taken with
interrupts already masked leaves them masked when it lets go. Nothing waits, so `try_lock` always
answers `true`. It implements `Lock`, so the table of records that would be `Guarded[SpinLock, T]`
elsewhere is `Guarded[IrqLock, T]` on an M0+:

```sysl build=c target=thumbv6m-freestanding
import sysl.sync.*

var counts: Guarded[IrqLock, int] = Guarded.new(IrqLock(0), 0)

@export("on_tick")
on_tick()
    counts.with((n) -> *n = *n + 1)
```

**It excludes interrupt handlers, not other cores.** A second core runs straight through it, so it is
right only where everything that touches the data runs on the core taking the lock — the main loop
and that core's handlers. A dual-core part such as the RP2040 needs its hardware lock, which its own
package provides as a `Lock` for `Guarded[L, T]`.

It exists on every Cortex-M target — Armv6-M, Armv7-M and Armv8-M — and a program reaching it for any
other machine is refused:

```sysl target=aarch64-macos
import sysl.sync.*

var l: IrqLock = IrqLock(0)

l.lock()
l.unlock()
```

```error
'IrqLock' masks interrupts through a Cortex-M core's PRIMASK, and 'aarch64-macos' has none — it is for an Armv6-M, Armv7-M or Armv8-M core; elsewhere use a 'SpinLock', or a 'Mutex[T]' where there are threads
```

## `spin_hint`

Every machine with a pipeline worth the name has an instruction meaning "this loop is waiting for
another processor": `yield` on AArch64 and Thumb, `pause` on x86 and on RISC-V. `spin_hint()` is that
instruction and nothing else, so it belongs in the body of every busy-wait:

```sysl
import sysl.sync.*

var ready = Atomic(0)
var rounds = 0

ready.store(1, Release)

while ready.load(Acquire) == 0
    spin_hint()
    rounds += 1

println(rounds)
```

```output
0
```

What it buys depends on the core: a core sharing its pipeline with another hardware thread hands that
thread the cycles, a hypervisor may run another virtual processor, and an x86 core stops filling its
pipeline with speculative loads it will have to throw away when the line finally changes. Where it
means nothing it costs a few cycles. RISC-V's `pause` belongs to the Zihintpause extension and is
encoded as a fence that orders nothing, so a core without the extension runs it harmlessly; a wasm
module has no such instruction, and there the call is empty.

**It is not a wait.** Nothing sleeps and no event is awaited — the loop still loads the word it is
waiting on. AArch64's `wfe` does sleep until the line changes, but only when the load in the loop is a
load-exclusive that arms the monitor, which `atomic_load` is not; a kernel that wants it writes that
loop in [assembly](/reference/inline-assembly/).

It takes nothing:

```sysl
import sysl.sync.*

spin_hint(4)
```

```error
function 'sysl.sync.spin_hint' takes 0 arguments, but 1 argument was given
```

## `SeqLock[T]`

A value read far more often than it is written — a clock's calibration, a sensor's latest sample, the
state a frame is drawn from — wants readers that write nothing. A `Mutex` reader takes the lock, which
is a write to the lock's line, so a hundred readers on a hundred cores fight over one cache line
although none of them changes anything. A `SeqLock[T]` reader only reads:

```sysl
import sysl.sync.*

struct Pos
    x: i32
    y: i32

var spot = SeqLock.new(Pos(1, 2))

spot.write(Pos(3, 4))

val p = spot.read()

println(p.x, p.y, spot.writes())
```

```output
3 4 1
```

**The value sits beside a sequence number.** A writer makes the number odd, writes the value, and makes
it even again. A reader notes the number, copies the value, and looks at the number again: if it was
odd or has moved, a write landed under the copy, which may be torn, so the reader copies again. A copy
the number did not move across is all of one write. `read()` retries until it has one; `try_read()`
makes one attempt and answers `None` where a write was under way. Writers exclude each other — making
the number odd is a compare-and-swap from an even value — so any number may write, though readers
starve where writes never stop.

### The copy is a relaxed atomic one, so a torn copy is not a race

A reader copies the value while a writer may be writing it. A plain copy there would be a data race,
which the C++ and LLVM memory model makes undefined behaviour however the result is used. So the copy
is `load_relaxed`, which reads the value a word at a time with each word a relaxed atomic load, and the
write is `store_relaxed`, its mirror. Two words of one copy may come from two writes — that is the torn
copy the recheck catches — but each word is some value a write stored, and nothing is undefined. Both
are ordinary functions a program may use on its own, around fences it places:

```sysl
import sysl.sync.*

struct Sample
    t: u64
    v: real

var shared = Sample(0, 0.0)

store_relaxed(&shared, Sample(7, 2.5))

val s = load_relaxed(&shared)

println(s.t, s.v)
```

```output
7 2.5
```

**A word is as wide as the type's alignment allows**, up to the machine's pointer, and the width is
chosen while compiling: a struct of `u64`s is copied in 64-bit loads on a 64-bit machine and in 32-bit
ones on a 32-bit one, a struct of bytes a byte at a time.

The fences are the C++ model's, and they sit around the copies rather than in them:

| side | in order |
|---|---|
| `try_read` | an acquire load of the number · the relaxed copy · `atomic_fence(Acquire)` · a relaxed load of the number |
| `write` | a compare-and-swap of the number to odd (acquire) · `atomic_fence(Release)` · the relaxed copy · a release store of the number to even |

A copy that saw any word of a write synchronises, through the writer's release fence and the reader's
acquire fence, with that write's first step, so the recheck sees the odd number or a later one and
throws the copy away. A reader whose first load sees an even number sees every word written before it.

### `T` is plain data

A reader holds a torn copy for a moment before it knows to throw it away, and a copy of a counted
reference's bytes would be an owner nobody counted. So `T` is
[`sysl.encoding.Plain`](/library/encoding/) — integers, floats, fixed-point numbers, `bool`s, simple
enums, and arrays and structs of them — and a type holding a `&T`, a `string` or a slice, at any depth,
is refused where the program names it:

```sysl
import sysl.sync.*

struct Node
    n: int

struct Holder
    id: u32
    node: &Node

var held = SeqLock.new(Holder(1, Node(2)))
```

```error
'SeqLock' requires its type parameter 'T' to implement 'Plain', but Holder does not
```

`load_relaxed` and `store_relaxed` hold their type to the same bound, for the same reason. The copy
builds its answer in an [empty slot](/reference/memory/#an-empty-local-one-slot-in-the-frame) — a
local nothing is written into before the words are — so a `T` with no zero value, a simple enum none
of whose variants is written `= 0` or a struct holding one, is copied like any other:

```sysl
import sysl.sync.*

enum Mode
    Idle
    Busy

var m = Idle
var l = SeqLock.new(Idle)

store_relaxed(&m, Busy)
l.write(Busy)

println(load_relaxed(&m) == Busy, l.read() == Busy)
```

```output
true true
```

## What is not here

**`volatile` is not a synchronization tool**, and the mistake is worth naming because C's own
reference material used to recommend the qualifier for shared variables. It constrains the
*compiler* — it stops accesses being elided, merged, or reordered relative to one another — and says
nothing about other cores, about ordering, or about tearing. It is for
[device memory](/reference/memory/) and for nothing else. Two threads sharing a counter want
`Atomic[T]`; a `volatile` counter is a race with a keyword in front of it.

**`&sync T` is the language's, not this module's.** The sigil that makes a reference's refcount
atomic is a spelling the compiler checks, and it lives on [memory](/reference/memory/). It makes the
*reference* safe to share and not the object safe to mutate — the fields are still mutable through
any alias — so `&sync Mutex[T]` and `&sync Atomic[i32]` are how shared mutable state is actually
reached.

**The channel is [`sysl.threads`](/library/threads/#channelt)**, not this module, and the split
is the one everything else here follows: a channel has to *wait*, so it needs a scheduler to sleep on,
and this module requires nothing. What it is for is the message-passing half of the model — where the
rule about which values may cross a domain boundary is asked of a **value** rather than of an address,
which is the one place on that rule where the question was specification with nothing asking it.

---

Next: [`sysl.threads`](/library/threads/) — spawning, joining, and the mutex above the spinlock.
