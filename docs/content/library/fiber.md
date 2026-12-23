---
title: sysl.fiber
summary: Stacks a program makes for itself, and the switch from one to another — what a runtime builds lightweight threads on, over the operating system's threads that carry them.
weight: 81
---

**Every declaration in `sysl.fiber`, with its signature:** [the generated API page](/api/sysl-fiber/#index). This page is the argument — what the module is for, and how its pieces fit; that one is the list.

A thread from [`sysl.threads`](/library/threads/) is the operating system's: it is scheduled by the
kernel, it costs a kernel object and a stack the system sizes, and stopping one to run another is a
system call. A runtime that wants a hundred thousand lightweight threads — goroutines, green threads,
actors — runs them as **fibers** over a few such threads, its **carriers**, and decides itself which
fiber runs next. That needs exactly two things the language does not otherwise have: a stack that is
not a thread's, and a way to move onto it and back. This module is those two things and nothing else.
It schedules nothing.

```
module sysl.fiber
@requires(posix)
```

It runs on aarch64 (macOS and Linux) and x86_64.

## A stack, a context and a switch

```sysl
import sysl.fiber.{Context, Stack, switch}

struct Pair
    home: Context
    fiber: Context
    said: int

count(p: *Pair)
    loop
        p.said += 1
        println(s"fiber says ${p.said}")
        switch(&p.fiber, &p.home)

var pair = Pair(Context.new(), Context.new(), 0)

main()
    val stack = Stack.reserve(64 * 1024).unwrap()

    pair.fiber = Context.start(stack, &count, &pair)

    for _ in 0..<3
        switch(&pair.home, &pair.fiber)
        println("main again")
```

```output
fiber says 1
main again
fiber says 2
main again
fiber says 3
main again
```

- **`Stack.reserve(size)`** maps a stack and answers a `&Stack`; dropping the last reference unmaps it.
- **`Context.start(stack, entry, arg)`** prepares a context that begins at `entry(arg)` on that stack
  the first time something switches to it. `entry` has the shape a [thread's body](/library/threads/)
  has, `*extern(@lets_out *T) -> unit`, and `T` is inferred from it. The
  [`@lets_out`](/reference/types/#what-the-callable-reads-may-outlive-the-call-lets-out) says the entry
  may hand on what it reads through its argument, as a scheduler's entry does when it unlinks the job
  it runs; an entry that does not, like `count`, stands there all the same. **`start` keeps `arg`**:
  the fiber reads it for as long as it runs, past the call that started it and past the frame that
  call was made in, so `arg` is module storage, as `pair` is here, or an object the fiber's owner keeps
  alive — never the address of a local.
- **`Context.new()`** is a context for the stack running now. It holds nothing until a switch leaves
  through it.
- **`switch(&from, &to)`** saves the running stack in `from` and resumes `to`. To the code that called
  it, it is an ordinary call that returns when something switches back to `from`.

A context is a value, and **the one a switch saved into is the one to resume**: hand its address
around, as `Pair` does above, rather than a copy taken before the switch.

**A fiber outlives the frame that started it**, so the address of a local is refused as `arg` — the
function may return while the fiber is still parked, holding it:

```sysl
import sysl.fiber.{Context, Stack, switch}

struct Pair
    home: Context
    fiber: Context

wait(p: *Pair)
    loop
        switch(&p.fiber, &p.home)

begin(stack: &Stack) -> Context
    var p = Pair(Context.new(), Context.new())

    Context.start(stack, &wait, &p)
```

```error
'start' keeps its parameter 'arg' (it is passed to 'c_start', which keeps it), and '&p' is the address of a local of 'begin'
```

An object the owner of the fiber keeps alive serves as well as module storage: a `&Pair` made with
`val p: &Pair = Pair(…)` is handed over as `&*p`, and whoever owns the fiber holds `p` for as long as
anything may switch to it.

## What a switch costs

**A call of `switch` is the compiler's own.** It is emitted in place, not called: a few instructions
that write where to resume into `from` — the stack pointer, the instruction after the switch, the
frame and base pointers and the floating-point control — take up `to`'s, and jump. Every other
register is declared clobbered, so the function around the switch saves only the values it has live
across it, wherever it chose to keep them, rather than a fixed set on every switch:

| machine | carried in the context | control |
|---|---|---|
| aarch64 | sp, the resume address, x29 (frame), x19 (base) | FPCR |
| x86_64 | rsp, the resume address, rbp (frame), rbx (base) | MXCSR's control bits, the x87 control word |

Everything the platform's calling convention says a callee keeps — on aarch64 x19–x30 and d8–d15, on
x86_64 rbx, rbp and r12–r15 — still holds across the switch, as it does across any call. A call
through a function value (`val go: &Fn(*Context, *Context) -> unit = switch`) reaches the library's
definition, which does the same out of line.

There is **no system call and no signal mask** in it, which is what makes it a few nanoseconds where
`swapcontext` takes a microsecond. A fiber runs with whatever signal mask its carrier has.

Because the floating-point control register is saved, **the rounding mode is each fiber's own**. A
fiber starts with the mode of the code that called `Context.start`:

```sysl
import sysl.fenv.{RoundingMode, rounding, set_rounding}
import sysl.fiber.{Context, Stack, switch}

struct Modes
    home: Context
    fiber: Context

upward(m: *Modes)
    println(s"fiber starts in ${rounding()}")
    set_rounding(Upward)
    switch(&m.fiber, &m.home)
    println(s"fiber still in ${rounding()}")
    switch(&m.fiber, &m.home)

var modes = Modes(Context.new(), Context.new())

main()
    val stack = Stack.reserve(64 * 1024).unwrap()

    set_rounding(TowardZero)
    modes.fiber = Context.start(stack, &upward, &modes)
    switch(&modes.home, &modes.fiber)
    println(s"main still in ${rounding()}")
    switch(&modes.home, &modes.fiber)
    set_rounding(NearestEven)
```

```output
fiber starts in RoundingMode.TowardZero
main still in RoundingMode.TowardZero
fiber still in RoundingMode.Upward
```

## A stack costs what is touched

`Stack.reserve` asks for address space, not memory: the system backs a page the first time something
touches it. **Reserving a megabyte for each of ten thousand fibers costs ten gigabytes of address
space and nothing else**, until they run. `Stack.committed()` says how much of a stack is resident
(`Stack.low()` and `Stack.high()` give the addresses a fiber may use, for a collector scanning a
parked stack or a bounds check):

```sysl
import sysl.fiber.{Context, Stack, switch}

struct Dig
    home: Context
    fiber: Context

// About a KiB of stack per frame, every byte of it written.
dig(n: int) -> int
    var pad: [1024]u8 = [0; 1024]

    for i in 0..<pad.len do pad[i] = u8(i % 7)

    if n == 0 then int(pad[1]) else dig(n - 1) + int(pad[n % 1024])

run(d: *Dig)
    println(dig(500))
    switch(&d.fiber, &d.home)

var digging = Dig(Context.new(), Context.new())

main()
    val stack = Stack.reserve(16 * 1024 * 1024).unwrap()

    digging.fiber = Context.start(stack, &run, &digging)
    switch(&digging.home, &digging.fiber)

    val kib = stack.committed() / 1024

    println(s"reserved ${stack.len() / 1024 / 1024} MiB, committed about half a MiB: ${kib > 400 && kib < 2048}")
```

```output
1498
reserved 16 MiB, committed about half a MiB: true
```

A stack holds at least the size asked for — the mapping is whole pages — and a size of zero is
refused as `Other(22)` (`EINVAL`).

## An overflow says it is one

Below every stack is a guard of at least 64 KiB that nothing may touch — wider than a page, so a frame
larger than a page cannot step over it. A fiber that recurses into it is reported exactly as the main
thread's overflow is, rather than as a bare segmentation fault:

```
sysl: this program has overflowed its stack -- a recursion with no base case, or a walk over a structure that contains itself
```

and the program ends with status 139, its printed output flushed. The guard is registered with the
process when the stack is reserved, and the first `switch` on a thread gives that thread the signal
stack the report is written from — so the report comes from whichever carrier the overflow happens
on.

## An entry never returns

There is no caller on a fiber's stack to return to. **A fiber ends by switching away for the last
time**, and whatever owns its stack drops it once nothing will switch to it again. An entry that does
return traps, and says so:

```sysl
import sysl.fiber.{Context, Stack, switch}

struct Once
    home: Context
    fiber: Context

forgetful(o: *Once)
    println("ran, and fell off the end")

var once = Once(Context.new(), Context.new())

main()
    val stack = Stack.reserve(64 * 1024).unwrap()

    once.fiber = Context.start(stack, &forgetful, &once)
    switch(&once.home, &once.fiber)
```

```output trap
ran, and fell off the end
```

with this on standard error:

```
sysl: a fiber's entry function returned -- an entry must switch away for good, since there is no caller on its stack to return to
```

## A fiber may move between threads

A context saved on one thread may be resumed on another — that is what lets a runtime balance fibers
over its carriers. The stack and every register move with it. **What does not move is anything kept
per thread, which belongs to the carrier**:

- **`@thread_local` storage is the carrier's.** A fiber resumed on another thread reads and writes
  that thread's copy — in the very function that called `switch`, in a helper inlined into it, and in
  a loop around the switch. The compiler works a thread-local's address out again after every
  `switch`, at every optimization level, rather than letting the optimizer reuse the one from before
  it, which would be the old carrier's. That holds wherever the program names `switch` — a call, its
  address in a `*extern` value, a `&Fn` made of it — in any of its own modules or its packages'.
  (An address taken with `&` and kept in a variable across a switch is an ordinary pointer, and still
  names the copy it was taken from.) The standard library's own functions are compiled once for
  every program, without this: none of them switches, but one that calls back into code that does
  may go on, for the rest of that call, counting into the error trace of the carrier it began on.
- **[`sysl.threads.current()`](/library/threads/) answers the carrier** — the thread running now.
- **The [error return trace](/library/sys/) is the carrier's.** The sites it records are constants,
  never addresses in a frame, so a fiber that moves leaves nothing dangling, but a failure a fiber
  records lands in its carrier's trace among whatever else ran there. A runtime that wants each
  fiber's trace whole gives each fiber an `ErrorTraceStore` and makes it current around running it,
  on the carrier that runs it: `use_error_trace(&f.trace)` before the switch to the fiber, and
  `use_error_trace(null)` once it has switched back.
- **The overflow report needs nothing per thread**, as above.
- **A count that is not atomic is the carrier's too.** A view, a string, a `&T` or a closure held
  across a switch is given back, once the fiber resumes, on whichever carrier resumed it — with a
  plain decrement, racing anything on the first carrier that shares the same count.

### A count held across a switch is refused

So **a value whose count is not atomic may not be live across a call that can reach `switch`** —
the switch itself, or any function that calls it, however many calls down. The refusal names the
value and the call:

```sysl
import sysl.fiber.{Context, switch}

struct Carrier
    receiving: []u8

var home = Context.new()
var away = Context.new()

wait()
    switch(&away, &home)

receive(k: &Carrier, want: usize) -> int
    val room = k.receiving[0..<want]
    wait()
    int(room.len)
```

```error
'wait' can reach 'sysl.fiber.switch', which may resume this fiber on another thread, and this frame holds 'room' across the call — a count that is not atomic, which would then be changed from that thread while the one it was made on may change it too. End it before the call (in a block of its own, or in a function that returns first), or hold it as a '&sync' reference, whose count is atomic; a function whose fiber is only ever resumed on the thread it began on says so with '@pinned(thread)'
```

What is held is what a frame owns a count of at the call: a local, a binding a `match` took a share
of, a counted temporary of the expression around the call, and a parameter the function keeps, which
a direct call hands over with a count of its own
([A parameter the function keeps arrives with its count](/reference/memory/#a-parameter-the-function-keeps-arrives-with-its-count)) —
held from entry to the end of the body, as a local declared there would be. So is a parameter the
function takes a count of its own for at entry: one the body assigns a value it made, every parameter
of a function whose address is taken, of one that calls itself last (and so jumps back to its own
entry), of an `async` function, and of one something outside sysl may call (`@export`, `@section`, a
foreign convention). A parameter the function only reads is its caller's to hold, and holds nothing
here — and so is one the body only ever assigns what it was handed, walking a list or a tree its
caller holds, which the compiler reads without a count of its own. **Whether a parameter holds a
count is what the compiled body does**: the question is asked of each function the build compiles,
after it is compiled, and a function nothing calls is not asked. So a refusal at a call a parameter
may be held across is said only once the rest of the program has no error. `sysl build-lib` refuses a
local held across the call at the function in the library, since every program over the library would
be refused for it; a parameter the function keeps is left to the program that calls the function. A scalar, a `*T` and a `&sync T` are not
— the last has an atomic count. Nor is a local holding a view that owns no count: a literal's bytes,
a view of a `*T`, of an array laid in the frame or in module storage, or of another such local, so
long as nothing writes it a counted value, takes its address or binds a `ref` to it. Nor is a local
holding a view of a parameter's own storage — a slice of a view parameter, a string parameter's
bytes, an array inside a `&T` parameter's referent — which the caller holds for the whole call and
which takes no count
([A view of a parameter's storage takes no count](/reference/memory/#a-view-of-a-parameter-s-storage-takes-no-count)
says when). A view of a slice reached through a `&T`, as `room` is above, is held: the referent may
let go of that slice while the fiber is parked.

**A call the compiler writes counts as one you write does**: a `where` predicate, a `require` or an
`ensure`, a `defer` — which runs with the function's answer already in hand — and a destructor. A
destructor that can reach `switch` is refused wherever an object on the heap is let go of, whatever
else is held: until it returns, everything its thread lets go of waits behind it. A `@unique` value's
destructor runs on the value itself, and is refused only where a count is held.

A value whose block has ended before the call is not
held either, so the fix is usually to give the value a block of its own:

```sysl
import sysl.fiber.{Context, switch}

struct Carrier
    receiving: []u8

var home = Context.new()
var away = Context.new()

wait()
    switch(&away, &home)

receive(k: &Carrier, want: usize) -> int
    var got = 0

    loop
        if want <= k.receiving.len
            val room = k.receiving[0..<want]
            got = int(room.len)
        if got > 0 then return got
        wait()

val k: &Carrier = Carrier([1, 2, 3])

println(receive(k, 2))
```

```output
2
```

A parameter the function keeps has no block to end, so it is held across every call in the body
that can switch — even one after it was stored:

```sysl
import sysl.fiber.{Context, switch}

struct Holder
    name: string

var home = Context.new()
var away = Context.new()

wait()
    switch(&away, &home)

keep(s: string, out: &Holder)
    out.name = s
    wait()

val h: &Holder = Holder("")

keep("x" + "y", h)
```

```error
'wait' can reach 'sysl.fiber.switch', which may resume this fiber on another thread, and this frame holds the parameter 's' (handed over with a count of its own, which this frame then gives back or keeps) across the call
```

A parameter the body assigns a value it made takes its count at entry, so it is held across the call
wherever the assignment stands:

```sysl
import sysl.fiber.{Context, switch}

var home = Context.new()
var away = Context.new()

wait()
    switch(&away, &home)

grow(s: string)
    s = s + "x"
    wait()
    println(s)

grow("a")
```

```error
'wait' can reach 'sysl.fiber.switch', which may resume this fiber on another thread, and this frame holds the parameter 's' (kept with a count of its own, taken at entry and given back at the exit) across the call
```

One the body only ever assigns what it was handed, and does not read after the call, holds nothing:
`total` walks a list its caller holds, so its `p` takes no count, and the fiber parked in it holds
none either. (Read after the call, it would take one: while the fiber is parked other code runs, and
may let go of the list's tail —
[A local that walks storage takes no count](/reference/memory/#a-local-that-walks-storage-takes-no-count)
says when a walk is read without one.)

```sysl
import sysl.fiber.{Context, Stack, switch}

struct Node
    v: int
    next: Option[&Node]

var home = Context.new()
var away = Context.new()

wait()
    switch(&away, &home)

total(p: Option[&Node]) -> int
    var sum = 0

    while p is Some(n)
        sum += n.v
        p = n.next

    wait()
    sum

@pinned(thread)
twice()
    val list: Option[&Node] = Some(Node(1, Some(Node(2, None))))

    println(total(list))
    println(total(list))

run(p: *int)
    twice()

    loop
        wait()

var unused = 0

main()
    val stack = Stack.reserve(64 * 1024).unwrap()

    away = Context.start(stack, &run, &unused)

    for _ in 0..<3
        switch(&home, &away)
        println("main again")
```

```output
main again
3
main again
3
main again
```

**A body whose fiber is only ever resumed on the thread it began on says so with
`@pinned(thread)`**, and holds what it likes. The program's `main` and the entry file's statements
need not: they run on the main thread's own stack, which is resumed only on that thread. Each body
says it for itself — a function a pinned one calls is asked on its own, and so is a closure written
inside one. Only a call the compiler can follow is asked about: a call through a function value or a
trait object is not.

```sysl
import sysl.fiber.{Context, Stack, switch}

struct Pair
    home: Context
    fiber: Context

var pair = Pair(Context.new(), Context.new())

greet(p: *Pair)
    println("in the fiber")
    switch(&p.fiber, &p.home)

@pinned(thread)
drive()
    val stack = Stack.reserve(64 * 1024).unwrap()
    val name = "home " + "side"

    pair.fiber = Context.start(stack, &greet, &pair)
    switch(&pair.home, &pair.fiber)
    println(name)

drive()
```

```output
in the fiber
home side
```

A context made with `Context.new()` for a thread's **own** stack is resumed only on that thread: the
stack is the thread's, and the thread may end.

```sysl
import sysl.fiber.{Context, Stack, switch}
import sysl.threads.{ScopeSlot, scope_in}

@thread_local
var carrier: int = 0

struct Hop
    home: Context
    away: Context
    fiber: Context

hop(h: *Hop)
    println(s"first on carrier $carrier")
    switch(&h.fiber, &h.home)
    println(s"then on carrier $carrier")
    switch(&h.fiber, &h.away)

elsewhere(h: *Hop)
    carrier = 2
    switch(&h.away, &h.fiber)

var hopper = Hop(Context.new(), Context.new(), Context.new())

main()
    carrier = 1

    val stack = Stack.reserve(64 * 1024).unwrap()

    hopper.fiber = Context.start(stack, &hop, &hopper)
    switch(&hopper.home, &hopper.fiber)

    var slots: [1]ScopeSlot = [ScopeSlot.new(); 1]

    scope_in(slots[..], (s) -> s.start(&elsewhere, &hopper))
    println(s"main on carrier $carrier")
```

```output
first on carrier 1
then on carrier 2
main on carrier 1
```

## Backtraces, debuggers and sanitizers

The frame a fiber's entry is called from has a **zero frame pointer**, and its return address is
marked undefined in the unwind tables, so `backtrace()`, a sampler, a crash report or a debugger walks
a fiber's stack from where it is down to its entry and stops there, rather than wandering off the top
of the mapping. In lldb a fiber's `bt` ends at the entry, with `sysl_fiber_boot` — the library's
few instructions that call it — as the last frame.

Under AddressSanitizer (`SYSL_EXTRA_CFLAGS="-fsanitize=address -g"`) every switch tells the sanitizer
which stack it is moving to, with `__sanitizer_start_switch_fiber` and
`__sanitizer_finish_switch_fiber`, so a fiber's stack is checked like any other and a switch is not
mistaken for a stack-buffer overflow.
