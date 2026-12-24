---
title: The core module
summary: "`sysl` itself — the names every program has without asking: rendering, hashing, subscripting, iteration, callables, and the two ways a program stops."
weight: 10
---

**Every declaration in `sysl`, with its signature:** [the generated API page](/api/sysl/#index). This page is the argument — what the module is for, and how its pieces fit; that one is the list.

`sysl` is the one module a program does not import. Every other module in this section — `sysl.buf`,
`sysl.text`, `sysl.io` and the rest — is an offer, reached by name or by an `import`. The core is
what arrives unasked-for, and the reason it does is narrow: **a program cannot avoid needing what the
language desugars onto**, or what every program calls: `println(x)` is a call to a library function.
`?` unwraps a library enum.
`a + b` is a library trait's method. A language whose own forms reach names a program had to import
first would be a language with a required import, which is a worse thing than an auto-imported
module.

So the rule for what belongs here is not "useful" — a growable sequence is useful and lives in
`sysl.buf`. It is **reached by the language itself**, or so close to that as to make no difference.

```sysl
var maybe: Option[int] = Some(3)

println(maybe.unwrap_or(0), "— and not one import above this line")
```

```output
3 — and not one import above this line
```

## What is in it

| area | names | where it is written up |
|---|---|---|
| absence and failure | `Option`, `Result`, `Fallible` | [errors and contracts](/reference/errors/) |
| stopping | `panic`, `assert`, `exit` | below, and [attributes](/reference/attributes/) for `@test` — whose `skip(why)` is imported from `sysl.testing` |
| rendering to standard output | `println` and `print`, and below them `prints`, `putbytes`, `encode_utf8`; the sink itself, `Stdout` and `stdout` | below |
| rendering to standard error | `eprintln`, `eprint`, `eprints`, `eputbytes`; the sink itself, `Stderr` and `stderr` | below |
| rendering to a sink | `Display`, `FormatSpec`, `Writer`, `Counting`, the `display_*` family | below |
| hashing | `Hash`, `hash_u64`, `hash_u128`, `hash_bool`, `hash_str`, `ByAddress` | below |
| a float's encoding | `FloatBits`: `bits`, `from_bits` | below |
| destruction | `Drop` | [the memory model](/reference/memory/) |
| operators | `Add`, `Sub`, `Mul`, `Div`, `Rem`, `BitAnd`, `BitOr`, `BitXor`, `Shl`, `Shr`, `Neg`, `Not`, `Eq`, `Ord` | [expressions](/reference/expressions/) |
| a three-way comparison | `Order` (`Less`, `Equal`, `Greater`), which `Ord.compare` answers | [cmp](/library/cmp/) |
| their identities | `Zero`, `One` | [expressions](/reference/expressions/), and [math](/library/math/) |
| storage whose every bit pattern is a value | `AnyBits` | below |
| crossing a concurrency domain | `Send`, `Share` | [the memory model](/reference/memory/#send-and-share--the-rule-given-a-name) |
| conversion between two types | `From` | [errors and contracts](/reference/errors/#a--converts-through-from) |
| a range as a value | `Range` | [expressions](/reference/expressions/), and [seq](/library/seq/) |
| subscripting and walking | `Index`, `IndexSet`, `Iterate`, `Walk` | below |
| calling | `Fn0` … `Fn4`, and `FnN` at every wider arity | below |
| the platform | `os`, `cpu`, `cpu_count` | below |

**None of it is a language feature.** `Option` is a generic enum, `Display` is a trait, `panic` is a
function that prints and exits. What the compiler knows is a short list of *names* — it asks
`Option` for its variants when it lowers a `?`, and `Display` how a value renders in an
interpolation hole — and it implements none of the behaviour behind them. Writing a `println` of
its own is something a program can do; rewriting `?` is not.

## `From` — a value of one type built from a value of another

**`From[T]` is how a type accepts a conversion from a type it does not own.** The parameter is the
**source** and `Self` is the destination, which is the direction that matters: the block is written
where the destination is, so a program's own error type can accept a library's without the library
having heard of it. Written the other way round, the orphan rule would put every conversion in
whichever module lost the argument.

```sysl
struct Celsius
    deg: real

struct Fahrenheit
    deg: real

impl From[Celsius] for Fahrenheit
    from(value: Celsius) -> Fahrenheit = Fahrenheit(value.deg * 9.0 / 5.0 + 32.0)

impl From[int] for Fahrenheit
    from(value: int) -> Fahrenheit = Fahrenheit(real(value))

println(Fahrenheit.from(Celsius(100.0)).deg, Fahrenheit.from(70).deg)
```

```output
212 70
```

A type may implement it **several times over** — the two blocks above are one type accepting two
sources — and a call says which it means by the argument it wrote.

**`?` is the one thing in the language that reads it**, and it is what makes two layers of error type
compose; see [errors](/reference/errors/#a--converts-through-from). Everywhere else it is an ordinary
trait a program declares and calls for itself.

## `AnyBits` — storage whose every bit pattern is a value

**`AnyBits` is the types for which storage nobody wrote still holds a value** — an unspecified one,
never an invalid one. It declares nothing, and its membership is the compiler's: a type is one
where every part of it is

- an integer of a whole number of bytes (`u8` … `u128`, `i24`), a float, or a fixed-point number of
  whole bytes (`q15`);
- a raw pointer `*T`, or a function pointer `*extern(…) -> R` — one may already be `null`, and
  calling one that names no function is the same act as dereferencing a `*T` that names nothing;
- or an array, a vector (`<4>f32`), a struct or a union (`reference/types.md § Unions`) made only
  of those, padding and all. A field of a bitfield struct is a few bits of one integer, so it counts
  as an integer unless it is an enum.

Everything with a bit pattern that is no value is out: a `bool` (only 0 and 1 are), an enum (only its
variants' numbers are), a `char` (most numbers are not a scalar value), a subtype with a range or a
predicate, and whatever names something the program made — `&T`, `weak T`, a string, a slice.
**An integer that is not a whole number of bytes is out too**: a `u12` sits in two
bytes of its slot, and the four bits above it are not its own, so storage nobody wrote holds a `u12`
whose stored form no `u12` has.

```sysl
same_size[T: AnyBits](x: T) -> usize = sizeof(T)

struct Sample
    at: *u8
    level: f32
    pair: [2]u16

var x: u8 = 0

println(same_size(1u32), same_size(Sample(&x, 0.5f32, [1u16, 2])))
```

```output
4 16
```

A type outside it is refused at the bound, with the part of it that has a bit pattern no value has:

```sysl
same_size[T: AnyBits](x: T) -> usize = sizeof(T)

struct Flagged
    n: u32
    on: bool

println(same_size(Flagged(1, true)))
```

```error
'same_size' requires its type parameter 'T' to implement 'AnyBits', but Flagged does not — storage nobody wrote would not hold a valid value of it: its field 'on' is bool — a 'bool' is 0 or 1, and its byte can hold 254 numbers that are neither
```

**Nothing implements it**, as nothing implements `Integer`: a type is one or it is not.

```sysl
struct Flag
    on: bool

impl AnyBits for Flag
```

```error
'AnyBits' names a family of types the compiler settles, so nothing implements it — a type is one of them or it is not, and 'Flag' is not
```

Unlike `Integer` it is not a family a blanket `impl` is written over: it holds every integer, and a
blanket over each would be two implementations at every one of them. What reads it is
[`Buf`'s `spare` and `set_len`](/library/buf/#filling-the-spare-room), which
take a buffer's unwritten room into its length.

## Stopping the program

Two functions stop a program on purpose, and both are ordinary sysl:

```sysl
@track_caller
panic(msg: string, file: string = "", line: long = 0) -> never
    prints("panic: ")
    prints(msg)
    report_tail(file, line)

@track_caller
assert(cond: bool, msg: string = "", file: string = "", line: long = 0)
    if !cond then
        if msg.len == 0 then panic("assertion failed", file, line)
        else panic(msg, file, line)
```

`panic` returns [`never`](/reference/types/), so a call to it is an expression of any type — which
is what lets it sit in one arm of a `match` whose other arms produce values, exactly as `unwrap`
does.

**The message is optional, because a failure names the line it happened on.** Both are
[`@track_caller`](/reference/attributes/#track_caller--a-function-that-reports-its-callers-line), so
`report_tail` asks `caller_location()` and is told the line that called `assert` — and where that
call is in a `@track_caller` function of your own, the line that called *it*. Write a message where
it says something the condition does not; leave it out where the condition speaks for itself.
`file` and `line` are there for a caller with a location of its own to report instead.

A checking function of your own gets the same report by being marked `@track_caller` too:

```sysl
@track_caller
check_positive(n: int) = assert(n > 0, "not positive")
```

A failed `check_positive(-1)` names the line that called `check_positive`, not the line inside it.
The location is written with `prints` instead of an interpolated string, because building a string
makes heap storage, which would put `assert` out of reach of a module that declared
[`@no_alloc`](/reference/attributes/) — the module that wants an assertion most.

```sysl
divide(a: int, b: int) -> int
    assert(b != 0)
    a / b

println(divide(84, 2))
```

```output
42
```

## `assert_eq` — the assertion that says what the values were

`assert(a == b)` names the line, so you know *which* check broke. You then run the program again to
find out what the two values actually were — and running it again is exactly what the report could
have saved you.

```sysl
assert_eq[T: Eq + Debug](got: T, want: T, msg: string = "", …)
assert_slice_eq[T: Eq + Debug](got: []const T, want: []const T, msg: string = "", …)
```

```sysl
sum(xs: []const int) -> int
    var total = 0

    for x in xs
        total = total + x

    total

assert_eq(sum([1, 2, 3]), 6)
assert_eq(sum([1, 2, 3]), 6, "the running total")
println("both held")
```

```output
both held
```

**The bound is `Eq + Debug` and not `Eq` alone**, which is what lets the report say what the two
values were rather than only that they differed. Every type has a
[`Debug`](/reference/traits/#every-type-has-a-debug), so the bound asks nothing more of a type than
`Eq`; and the report shows each side through it, so a string keeps its quotes and `got "1", want 1`
cannot read as two equal values. Both halves are written for an [`Option` and a
`Result`](/reference/errors/), so a function answering with one is asserted about directly:

```sysl
first_even(xs: []const int) -> Option[int]
    for x in xs
        if x % 2 == 0 then return Some(x)

    None

assert_eq(first_even([1, 4, 6]), Some(4))
assert_eq(first_even([1, 3]), None)
println("both held")
```

```output
both held
```

A failure prints the pair, in the order it is read in — what happened, then what was meant to:

```sysl
val total = 2 + 3

println("checking")
assert_eq(total, 6, "the running total")
```

```output panic
checking
panic: the running total: got 5, want 6 (main.sysl:4)
```

Each side is shown through its `Debug`, so a string is quoted and a struct with no `Display` shows
its fields:

```sysl
struct Point
    x: int
    y: int

impl Eq for Point
    eq(self, rhs: Self) -> bool = self.x == rhs.x && self.y == rhs.y

assert_eq(Point(1, 2), Point(1, 2))
println(f"${"1"}%? ${Point(1, 2)}%?")
```

```output
"1" Point(x: 1, y: 2)
```

and a failed `assert_eq("1", "2")` reads `panic: got "1", want "2"`.

**Why this is a function and not advice to write the message yourself.** The hand-written form is
`assert(a == b, s"got $a, want $b")`, and it has two costs: it evaluates each side twice, and it
builds a string. Building one makes heap storage, which puts it out of reach of a module that
declared [`@no_alloc`](/reference/attributes/) — the module that wants an assertion most. Rendering
through `Debug` into the output costs neither.

**One function rather than one per type.** `Eq` says the comparison means something and `Debug`
says how the value is shown, which together are the whole of what a report needs.

**`assert_ne` is the same check turned over**: it takes the same bound and the same trailing
parameters, and fails when the two are equal.

```sysl
assert_ne[T: Eq + Debug](got: T, unwanted: T, msg: string = "", …)
```

```sysl
assert_ne(1 + 1, 3)
assert_ne("a", "b", "different names")
println("both held")
```

```output
both held
```

The two are equal when it fails, so the report shows the value once, through its `Debug`, a string
keeping its quotes:

```sysl
println("before")
assert_ne("x", "x")
```

```output panic
before
panic: got "x", want anything else (main.sysl:2)
```

A failing call stops the program with status 134 (`abort`'s, as every panic does), after printing
`before`; standard error carries the report, with the message ahead of it where one was given.

`assert_slice_eq` earns a name of its own, and it is worth being exact about what for now that
[a slice is `Eq` and `Display`](#a-slice-or-an-array-of-anything-equatable) and so reaches
`assert_eq` like anything else. Both work; they answer differently:

```sysl
val got = [1, 2, 4]

assert_eq(got, [1, 2, 3])
```

```output panic
panic: got [1, 2, 4], want [1, 2, 3] (main.sysl:3)
```

```sysl
val got = [1, 2, 4]

assert_slice_eq(got, [1, 2, 3])
```

```output panic
panic: got 4, want 3 at index 2 (main.sysl:3)
```

The first is `assert_eq` — the two sequences. The second is `assert_slice_eq` — where they part.
Reach for `assert_eq` where the sequences are short enough to read side by side, and for
`assert_slice_eq` where they are not: it checks the lengths first — a length mismatch explains every
index after the shorter one — and otherwise names the first index the two disagree at, with both
elements at it:

```sysl
val got = [1, 2]

assert_slice_eq(got, [1, 2, 3])
```

```output panic
panic: got 2 elements, want 3 (main.sysl:3)
```

```sysl
val got = [1, 2]

assert_slice_eq(got, [1, 5])
```

```output panic
panic: got 2, want 5 at index 1 (main.sysl:3)
```

**Floats use a different pair, in [`sysl.math`](/library/math/).** `==` is the wrong question to ask
about a float, so `assert_approx_eq` and `assert_approx_eq_rel` take a tolerance and are built on
`approx_eq` / `approx_eq_rel`, which is where the right question already lives.

**These are the *runtime* half of the language's checking, and they are not the same half as
[contracts](/reference/errors/).** A `require` clause is a promise about a **call**, checked where
the call arrives. `assert` is a promise about a **moment**, checked where the moment is. A function
whose fifth statement has just computed something it can verify has no contract to hang that on —
the contract was about the arguments, four statements ago.

They also stop the program *differently* from the checks the compiler inserts, and the difference is
visible:

| stopped by | what you see | exit status |
|---|---|---|
| a compiler-inserted check (a bounds test, a broken contract) | everything printed before it, then one line on stderr naming the check and where it was | the platform's signal status for a trap (133) |
| `panic`, `assert`, `unwrap`, `expect` | everything printed before it, then `panic: <message>` on stderr | `abort`'s (134) |

That is not an inconsistency. A trap is for a check the *language* makes, where the source line
already says the rest, so its line only says which check failed; `panic` is for a check a *program*
makes, about something it knows and the compiler does not, where the message is the entire point.
Both are reported through the `sysl_trap` hook before the program stops, which a host or a board
may replace. The full account is on [errors and contracts](/reference/errors/#what-stopping-looks-like).

### Choosing an exit status

`exit` is the third name here and the only `extern` the core offers rather than keeps:

```sysl
extern exit(code: int) -> never
```

It takes no link name where the four platform externs in [`sysl.sys`](/library/sys/) all take one,
because it is not a platform detail — it is the hosted exit, the thing `panic` and `unwrap` stop
with, and a program stopping itself writes exactly the same call.

**It is how a program chooses its own status, and it prints nothing.** That is the pairing worth
naming, because the two halves are asked for together and are answered from opposite directions:
`main` may answer nothing or a `Result[unit, E]` and [nothing else](/reference/modules/#where-a-program-starts)
— a status is one byte and a return type is a value — and `Err(e)` exits non-zero having *also*
written `error: <e>`, which is a second line a program that has already reported its own failure did
not ask for.

```sysl
println("done")
exit(0)
```

```output
done
```

**Nothing the runtime added** — that is the whole of what the call buys, and the status is the
argument. `exit(3)` is the same line with a different number, and a program that has already printed
its own diagnostic ends that way:

```sysl
println("no such file: notes.txt")
exit(3)
```

The program's own message, the status it chose, and no `error:` line. A CLI that renders a caret and
a line number wants exactly that: a message for a person and a status for the parent process, which
are two different things everywhere else too — C's `exit(3)`, Go's `os.Exit`, Rust's
`std::process::exit`, Python's `sys.exit`.

(The second block is shown rather than run: this page's programs are executed and their output
compared, and one that deliberately exits non-zero would be reported as a failure.)

Its result type is `never`, so the call is an expression that never comes back and a function ending
in one owes no other answer.

## Which machine the program was compiled for

`os()` and `cpu()` answer the platform as a value.

```sysl
println(os() == MacOS || os() == Linux || os() == Windows)
println(cpu() == Aarch64 || cpu() == X86_64 || cpu() == Riscv64 || cpu() == X86)

val leaf = os() match
    MacOS -> "Library/Caches"
    Windows -> "AppData"
    _ -> ".cache"

println(leaf.len > 0)
```

```output
true
true
true
```

**`cpu_name` and `target_name` are the same facts as text**, for a sentence: `cpu_name` is the word
`#if` tests (`"aarch64"`, `"thumb"`), and `target_name` is the name `--target` takes
(`"thumb-freestanding"`), which is the compiler's
[`__TARGET__`](/reference/lexical/#__target__-is-the-targets-name). Both are constants, so they fold —
in an `if const`, a `compile_error`, a `const` function — and cost a bare-metal build nothing.

```sysl
println(cpu_name == "aarch64" || cpu_name == "x86_64" || cpu_name == "riscv64" || cpu_name == "x86")
println(target_name.starts_with(cpu_name))
println(target_name == __TARGET__)
```

```output
true
true
true
```

```sysl target=thumbv7em-freestanding
compile_error(s"built for $target_name, a $cpu_name")
```

```error
built for thumbv7em-freestanding, a thumb
```

`Os` is `MacOS`, `Linux`, `Windows`, `Freestanding`, `Android` and `Wasi`; `Cpu` is `Aarch64`, `X86_64`,
`Riscv64`, `Riscv32`, `Thumb`, `Wasm32`, `X86` and `Craft`. Both derive `Display`, so `os().to_string()`
is the name it is written with.

**They are constants, not queries.** A sysl program is compiled for exactly one target, so the
answer is something the compiler already holds: there is nothing to look up at run time, and a
freestanding target pays exactly as much for them as a hosted one, which is nothing.

**What they add over [`#if`](/reference/attributes/#if--gating-lines-before-the-lexer) is expression
position.** A `#if` gates *lines*, before the lexer, so a program could already define a different
`val` per platform — what it could not do is compare a platform, pass one to a function, or `match`
on one. That is the whole of the difference, and it is why these exist beside a directive that has
been there all along.

**The two vocabularies are the same words on purpose.** `#if macos` and `os() == MacOS` ask one
question, and `Os` has a `Freestanding` member because a target with no operating system under it is
still a target with an answer. `Android` is its own case rather than a kind of `Linux`: what a
program asking this wants to know is which libc and which conventions it has, and Bionic is neither
glibc's. A program that means either writes `os() == Linux || os() == Android`.

`Wasi` is the same distinction on the other side of the same question: `Wasm32` is the processor, and
both wasm [targets](/getting-started/cli/#targets) answer it — what tells them apart is whether there
is a libc and a host underneath, which is `os()`. A module built for `wasm32-unknown-unknown` answers
`Freestanding`.

`Thumb` rather than `Arm` for the same reason — a Cortex-M executes Thumb and nothing else, and it is
the instruction set that a program gating on a processor has to be right about. A program that wants
an **address width** should ask for one: `sizeof(usize)` is that question, and it is right for a
processor this list has not got yet.

**`cpu_count()` is the one question here that is not about the target.** It answers how many logical
processors are online on the machine the program is *running* on — the number to size a pool of
workers by — so the same binary answers differently on a laptop and a build server. It is never less
than one. It needs an operating system to ask, and says so — a module that has given up `os` is
refused at the call — and where there is no POSIX `sysconf` to ask, a freestanding image or WASI, it
answers one.

```sysl
println(cpu_count() >= 1)
```

```output
true
```

## Rendering to standard output

`println(a, b, c)` writes each value as it renders, a space between them, and a newline at the end.
It is an ordinary library function ([below](#println-print-eprintln-and-eprint-are-ordinary-functions)),
and **like any call, it evaluates every argument, left to right, before it writes anything**: what an
argument prints itself comes out before the line, and an argument that traps, panics or returns
through `?` leaves nothing of the line behind. `print` is `println` without the newline, as
`eprint` is `eprintln` without one ([below](#print-and-eprint-write-no-newline)).

```sysl
f() -> int
    println("inside f")
    1

println("a", f())
```

```output
inside f
a 1
```

| static type | what it writes |
|---|---|
| `string` | the bytes, as they are |
| any signed integer | its decimal digits, as `%lld` writes them, divided out in sysl |
| any unsigned integer | its decimal digits, as `%llu` writes them |
| `real` | the fewest digits that read back, positionally — Rust's `{}` |
| `f32`, `f16`, `bf16`, `f128` | the same rule at the float's own width |
| `bool` | `true` or `false` |
| `char` | UTF-8 encoded in sysl, not by C |
| anything else | its `Display`, or its `Debug` where it has no `Display` |

```sysl
println(42, 3.5, true, 'é', "text", 7)
println(1.0 / 3.0)
```

```output
42 3.5 true é text 7
0.3333333333333333
```

**A float prints exactly as Rust's `{}` (its `Display`) prints the same value at the same width**:
the fewest decimal digits that read back as that value of that type — the closest of those, and of
two equally close the larger — written out positionally. There is never an exponent and a whole
number has no `.0`; `-0`, `inf`, `-inf` and `NaN` name the rest. The same rule is what `str`, a bare
interpolation hole and a float's `Display` write, so a number reads the same whichever of them it
went through.

```sysl
println(1e20, 1e-7, 1.0, -0.0, 0.1 + 0.2)
println(f32(0.1), f32(1.0) / f32(3.0), f16(0.1))
```

```output
100000000000000000000 0.0000001 1 -0 0.30000000000000004
0.1 0.33333334 0.1
```

Each width is read at its own width: `f32(0.1)` is `0.1`, the digits an `f32` needs, though the same
value widened to a `real` needs seventeen. The digits are found in sysl and written straight to the
output, so printing a float needs no C library and no allocator and prints the same on a board as on
a desktop. A specifier — `${x}%.3f`, `${x}%g` — keeps its C meaning
([`sysl.fmt`](/library/fmt/#floats) has the rules), and [`shortest`](/library/fmt/#the-shortest-reading)
is the same digits in `%g`'s spelling, exponent and all.

Below `println` are `prints`, which writes a string's bytes, and `putbytes`, which writes any bytes.
Neither adds a separator or a newline — the space between `println`'s arguments is `println`'s own
(and `print`'s):

```sysl
prints("-7")
prints("|")
putbytes("é|end\n".bytes)
```

```output
-7|é|end
```

### `println`, `print`, `eprintln` and `eprint` are ordinary functions

**`println` is library code, not a desugaring**: a function taking a pack of the call's arguments (`xs: ..A`,
[a pack may collect the rest of a call](/reference/generics/#a-pack-may-collect-the-rest-of-a-call)),
so it is shadowed like any other name, can be forwarded to, and works on a value whose type is
unbounded. Every argument is evaluated, left to right, before any byte is written.

**A value renders through its `Display` where its type has one, and through its `Debug` otherwise**,
so `println(p)` works for any struct or enum. A scalar renders without allocating: an integer at any
width into the frame, a string straight to the sink.

```sysl
struct Point
    x: int
    y: int
end Point

show[T](x: T) = println(x)

println(1, "two", 3.5, true, 'c')
println(Point(1, 2), Some(3))
println()
show(u128(340282366920938463463374607431768211455))
show(Point(3, 4))
```

```output
1 two 3.5 true c
Point(x: 1, y: 2) Some(3)

340282366920938463463374607431768211455
Point(x: 3, y: 4)
```

**A subtype prints as the integer it holds**, whatever its range: the digits are worked out in the
type it is built on ([`T::Base`](/reference/reflection/#what-a-subtype-is-built-on)), so a range
that excludes zero or cannot hold ten prints as well as `int` does. A `new` type with an
`override impl Display` prints through it:

```sysl
type Mid = int within 20..30
type Neg = int within -9..-1
type Stamp = new int

override impl Display for Stamp
    display(self, out: *Writer, fmt: FormatSpec) = display_str("#" + int(self).to_string(), out, fmt)

val m: Mid = 25
val n: Neg = -9

println(m, n, Stamp(7))
```

```output
25 -9 #7
```

`eprintln` is the same on standard error. The two forms without a newline are
[`print` and `eprint`](#print-and-eprint-write-no-newline). `eprintln` and `eprint` write through
`eputbytes` as `eprints` does, so a freestanding target needs nothing more than for `println`.

```sysl
eprintln("to the diagnostic stream", 1)
eprint("no newline")
println("standard output")
```

```output
standard output
```

### `print` and `eprint` write no newline

**`print` is `println` without the newline, and `eprint` is `eprintln` without it**, on standard
output and standard error. The rendering, the space between arguments, the order of evaluation and the
sink are `println`'s; there is no space after the last argument, and `print()` writes nothing. So
a `print` followed by a `println` makes one line:

```sysl
print("n = ")
print(1, "of", 3)
println(" done")
print()
println("a", "b")
```

```output
n = 1 of 3 done
a b
```

A program's own `print` — a function, a local, a parameter or a method — is found before the library's,
as with any other name. Writing a string's bytes with no rendering at all is `prints`.

### Printing waits for a full pipe, and loses nothing

**`println` and everything else that writes to `stdout()` or `stderr()` wait until a full pipe or
terminal takes the rest, even where the descriptor is in non-blocking mode.** The mode belongs to the
open file rather than to the program: a shell, a parent process or a C library sharing it can turn it
on under a program that never asked. The bytes that do not fit wait and arrive once, in order, and the
mode is left as it was. `flush()`, a normal end of the program and a trap wait in the same way. A reader
that has closed, or a full disk, ends the wait. To be told that there is no room instead of waiting,
write through a [`File`](/library/fs/) with `write_some`.

C's own `printf` in the same program keeps C's behaviour: where it is the call that finds the shared
buffer full, a non-blocking descriptor can still lose what the buffer held. Calling `flush()` before
handing over to C leaves it nothing of the program's to lose.

### Everything goes through one sink, and that is not incidental

`putbytes` is the bottom of the whole surface. Every function above writes through it, including the
numbers — they render into a stack buffer and then hand the bytes here.

Two mechanisms would mean two buffers, and output emerging in an order the program did not write.
That is the entire reason for the shape.

Where there is a C library it hands the **whole buffer** to stdio's `stdout` in one call. The call is
*counted* rather than terminated, and that is the point of choosing it: a sysl `string` may hold an
interior NUL, and every other shortcut through C stops at one — `puts`, `%s`, even `%.*s`. It stays on
stdio rather than a raw `write(1, …)` because C in the same program printing with `printf` or
`putchar` shares stdio's buffer, and one queue is what keeps the two in the order they were written.

A freestanding target has no stdio, so there it writes a byte at a time through the `putchar` the
board supplies:

```sysl
putbytes(b: []const u8)
#if hosted
    var at: usize = 0

    while at < b.len
        val k = sysl_stdout_write(&b[at], b.len - at)

        if k == 0 then return

        at += k
#else
    for i in 0..<b.len
        sysl_putchar(int(b[i]))
#endif
```

A short answer is looped over, and one that took nothing ends the loop — the stream has failed, and
there is nowhere left to report that to.

**`putbytes` is one of exactly two functions a freestanding target has to replace.** Swap its body
for a `write` syscall and [`FdReader.read`](/library/io/)'s for a `read` one, and the entire surface
above both is unchanged — every renderer, every `Display`, every `f"…"` in the program.

### `encode_utf8` — a character's bytes, without printing them

```sysl
encode_utf8(ch: char, into: []u8) -> usize
```

`println` of a `char` encodes rather than handing the character to `snprintf`, which has no
conversion that takes a code point — and what it uses is this, which any program may call. It writes into storage the
caller owns and answers how many bytes it wrote. No character needs more than four, so a `[4]u8` is
always enough and always on the stack, which is what keeps it usable where there is no allocator.

```sysl
var b: [4]u8

println(encode_utf8('A', b[0..<4]), encode_utf8('é', b[0..<4]), encode_utf8('☃', b[0..<4]))

var n = encode_utf8('é', b[0..<4])

println(b[0], b[1], n)
```

```output
1 2 3
195 169 2
```

**It is here in `sysl` rather than beside `from_utf8` in [`sysl.text`](/library/text/), and that
placement is forced.** A submodule may name the standard module freely and the standard module may
not name back, so an encoder over there would be one `println` could not call — and the second encoder
that would then be written for it is exactly the hand-rolled copy this function exists to prevent.
The library carried four of them before it had this one.

A slice shorter than four bytes is a mistake in the program rather than a truncation, and the bounds
check says so: how many bytes are needed is not known until the character has been looked at, so
there is no honest answer to "it did not fit" that is cheaper than having room.

### The other stream

A program's *answer* and its *complaints* go to different places, so that a run whose output is being
captured does not have the complaint land in the middle of the answer, and a redirect that keeps the
answer still lets a person see what went wrong. `eprints` writes a string to standard error, and
`stderr()` is the same destination as a `Writer`, for a value rendering itself through its own
`Display`:

```sysl
prints("the answer\n")
eprints("something to say about it\n")
```

```output
the answer
```

The page shows only the first line because only the first line went to standard output — which is the
whole point of the distinction, and is what [`sysl.args`](/library/args/) relies on when it puts a
usage error on one stream and its `--help` on the other.

This half goes through `write` directly rather than a byte at a time, because there is no buffer
between it and the descriptor: a diagnostic written just before a program stops has to have left
before it does, which is the same reason C leaves standard error unbuffered. A short write is looped
over, since a signal may cut one anywhere.

## Rendering to a sink

Standard output is one destination. A value that knows how to render itself renders into a
**`Writer`** instead, and that is what `Display` is:

```sysl
struct FormatSpec
    width: int
    prec: int
    left: bool

trait Display
    display(self, out: *Writer, fmt: FormatSpec)

trait Writer: Fallible
    write(*self, bytes: []const u8)
```

Three decisions are packed into those six lines.

**A value writes rather than returns.** `display` produces no `string`, so rendering costs no
allocation and a module under [`no alloc`](/reference/modules/) can still log. `x.to_string()` is then not
a separate mechanism — it is this same rendering aimed at a buffer.

**The sink is `*Writer`, a trait object.** So a rendering is written once against any sink, and a
kernel that has a UART and no standard output supplies one with an ordinary `impl`.

Standard output itself is one of those ordinary impls, and the library declares it — `Stdout`, a
struct with no fields, because a destination fixed at compile time keeps nothing. `stdout()` hands
one out, and it is what `println` writes a value's own rendering into:

```sysl
struct Marked
    n: int

impl Display for Marked
    display(self, out: *Writer, fmt: FormatSpec)
        display_str("<", out, fmt)
        display_int(long(self.n), out, fmt)
        display_str(">", out, fmt)

show(where: *Writer, m: Marked)
    m.display(where, FormatSpec(0, -1, false))
    where.write("\n".bytes)

var mine = Stdout()

show(stdout(), Marked(1))
show(&mine, Marked(2))

println(Marked(3))
```

```output
<1>
<2>
<3>
```

That the destination is a **value** rather than a fixed global is what lets `show` take it as a
parameter. Nothing above is privileged: a program pointing `show` at a UART writes another
`impl Writer` and passes that instead.

**`Writer` requires `Fallible`** rather than declaring a `failed` of its own, because
[`Reader`](/library/io/) needs the same question answered and an open file is both. Two traits may
each declare a member of one name — a call says which by naming the trait — but `failed` takes no
arguments, so at a call on a file there would be nothing to say which was meant. One required trait
makes the question go away rather than move it. `Fallible` is on [errors and
contracts](/reference/errors/), with the reason a stream **latches** instead of returning.

### A specifier is the whole value's field

**A `FormatSpec` describes the field the *whole value* occupies, not the field each of its parts
does.** `%8s` on a complex number asks for the complex number in eight columns; it does not ask for
an eight-column real part followed by an eight-column imaginary one.

That is a contract on the implementation rather than something the language enforces, and the
`Marked` above quietly breaks it. It forwards its `fmt` to all three of its `display_*` calls, which
is invisible while the spec is neutral — every rendering on this page so far has passed
`FormatSpec(0, -1, false)` — and is not invisible under a width:

```sysl
import sysl.buf.byte_sink

struct Marked
    n: int

impl Display for Marked
    display(self, out: *Writer, fmt: FormatSpec)
        display_str("<", out, fmt)
        display_int(long(self.n), out, fmt)
        display_str(">", out, fmt)

var sink = byte_sink()
var out: *Writer = &sink

Marked(3).display(out, FormatSpec(6, -1, false))

putbytes(sink.text())
prints("|\n")
```

```output
     <     3     >|
```

Eighteen columns where six were asked for, because each part took the field in turn.

**An implementation that renders more than one part therefore has to know what those parts came to
before it can pad**: render them with a neutral spec, find the width they occupied, pad once with the
spec the caller gave, and render for real. The library supplies two ways to find that width, and they
are not interchangeable.

#### `Counting` — the width without the bytes

`Counting` is a `Writer` that keeps the length of what it is handed and drops it. Running the parts
through one answers *how wide did this come out* and stores nothing, so the rendering costs a second
pass and no allocation — which is what every multi-part `Display` in the library does, `[]T`,
`Option`, `Result` and `Complex[F]` alike. `Marked` written properly:

```sysl
struct Marked
    n: int

render_marked(m: Marked, out: *Writer)
    display_str("<", out, FormatSpec(0, -1, false))
    display_int(long(m.n), out, FormatSpec(0, -1, false))
    display_str(">", out, FormatSpec(0, -1, false))

impl Display for Marked
    display(self, out: *Writer, fmt: FormatSpec)
        var pad = 0

        if fmt.width > 0
            var count = Counting(0)
            var sink: *Writer = &count

            render_marked(self, sink)
            pad = fmt.width - int(count.n)

            if pad < 0 then pad = 0

        if !fmt.left then display_fill(out, 32, pad)

        render_marked(self, out)

        if fmt.left then display_fill(out, 32, pad)
    end display

println(Marked(3))
println(f"[${Marked(3)}%6s]")
println(f"[${Marked(3)}%-6s]")
```

```output
<3>
[   <3>]
[<3>   ]
```

**Note what the parts are handed and what they are not.** `render_marked` gives each piece the
neutral `FormatSpec(0, -1, false)`; `fmt` is read by `display` alone, and only for its width and its
justification. The `if fmt.width > 0` is why an ordinary `println` still costs one pass — nothing is
measured when nobody asked for a field.

#### `ByteSink` — when the bytes themselves are wanted

[`sysl.buf`](/library/buf/) carries `ByteSink`, which keeps what is written into it. That is the
answer when the rendering has to go somewhere that is not a stream — handed back as a `string`,
compared, stored. It costs an allocation, so it is not the one to reach for when all that was needed
was a width.

**A single-part rendering has nothing to gather**, and passing `fmt` straight through is right for
it. `Marked` is a three-part rendering wearing a one-part shape, which is the whole of what makes it
the example rather than the counter-example.

### The `display_*` family

Every rendering the language does ends up in this family, one function per shape:

| function | renders |
|---|---|
| `display_str` | a `string`; precision **truncates** |
| `display_int`, `display_uint` | an integer a caller already holds at **64 bits**; precision is a **minimum digit count**, zero-filled |
| `display_real` | a float; precision is **significant digits**, defaulting to 6 and capped at 40 |
| `display_real_shortest` | a float at the **shortest precision that reads back equal**; ignores the precision |
| `display_bool`, `display_char` | `true`/`false`, and a code point encoded to UTF-8 |
| `display_digits` | **where a number ends up** — reads a sign off the front, zero-fills to the precision, then pads |
| `display_pad` | **where the rest end up** — puts finished bytes in the field the spec asked for |
| `display_fill` | writes one byte *n* times, in 16-byte runs off a stack buffer |

**Every built-in reaches its own through an `impl`, and the two halves get there differently.**
`bool`, `char`, `string`, `real` and `f32` are five types, so each has an ordinary `impl Display` in
the library forwarding to the function above. The `iN`/`uN` families are open — `i5` and `u24` are
types you may write — so no finite list of blocks reaches them; what reaches them is a single
**blanket** block, `impl[T: Integer] Display for T`, whose buffer is measured from the width it is
instantiated at. `unit` has a written block too, printing `()`, beside its `Eq`, `Ord` and `Hash`
([`unit` and `never`](/reference/types/#unit-and-never)).

Either way they are `Display` exactly the way your own struct is, and **a `*Display` can carry any
of them**. That is what the blanket bought: a `[]*Display` holding an `int`, a `u8`, a `string` and
a float is ordinary code, where an integer used to be the one thing a method table could not hold.

`Integer` is a trait you can write a bound over — `f[T: Integer](x: T)` accepts every width and
nothing else — but not one you can implement. It names which types the compiler settles a family as,
so there is nothing for a block to supply.

`display_int` and `display_uint` remain for a caller who already has a `long` in hand. Nothing in
the library routes through them any more.

A scalar reaches its own through a method call, so a `Display` written for a struct can render its
fields without leaving the allocation-free path:

```sysl
import sysl.buf.byte_sink

var sink = byte_sink()
var out: *Writer = &sink

42.display(out, FormatSpec(6, -1, false))
"x".display(out, FormatSpec(0, -1, false))

putbytes(sink.text())
prints("\n")
```

```output
    42x
```

`FormatSpec(6, -1, false)` is a width of six, **no precision** — which is what `-1` means throughout
the family — and padding on the left. The neutral spec, which is what a plain `println` passes, is
`FormatSpec(0, -1, false)`.

**The allocation-free path reaches every width.** A rendering works its digits out against a
frame-local buffer and hands the sink a slice of it, which is safe because a `Writer` borrows the
bytes it is given rather than keeping them — so a module declaring `@no_alloc` can render anything,
a `u256` included.

It did not always. The buffer has to be sized for the width, and until an array's length could be
written in terms of a type parameter — `[sizeof(T) * 3 + 2]u8`, three decimal digits per byte being
the bound at every width — the widest values fell back through `str`, which is heap storage. So the
values needing the most care were the ones a module without an allocator could not print.

#### The shortest rendering that survives a round trip

A precision is a count of significant digits, so any fixed one is a choice between losing the value
and printing digits nobody asked for. With no precision, `display_real` writes the fewest digits
that read back, positionally — Rust's `{}`, what `println` and `to_string` write — and `display_real_shortest`
is the same digits in `%g`'s spelling:

```sysl
import sysl.buf.byte_sink

var sink = byte_sink()
var out: *Writer = &sink

display_real(3.141592653589793, out, FormatSpec(0, -1, false))
display_str(" ", out, FormatSpec(0, -1, false))
display_real(3.141592653589793, out, FormatSpec(0, 17, false))
display_str(" ", out, FormatSpec(0, -1, false))
display_real_shortest(3.141592653589793, out, FormatSpec(0, -1, false))
display_str("\n", out, FormatSpec(0, -1, false))

display_real(0.1, out, FormatSpec(0, 17, false))
display_str(" ", out, FormatSpec(0, -1, false))
display_real_shortest(0.1, out, FormatSpec(0, -1, false))
display_str("\n", out, FormatSpec(0, -1, false))

display_real(5e-324, out, FormatSpec(0, 17, false))
display_str(" ", out, FormatSpec(0, -1, false))
display_real_shortest(5e-324, out, FormatSpec(0, -1, false))

putbytes(sink.text())
prints("\n")
```

```output
3.141592653589793 3.1415926535897931 3.141592653589793
0.10000000000000001 0.1
4.9406564584124654e-324 5e-324
```

Six digits lose the value; seventeen keep every value and spell `0.1` with noise on the end. **What
a document wants is neither**, and the answer has been the same since Steele and White: the shortest
text that parses back to the number you started with.

The digits are found by Ryu, directly from the value's bit pattern rather than by asking a formatter
for one precision after another. It decomposes `x` into its significand and exponent, works out the
interval of decimal values that round back to `x`, and returns the shortest string inside that
interval — the one closest to `x` when more than one string is equally short, and on an exact tie
the one ending in an even digit (JavaScript's and Python's rule; the plain rendering `println` uses takes
the larger of the two, as Rust does). No reader is called and no precision is climbed: the same arithmetic
settles every value in one pass, so a subnormal like `5e-324`, the smallest positive `real`, needs no
different treatment from `0.5` or `3.141592653589793` — it comes out of the same interval
construction, at whatever length is actually shortest rather than a length a fixed search happened to
try first.

The round trip is guaranteed by the arithmetic rather than checked against a reader: the interval is
derived from `x`'s own bits, so every digit string inside it parses back to exactly `x` by
construction. [`sysl.text.parse_real`](/library/text/#reading-a-value-back-the-parsers) is still the
other half of the pair for anyone reading the digits back, but `display_real_shortest` no longer
depends on it to decide when to stop.

**It decides the precision and nothing else.** `%g` chooses the exponent form for a value whose
plain decimal would be long, and `1.0` comes out as `1` with no point in it — writing a number a
format's reader would take as an integer is that format's problem, which is why
[`sysl-lang/json`](https://github.com/sysl-lang/json) adds the point and this does not. A value with
no decimal reading never compares equal to anything, so an infinity or a NaN falls out of both
searches and renders as `%g` spells it at seventeen digits.

**`to_string` writes the same digits positionally.** `display_real_shortest` is for a format whose
grammar has an exponent and wants it used: `1e23.to_string()` is `100000000000000000000000`, where this writes
`1e+23`.

### One padder, and why

Every renderer finishes by handing its bytes to `display_pad`. Six renderers each growing their own
padding would be six chances for `%8s` to mean something slightly different, and the drift would be
invisible until someone lined two columns up.

```sysl
import sysl.buf.byte_sink

var sink = byte_sink()
var out: *Writer = &sink

display_int(42, out, FormatSpec(8, -1, false))
out.write("|".bytes)
display_int(-42, out, FormatSpec(0, 5, false))
out.write("|".bytes)
display_str("héllo", out, FormatSpec(0, 2, false))
out.write("|".bytes)
display_real(1.0 / 3.0, out, FormatSpec(0, 3, false))
out.write("|".bytes)
display_bool(true, out, FormatSpec(8, -1, true))
out.write("|".bytes)
display_char('é', out, FormatSpec(4, -1, false))
out.write("|".bytes)
display_uint(7, out, FormatSpec(0, 3, false))

putbytes(sink.text())
prints("\n")
```

```output
      42|-00042|h|0.333|true    |  é|007
```

Read that line slowly, because four rules are visible in it.

**Precision means a different thing per renderer, and matches printf's meaning under the
corresponding conversion.** `-00042` is `%.5d`: five digits minimum, zero-filled, and the sign is
written *before* the zeros rather than being counted among them. `0.333` is `%.3g`: three
significant digits. `007` is the unsigned form of the first. `h` is `%.2s`: truncation.

**Width and precision count bytes, exactly as C's do.** `display_str("héllo", …)` with a precision of
2 was asked for two *bytes*, and `é` is two bytes of which only the first fits — so the answer is
`h`. It backs off to a character boundary rather than handing the sink half of a code point, which is
the one place this family refines C rather than copying it: `%.2s` in C would emit the lone lead
byte.

The same byte-counting is why `é` in a field of four came out with **two** spaces and not three. A
column-aligned table of non-ASCII text is therefore not something `width` gives you for free —
counting display columns is a different problem (combining marks, wide CJK cells) and the library
does not pretend to solve it.

**`left` is the whole of justification.** There is no centring, and no fill character other than a
space for the field or a zero for the digits.

### Writing `Display` for your own type

```sysl
struct Point
    x: int
    y: int

impl Display for Point
    display(self, out: *Writer, fmt: FormatSpec) =
        display_pad(s"(${self.x}, ${self.y})".bytes, out, fmt)

var p = Point(3, 4)

println(p)
println(f"[${p}%10s]")
println(f"[${p}%-10s]")
```

```output
(3, 4)
[    (3, 4)]
[(3, 4)    ]
```

**Padding once is the rule rather than the style.** A specifier describes the field the *whole value*
occupies — so `%10s` on a point pads the point, not its first number. An implementation that rendered
parts and forwarded `fmt` down to each of them would pad the `3` to ten columns and then the `4`,
which is not what anybody asking for `%10s` meant.

Forwarding `fmt` straight down is right in exactly one case: when the part being rendered **is** the
whole rendering, as for a wrapper around a single field.

**Gathering the parts into a string is the shortest way to pad them once and not the cheapest** — it
is four allocations here, three of them thrown away as soon as they are joined. `Counting`, above,
gets the same width by rendering the parts into a sink that keeps their length and drops them — which
is what the library's own multi-part renderings do, and what a `Point` printed in a loop would want.
This recipe is the one to start from; that one is what to reach for when the rendering is hot, or the
module has no allocator.

A type with no `Display` still prints, through the [`Debug`](/reference/traits/#every-type-has-a-debug)
every type has — its name and its fields — so `Display` is the presentation you choose rather than a
requirement for printing at all:

```sysl
struct Scale
    k: int

println(Scale(3))
```

```output
Scale(k: 3)
```

### A slice or an array of anything printable

One `impl[T: Display] Display for []T` covers every slice, so the element type only has to render
itself. A slice of a type you wrote works the moment that type does:

```sysl
struct Rect
    w: int
    h: int

impl Display for Rect
    display(self, out: *Writer, fmt: FormatSpec) = display_str("a rect", out, fmt)

var ns = [1, 2, 3]
var rs = [Rect(3, 4), Rect(1, 2)]

println(ns)
println(rs[..])
println(f"[${ns[..]}%14s]")
```

```output
[1, 2, 3]
[a rect, a rect]
[     [1, 2, 3]]
```

**A fixed-size array renders too**, and by one block rather than one per length:
`impl[const N: usize, T: Display] Display for [N]T`. A length is a *value parameter*, so it is an
argument to the array shape rather than part of it, and one implementation covers every array there
is. It delegates to the block above, so an array and its `[..]` view render identically — which is
why `println(ns)` and `println(ns[..])` are the same line of output.

Before value generics a length was part of a type's shape: `[2]T` and `[3]T` were two shapes with no
way to be generic over the difference, so printing a fixed array meant taking the view by hand.

**The elements are written as they are met**, never gathered. Gathering would need a growable buffer,
`sysl.buf` is built *on* this module rather than under it, and an allocation on the printing path is
the one thing printing does not have — so a slice prints under `@no_alloc` exactly as a number does.

That leaves the width, which has to be known before the first byte goes out. It is learned by
rendering once into a sink that adds up what it is given and keeps none of it, so the cost of a
padded slice is a second pass rather than a buffer, and an unpadded one is a single pass.

### A slice or an array of anything equatable

`impl[T: Eq] Eq for []T` is the same shape as the block above, one trait over: same length, same
elements, same order.

```sysl
var a = [1, 2, 3]
var b = [1, 2, 3]
var c = [1, 2, 4]

println(a == b, a == c, a[0..<2] == c[0..<2])
println(a[0..<2] == a[..])
```

```output
true false true
false
```

The length is tested first, so two sequences of different lengths cost one comparison rather than a
walk of the shorter one.

**A fixed-size array compares by one block per shape too** — `impl[const N: usize, T: Eq] Eq for
[N]T`, delegating to `self[..]` exactly as its `Display` does, so `a == b` and `a[..] == b[..]` are
the same question asked twice.

**The element's own `==` is what runs**, and nothing here knows how it decides. A slice of a type you
wrote compares the moment that type does:

```sysl
struct Rect
    w: int
    h: int

impl Eq for Rect
    eq(self, rhs: Rect) -> bool = self.w * self.h == rhs.w * rhs.h

var rs = [Rect(3, 4), Rect(2, 6)]
var ss = [Rect(6, 2), Rect(4, 3)]

println(rs == ss)
```

```output
true
```

**A program wanting its own `==` for a slice of its type says `override`**, exactly as it does for
the rendering — the section below is about `Display` and the bargain is the same one. A blanket is an
implementation, so a second block for a narrower slice is the ordinary duplicate until the keyword
says the replacement was meant:

```sysl
struct N
    v: int

impl Eq for []N
    eq(self, rhs: Self) -> bool = self.len == rhs.len

println(1)
```

```error
every slice already implements 'Eq', so '[]N' has an implementation and cannot be given a second one — write 'override impl' to say that replacing it for this one type is what was meant
```

Say it and the block is yours, for `[]N` and for nothing else:

```sysl
struct N
    v: int

override impl Eq for []N
    eq(self, rhs: Self) -> bool = self.len == rhs.len

var a = [N(1), N(2)]
var b = [N(3), N(4)]
var c = [N(5)]

println(a[0..] == b[0..])
println(a[0..] == c[0..])
```

```output
true
false
```

`N` itself never became `Eq`, which is the point of the shape: the block is written for the slice,
so it decides what two of them mean without the element having an opinion. The
[section below](#saying-how-a-slice-of-your-type-renders) is the same keyword doing the same job for
the rendering, and says what it deliberately does not let you do.

**A slice and an array both order, and the order is lexicographic.** `impl[T: Ord] Ord for []T` and
`impl[const N: usize, T: Ord] Ord for [N]T` sit beside the `Eq` blocks above: the first differing
element decides, and a sequence that is a prefix of another orders before it.

```sysl
var a = [1, 2, 3]
var b = [1, 2, 4]
var c = [1, 2]

println(a[..] < b[..], b[..] < a[..])
println(c[..] < a[..], a[..] < c[..])
println(a < b, a == a)
```

```output
true false
true false
true true
```

Length decides only once the shared prefix is exhausted, which is the opposite order from `Eq` — that
tests the length first, because two sequences of different lengths cannot be equal and the walk is
wasted. An ordering has no such shortcut: `[1, 2]` and `[1, 2, 3]` differ in length and the shorter
one still has to be read to the end before anything is known.

That is the rule a `string` already follows and the one a tuple's `Ord` follows over its parts, so a
struct wrapping an array derives an ordering that means what a reader expects:

```sysl
struct Id derives Eq, Ord
    raw: [4]u8

var lo = Id([0, 0, 0, 1])
var hi = Id([0, 0, 1, 0])

println(lo < hi)
```

```output
true
```

**Arrays, slices, `Buf`, `Frozen` and `Option` hash by their contents.**
`impl[T: Hash] Hash for []T` folds the elements' hashes in order, after the length, so `[1, 2]` and
`[2, 1]` are different keys, and `[1], [2]` is a different key from `[1, 2]`. It agrees with `==`:
equal contents give equal hashes. An array, a `Buf` and a `Frozen` hash as their slice does, and an
`Option` hashes `None` as one key and `Some(v)` as `v`'s key after a variant tag. That is what lets
`derives Hash` work on a struct or enum holding any of them, and lets them be `Map` keys:

```sysl
val xs: [3]u32 = [1, 2, 3]
val view = xs[..]

println(view.hash() == xs.hash())
```

```output
true
```

**A hash is a promise about a key, and a slice is a view.** A slice hashes the elements it views
right now; if its owner writes the storage while it is a key, the entry becomes unfindable — a
failure that surfaces as a lookup quietly missing rather than as anything going wrong where it was
caused. Key on a `Buf` or an array, which own their elements, or leave the storage alone while it is
a key.

[`sysl.slices.equal`](/library/slices/#comparing-and-rearranging) answers the same question as a free function and is not
going anywhere: it takes `[]const T`, it lives in an `@no_alloc` module a freestanding target can
reach, and a caller holding two slices that wants a `bool` still wants it. What `==` adds is every
generic bounded by `Eq` — [`assert_eq`](#assert_eq--the-assertion-that-says-what-the-values-were)
above all, which prints both sequences when they disagree where a bare `bool` prints neither.

### Saying how a slice of *your* type renders

The block above covers every slice, which would ordinarily be the end of the matter: two
implementations for one type are refused, and a program writing `impl Display for []Rect` would be
told the library got there first. Say **`override`** and it is yours:

```sysl
struct Rect
    w: int
    h: int

impl Display for Rect
    display(self, out: *Writer, fmt: FormatSpec) = display_str("a rect", out, fmt)

override impl Display for []Rect
    display(self, out: *Writer, fmt: FormatSpec) =
        display_str(s"${self.len} rects", out, fmt)

var rs = [Rect(3, 4), Rect(1, 2)]

println(rs[..])
println(rs[0])
```

```output
2 rects
a rect
```

The keyword goes on the **overriding** side, and that is the whole of it — nothing in the library
had to permit this in advance. A more specific implementation is found first, so `[]Rect` reaches
yours and every other slice still reaches the library's.

Two things it deliberately does not do. It does not let you replace an implementation for a type that
is not yours — `override impl Display for []int` is refused, because `[]int` names nothing of your
program's and [coherence](/reference/traits/) puts that block in the library or nowhere. And it does
not silence the ordinary duplicate: leave the keyword off and the second implementation is refused
exactly as it always was, which is how a block written twice by accident still gets found.

## A float's encoding — `bits` and `from_bits`

```
x.bits()            the IEEE 754 encoding of x: a u64 for a real, a u32 for an f32, a u16 for f16 and bf16
real.from_bits(b)   the real whose encoding is b; f32.from_bits, f16.from_bits and bf16.from_bits likewise
```

**This is a reinterpretation, not a conversion.** `u64(1.0)` carries the value across and is `1`;
`1.0.bits()` is the sign, exponent and fraction as the machine lays them out. Nothing is rounded and
nothing is refused in either direction — every pattern is some float, and a negative zero, an
infinity or a NaN with a payload of its own comes back from `from_bits` as the bits it went out as.
It is what a decimal printer, a hash of a float, or a `nextafter` written on the encoding reaches
for.

```sysl
println(1.0.bits() == 0x3ff0000000000000, (-0.0).bits() == 0x8000000000000000)
println(1.0f32.bits() == 0x3f800000, real.from_bits(0x4000000000000000) == 2.0)

val payload: u64 = 0x7ff800000000beef
val x = real.from_bits(payload)
println(x != x, x.bits() == payload)
```

```output
true true
true true
true true
```

**A comparison of values cannot tell `0.0` from `-0.0`, and a comparison of bits can** — which is why
`(-0.0).bits() != 0.0.bits()` while `-0.0 == 0.0`. `FloatBits` is a trait of the standard module, so
nothing is imported; its associated type `Word` is the unsigned integer of the float's own width.

## Hashing

```sysl
trait Hash
    hash(self) -> u64
```

**A `u64` rather than a `usize`**, so a hash means the same thing on every target — a table moved
between a 32-bit and a 64-bit machine does not rebucket because the word size changed.

As with rendering, the built-ins reach a named mixer — through written `impl`s, one per closed type
and a single blanket over the integers, which is what makes a built-in erasable to a `&Hash` rather
than merely usable under a `Hash` bound. Those mixers are public, which is what lets a `Hash` written
for a struct mix its own fields:

| mixer | for | what it is |
|---|---|---|
| `hash_u64` | every integer up to 64 bits | the value xored with a constant |
| `hash_u128` | every integer above 64 bits | the two halves hashed separately, then combined — except a value a 64-bit integer holds, which goes through `hash_u64` |
| `hash_bool` | `bool` | `hash_u64` of 1 or 0 |
| `hash_str` | `string` | FNV-1a over the bytes |

**A value wider than 128 bits is truncated to 128 before it reaches `hash_u128`.** That keeps the law
a hash owes — equal values hash equal — and gives up only collision resistance among values that
agree in their low 128 bits. If something ever keys a table on values that wide, mixing in 128-bit
chunks is the fix.

**A `Hash` owes distinct values for distinct keys, and nothing about which of their bits differ.**
The mixing a table needs is the table's own: `Map` multiplies whatever hash it is given by the
golden-ratio constant, wrapping, and takes its slot from the product's **top** bits (Fibonacci
hashing). Every bit of the hash reaches those top bits, and a dense run of keys — loop counters, row
ids, k-mers — lands evenly spread across them, a slot apart, so a table filled with them sees almost
no collisions. A key that differs from its neighbours only in a middle or a high field spreads too,
at worst a few keys to a bucket. So a `Hash` may return an id as it is (`u64(self.id)`), and that is
the fastest `Hash` an integer-keyed struct can have.

That is why `hash_u64` is only the value xored with a constant — enough that zero does not hash to
zero and that a zero field still changes a combined hash — and why `hash_str` is FNV-1a with nothing
after it: the one multiply on an integer key's path is the table's. **A `Hash` that multiplies by the
golden ratio itself is slower, not faster:** the table's multiply then scatters at random the keys the
first one spaced a slot apart, and they collide as random keys do. A table of your own should do what
`Map` does — multiply, then index by the top bits; masking the low bits of a hash buckets together
keys that differ only in their high ones.

**No hash here is seeded.** A key hashes to the same number in every run and on every machine, so a
table fed keys chosen by an adversary can be made to collide. A table that must stand up to that
wraps its key in a type whose `Hash` mixes in a secret — [`sysl.checksum`'s
`hash64`](/library/checksum/#hash64--a-seeded-hash-for-tables) is a seeded hash over bytes to mix it
with.

A `bool` gets its own mixer because one bit does not widen to a number in this language; a `string`
gets FNV-1a over its bytes because a `string` **is** a validated `[]u8`, so there is nothing to
decode and every byte counts once.

```sysl
struct Key
    name: string
    n: int

impl Hash for Key
    hash(self) -> u64 = hash_str(self.name) *% 0x100000001b3 ^ self.n.hash()

println(Key("a", 1).hash() != Key("a", 2).hash())
```

```output
true
```

The multiply-then-xor is the shape to copy: `0x100000001b3` is FNV's prime, and mixing with it before
the xor is what makes **order** matter. The multiply is `*%` because the wrap is the point — a plain
`*` that overflows stops a debug build. A plain xor of the field hashes would give `Key("a", 1)` and
a hypothetical `Key` with the fields swapped the same bucket.

Because the memberships are `impl`s, a built-in can be **erased** to a trait object — a method table
holds function pointers, and an `impl` is what supplies one:

```sysl
val xs: [3]&Hash = [7, "abc", true]

for h in xs do println(h.hash() != 0)
```

```output
true
true
true
```

The widening is the law rather than an implementation detail: `1` and `1` are the same number,
they compare equal across widths, and so they hash equal — each becomes the same `u64` before it
reaches the mixer. That holds above 64 bits too: `5u128`, `5u256` and `5u8` hash alike, and so do
`-1i128` and `-1i64`; only a value no 64-bit integer holds is mixed in two halves.

### Keying by identity: `ByAddress`

A `&T` hashes and compares as its referent does wherever `T` defines `Eq` and `Hash`
([memory](/reference/memory/#references-compare-through-their-referent)). **`ByAddress[T]`** keys by
the object instead: it holds a `&T` as `target`, two are equal exactly when they hold one object
(`===`), and it hashes by the address, so a visited set over a graph or a cache per node works
whatever the node's own `==` says:

```sysl
import sysl.container.{Map, map}

struct Node derives Eq, Hash
    v: int

main()
    val a: &Node = Node(1)
    val b: &Node = Node(1)
    val visits = map[ByAddress[Node], int]()

    visits.put(ByAddress(a), 1)
    visits.put(ByAddress(b), 2)
    println(visits.len(), a == b, ByAddress(a) == ByAddress(b), ByAddress(a).target.v)
```

```output
2 true false 1
```

## Subscripting a type of your own

A built-in array or slice is indexed by walking to an address, and that is the compiler's business.
These two traits are what `b[i]` means when the receiver is a type somebody wrote:

```sysl
trait Index[I, E]
    index(self, i: I) -> E

trait IndexSet[I, E]
    @keeps(v)
    index_set(*self, i: I, v: E)
```

Reading and writing are **separate traits** because a type may offer one without the other — a view
that computes its elements has an `Index` and no `IndexSet` to give.

**`index_set` keeps what it is handed**, since storing `v` is its whole job: the declaration says
`@keeps(v)` ([attributes](/reference/attributes/#keeps-and-answers-on-a-trait-method)), so a container
whose elements carry an address — a `Buf[*Node]` behind a type you wrote — may implement it, and
`b[i] = &x` is held to what a `Buf`'s `push` is held to: the address of a module variable is
accepted, and the address of a local is refused at the subscript.

```sysl
import sysl.buf.{Buf, buf}

struct Node
    n: int

var one = Node(1)
var two = Node(2)

struct Bag
    cells: Buf[*Node]

impl IndexSet[usize, *Node] for Bag
    index_set(*self, i: usize, v: *Node)
        self.cells[i] = v

main()
    var bag = Bag(buf())

    bag.cells.push(&one)
    bag[0] = &two
    println(bag.cells[0].n)
```

```output
2
```

```sysl
import sysl.buf.{Buf, buf}

struct Node
    n: int

var one = Node(1)

struct Bag
    cells: Buf[*Node]

impl IndexSet[usize, *Node] for Bag
    index_set(*self, i: usize, v: *Node)
        self.cells[i] = v

main()
    var bag = Bag(buf())
    var local = Node(9)

    bag.cells.push(&one)
    bag[0] = &local
```

```error
'&local' is the address of a local of 'main'
```

```sysl
struct Grid
    cells: [9]int

impl Index[int, int] for Grid
    index(self, i: int) -> int = self.cells[i]

impl IndexSet[int, int] for Grid
    index_set(*self, i: int, v: int)
        self.cells[i] = v

var g: Grid

g[3] = 7

println(g[3], g[0])
```

```output
7 0
```

**The difference from a built-in subscript is not cosmetic: reading through `Index` is a call, so it
yields a *value* rather than a place.** That is why compound assignment through one is refused rather
than quietly expanding:

```sysl
struct Grid
    cells: [9]int

impl Index[int, int] for Grid
    index(self, i: int) -> int = self.cells[i]

impl IndexSet[int, int] for Grid
    index_set(*self, i: int, v: int)
        self.cells[i] = v

var g: Grid

g[0] += 1
```

```error
'+=' on an element read through 'Index' would evaluate the receiver and the index twice — write it out as 'b[i] = b[i] + …'
```

The expansion would be `g.index_set(0, g.index(0) + 1)`, which evaluates `g` twice and the index
expression twice. For a `Grid` that is merely wasteful; for a receiver that is a function call, or an
index that advances a cursor, it is wrong. The refusal makes you write the version whose cost you can
see:

```sysl
struct Grid
    cells: [9]int

impl Index[int, int] for Grid
    index(self, i: int) -> int = self.cells[i]

impl IndexSet[int, int] for Grid
    index_set(*self, i: int, v: int)
        self.cells[i] = v

var g: Grid

g[0] = g[0] + 1

println(g[0])
```

```output
1
```

This is the [`sysl.buf`](/library/buf/) `Buf[T]` arrangement too, and there it earns something
specific: subscripting reaches the bounds-checked members rather than the storage, so `b[i]` cannot
read a slot past the count that the backing slice still has.

## Walking a type of your own

```sysl
trait Iterate
    type Item
    next(*self) -> Option[Self::Item]
```

This is what a `for` asks of what it walks, when what it walks is not an array, a slice, or a range
written straight into the header — those three the compiler walks directly. A range **value** is not
among them: `sysl.Range[T]` implements this trait like any other type, which is what makes a `for`
over a named range the ordinary loop rather than a second kind of one.

`next` is the one member an implementation writes. Everything else the trait has — `size_hint`, the
lazy adapters (`map`, `filter`, `take`, `zip`, …) and the consumers (`fold`, `count`, `sum`,
`collect`, …) — is provided, and [lazy iteration](/library/iter/) is their page, with `Back` (a
cursor walked from either end) and `FromIter` (what `collect` builds) beside them.

**The element is an [associated type](/reference/traits/#a-trait-may-declare-an-associated-type)
rather than a parameter**, because a cursor walks one kind of thing and the choice is the cursor's.
That is what lets a signature be generic over *what* it walks without naming what comes out:

```sysl
count_all[I: Iterate](it: I) -> usize
    var n: usize = 0
    var cur = it

    loop
        cur.next() match
            Some(_) -> n += 1
            None -> break

    n

println(count_all(0..<4), count_all("hi".chars))
```

```output
4 2
```

Written `Iterate[E]` that signature could not be spelled at all: `E` would appear only in a bound, and
a call has nothing there to solve it from. A body that *does* want the element names it as
`I::Item`.

**`next` answers with an `Option`**, so ending and yielding are one question with one answer. A
separate `has_next` would be two, and two questions can disagree — the classic iterator bug is a
`has_next` that says yes and a `next` that then has nothing.

```sysl
struct Countdown
    n: int

impl Iterate for Countdown
    type Item = int
    next(*self) -> Option[int]
        if self.n <= 0 then return None
        self.n -= 1
        Some(self.n + 1)

var c = Countdown(3)

for x in c do println(x)
```

```output
3
2
1
```

**The cursor is advanced through `*self`, and a loop iterates a copy of what it was given.** `c` above
is untouched by the walk. That matters for a cursor meaning to report something *after* the walk — a
reader's failure latch, say — which is why such a cursor has to borrow what it reports on rather than
own it. [`sysl.io`](/library/io/)'s `lines()` is built that way for exactly this reason.

**A `for` also walks an erased cursor**, since `next` takes `*self` and mentions no `Self` elsewhere
— so `Iterate` has an object, and the loop calls its member through the table. What the object type
has to say is the **element**, since that is the one thing erasure forgot: `&Iterate[int]` is the
short spelling of `&Iterate[Item = int]`, and both are
[the same type](/reference/traits/#an-object-may-fix-the-associated-type).

```sysl
struct Countdown
    n: int

impl Iterate for Countdown
    type Item = int
    next(*self) -> Option[int]
        if self.n <= 0 then return None
        self.n -= 1
        Some(self.n + 1)

var it: &Iterate[int] = Countdown(3)

for x in it do println(x)
```

```output
3
2
1
```

That is the same rule that lets a trait object satisfy a bound — a `for` asks what may be *called* on
the value, and a table is an answer to that. It means a function may hand back a cursor without
saying which one it built.

## Walking a container

```sysl
trait Walk
    type Walker
    walk(self) -> Self::Walker
```

A container is not a cursor — a cursor is consumed as it is walked, and walking a buffer should not
use it up — so a container implements `Walk` instead: `walk` answers *something a `for` walks*, and
`for x in c` over a type implementing it is `for x in c.walk()`, the call made once before the first
turn. `Buf` answers its view, so its elements are read by index; `Map`, `Set`, `Deque`, `List` and
`Ring` answer their cursors. A type of your own takes part the same way:

```sysl
struct Bag
    xs: []int

impl Walk for Bag
    type Walker = []int
    walk(self) -> []int = self.xs

var t = 0

for x in Bag([1, 2, 3]) do t += x

println(t)
```

```output
6
```

## Calling a value

```sysl
trait Fn0[R]
    call(*self) -> R

trait Fn1[A, R]
    call(*self, a: A) -> R

trait Fn2[A, B, R]
    call(*self, a: A, b: B) -> R
```

…and `Fn3`, `Fn4`. **One trait per arity**, because a call's argument types are part of what it
promises and there is no way to write that variadically. **There is one at every arity**: the
library writes these five, and the compiler supplies `Fn5`, `Fn6`, … as `Fn1` widened the first time
a program asks for one ([function types](/reference/types/#function-types)), so no callable is too
wide to call.

`call` takes `*self` so a callable may carry mutable state, which is what makes a counter writable:

```sysl
struct Counter
    n: int

impl Fn0[int] for Counter
    call(*self) -> int
        self.n += 1
        self.n

var c = Counter(0)

println(c.call(), c.call(), c.call())
```

```output
1 2 3
```

**A function type `A -> R` is `Fn1[A, R]` at the use**, so a hand-written callable goes wherever a
closure goes — the parameter does not know or care which it got:

```sysl
struct Scale
    k: int

impl Fn1[int, int] for Scale
    call(*self, a: int) -> int = a * self.k

apply(f: int -> int, x: int) -> int = f(x)

var s = Scale(3)

println(apply(s, 5), apply(n -> n + 1, 5))
```

```output
15 6
```

That is worth knowing when a closure is not enough: a struct can have several members, be printed,
be compared, and still be passed as the function.

## Tuples

A tuple is comparable, hashable and printable **exactly when its parts are**. The memberships are
structural, so nothing has to be written per tuple type:

```sysl
println((1, 2), (1, 2, 3))
println((1, 2) < (1, 3), (1, 2) == (1, 2), (1, 2).hash() != (2, 1).hash())
println(f"[${(3, 4)}%10s]")
```

```output
(1, 2) (1, 2, 3)
true true true
[    (3, 4)]
```

**Every arity, not a list of them.** The four rows are written over a
[type pack](/reference/generics/#a-parameter-may-stand-for-a-list-of-types), so one block each
covers a tuple of any width:

```sysl
impl[..A: Eq] Eq for (..A)
    eq(self, rhs: Self) -> bool
        for const i in 0..<A.len
            if self.i != rhs.i then return false

        true
```

That is the library's own source, quoted for its shape, and it is worth reading as what a pack is
for: `..A` stands for the parts, the bound on it is asked of every one of them, and `for const` is
unrolled so `self.i` is an ordinary field selection at whatever type that part has.

```sysl
println((1, "a", true, 2.5, 'z'))
println((1, 2, 3, 4) == (1, 2, 3, 4), (1, 1, 1, 2) < (1, 1, 1, 3))
```

```output
(1, a, true, 2.5, z)
true true
```

`Ord` on a tuple is lexicographic, and each position runs a ladder rather than a single `<`, because
deciding a position takes **two** comparisons: this one is less, or it is greater, or the two agree
and the next position decides. Every position agreeing is not-less, which is where the loop ends.

A wide tuple is still usually worse code than a struct with field names — `.3` says nothing and
`.hue` says everything. What has changed is that the language is no longer the thing telling you so.

## Operators are here, and are documented elsewhere

The fourteen operator traits — `Add` through `Ord` — are declared in this module and are covered in
full under [operator dispatch](/reference/expressions/), because which trait a `+` reaches is a rule
about the *operator* rather than about the trait.

Two things about them belong here, where the declarations are:

**Each trait requires exactly one method.** Implementing comparison means writing `lt` and nothing
else — `a > b` is `lt(b, a)`, `a <= b` is `!lt(b, a)` — so there is no way for four functions to
disagree with each other.

**`Eq` and `Ord` are independent, not a hierarchy.** That is the scalar law lifted intact: `bool` and
the pointer modes have `==` and no `<`. Implementing one does not give you the other:

```sysl
struct M
    v: int

impl Ord for M
    lt(self, rhs: M) -> bool = self.v < rhs.v

println(M(1) < M(2))
println(M(1) == M(2))
```

```error
'==' is not defined for M
```

**`Ord` has one member of its own, `compare`**, with a default: the three-way answer, an `Order`,
from two `lt`s. `Order` is in this module beside `Ord`, so it needs no import, as `Option` needs none.
Equality under an order is `compare` answering `Equal`, which is why `Ord` asks for no `Eq`:

```sysl
struct M
    v: int

impl Ord for M
    lt(self, rhs: M) -> bool = self.v < rhs.v

println(M(1).compare(M(2)), M(2).compare(M(2)), "b".compare("a"))
println(M(3).compare(M(3)) == Order.Equal)
```

```output
Less Equal Greater
true
```

The rest of the ordering story — `Order`'s members, the wrapper orders `Rev` and `Total`, and when a
type writes `override compare` — is [the cmp page](/library/cmp/).

## Everything else is an import away

A name that is *not* in the core is not in scope, and the diagnostic is the ordinary one for an
undefined function rather than anything that hints at a module:

```sysl
var b = byte_sink()
```

```error
undefined function 'byte_sink'
```

That is the auto-import rule doing its job in the direction that matters. Only the standard module
arrives unasked-for; a submodule is an offer, and taking it up is written down where a reader can see
it.

---

Next: [`sysl.text`](/library/text/) — bytes to text, and back.
