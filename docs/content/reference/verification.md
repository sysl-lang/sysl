---
title: Verification
summary: Quantifiers, loop invariants, termination measures, `@pure`, `@reads`/`@writes`, `@ghost`, and `sysl prove` — the clauses that say what a program means, and the prover that reads them.
weight: 135
---

**Verification is EXPERIMENTAL, and outside the [0.1.0 promise](/getting-started/stability/).**
Everything below is shipped, documented and checked against the compiler like every other page here.
What it does not have is a settled surface: more open design questions sit behind this page than
behind the rest of the language put together, and several of the answers would change what is
written here — how an effect appears on a function type, what a specification may say about an
array, and what a ghost variable costs. Build on it where it earns its place — but do not expect it
to hold unchanged across releases, and prefer a construct from the promised part of the language
where one will do.

[Contracts](/tour/contracts/) give sysl `require`, `ensure` and `invariant`, and every one of them is
a branch and a trap. This page is the other half: the vocabulary a *specification* needs that an
executable condition does not supply on its own, and the backend that discharges the result.

**One clause means one thing.** The prover and the running program read the same sentence. There is
no proof-only build, no specification subset the compiler declines to execute, and a check the prover
proves redundant is still compiled — a program whose emitted code depended on whether a prover was
available, and on how long it was given, is one nobody could reason about. The single exception is
[ghost code](#ghost--what-costs-nothing-to-say), and it is legible in the source rather than in a
flag.

## `for all` and `for some`

A quantifier over an integer range, universal and existential. It is an ordinary `bool`, usable
wherever one is:

```sysl
var a = [2, 4, 6]

println(for all i in 0..<3 do a[i] % 2 == 0)
println(for some k in 0..<3 do a[k] > 5)
println(for some k in 0..<3 do a[k] > 9)
```

```output
true
true
false
```

`all` and `some` stay ordinary identifiers — they are read as keywords only directly after `for`, and
only when a name follows. So a loop over a variable called `all` is still a loop:

```sysl
for all in 0..<3 do println(all)
```

```output
0
1
2
```

The separator is `do`, the word every loop header already uses. The predicate extends as far to the
right as an expression can, exactly as a closure's body does, so `for all i in r do P(i) && Q(i)`
quantifies over the conjunction. Written as the second arm of a chain, a quantifier is parenthesized:

```sysl
var a = [2, 4, 6]

println(a[0] == 2 && (for all i in 0..<3 do a[i] > 0))
```

```output
true
```

**An empty range takes each quantifier's identity.** A conjunction over nothing is true and a
disjunction over nothing is false — these are not conventions, and getting them the other way round
breaks every proof that reasons about the first iteration of anything. A range whose bounds are the
wrong way round is empty too, which is what `for all i in 0..<n - 1` needs when `n` is zero:

```sysl
println(for all i in 0..<0 do false)
println(for some i in 0..<0 do true)

var n = 0

println(for all i in 0..<n - 1 do false)
```

```output
true
false
true
```

Both forms short-circuit: `for all` stops at the first counterexample, `for some` at the first
witness. That is observable, because a predicate may trap, so it is specified rather than left to the
emitter.

## `invariant` and `variant` on a loop

Both are written as the leading statements of a loop's body, in the position `require` and `ensure`
take at the top of a function. Written as statements rather than as slots in each loop's header, one
rule serves all five loop forms:

```sysl
sum_to(n: int) -> int
    var i = 0
    var s = 0

    while i < n
        invariant i >= 0 && i <= n
        variant n - i
        s += i
        i += 1

    s

println(sum_to(5))
```

```output
10
```

**`invariant` is checked on every entry to the body** — on arrival at the loop, and again before each
subsequent iteration. It is not checked on the way out: that is where the clause is written, and a
clause that also ran on exit would be checking something the loop is no longer doing.

**`variant` is a live termination check.** The measure is taken at the top of each iteration and
compared against the previous one; a run that fails to decrease traps. So a loop that stops making
progress stops, rather than running forever:

```sysl
@test("a loop that stops decreasing stops", should_trap)
spins()
    var i = 0

    while i < 10
        variant 10 - i
        if i == 3 then i -= 1
        else i += 1

    println(i)
```

The measure is not required to be non-negative. A strictly decreasing integer unbounded below still
fails to prove termination, and that failure belongs to the prover — making it a runtime trap would
refuse programs that terminate for a reason the clause does not capture.

Both words are contextual, so a value may still be called either:

```sysl
f() -> int
    var invariant = 7
    var variant = 35

    invariant + variant

println(f())
```

```output
42
```

**A clause head is a loop's body or a function's block with no `=`.** A block after `=` is the
function's value, and a closure carries neither clause, so a call that opens either of those is a
call, as it would be on the `=` line itself:

```sysl
variant(a: int, b: int) -> int = a + b

next_line(n: int) -> int =
    variant(n, 1)

val twice = (n: int) ->
    variant(n, n)

println(next_line(5))
println(twice(4))
```

```output
6
8
```

**A body after `=`, or a closure's, holds no clause at all.** A line there that can only be a clause is
refused at the word rather than taken as one:

```sysl
count(n: int) -> int =
    variant n
    if n == 0 then 0 else count(n - 1) + 1

println(count(3))
```

```error
a 'variant' does not belong in a function's '=' body — it is written in a top-level function's contract block, the block with no '=', where it is what decreases at each recursive call, or at the head of a loop's body
```

A clause written after ordinary work is not an invariant, and is refused:

```sysl
f() -> int
    var i = 0

    while i < 2
        i += 1
        invariant i > 0

    i
```

```error
an 'invariant' belongs at the head of a loop's body
```

## `variant` on a function

The same word in a function's contract block declares what decreases at a recursive call:

```sysl
gcd(a: int, b: int) -> int
    require b >= 0
    variant b
    if b == 0 then a
    else gcd(b, a % b)

println(gcd(48, 18))
```

```output
6
```

**A function's `variant` may read only its parameters**, and that restriction is what makes the check
local. At a direct self-call the compiler has both the current parameter values and the arguments
about to replace them, so it evaluates the measure twice — once as it stands, once with the arguments
in the parameters' own slots — and traps when the second is not less than the first. No hidden
argument travels with the call, and nothing is kept between calls.

Scoping is what enforces the restriction: the clause is analyzed before the body, in a scope holding
the parameters alone, so a name from the body is simply undefined there.

The check happens *before* the call, so unlike an `ensure` it survives the tail-call transform and a
`@tailrec` function may carry one:

```sysl
@tailrec
walk(n: int, acc: int) -> int
    variant n
    if n == 0 then acc
    else walk(n - 1, acc + n)

println(walk(4, 0))
```

```output
10
```

The check reaches direct self-calls only. Mutual recursion between two functions with measures is a
proof obligation for `sysl prove` and is not checked at runtime — there is no call site at which both
halves of the measure are in hand.

## `@pure`

An annotation, checked by the compiler, refused on violation. A caller of a pure function can observe
nothing about the call but its result:

```sysl
@pure
square(x: int) -> int = x * x

@pure
fact(n: int) -> int
    require n >= 0
    if n <= 1 then 1
    else n * fact(n - 1)

println(square(7), fact(5))
```

```output
49 120
```

**What it may do:** read its parameters and any `const` or `val`; declare and mutate its own locals;
call other pure functions; recurse; use every control-flow form; **allocate**; and **trap**.

**What it may not do:** call a function that is not pure, including any `extern`; write through a
`*T`, into a `&T`'s field, or into any storage it did not create; perform I/O; contain an `asm` block;
call through a closure, or dispatch through a trait object.

**A [`const` function](/reference/declarations/#a-const-function-runs-while-compiling) is pure as
well**, being held to more than this — it may not allocate either, nor read storage filled while the
program runs — so a pure function may call one, and `@pure` written on a `const` function says one
thing twice and is accepted as such.

A write is examined through its *path*, not its root — so storage the call made is the call's,
however deep the indexing goes:

```sysl
@pure
sum(a: [4]int) -> int
    var b = a
    var t = 0

    b[0] = 99

    for i in 0..<4
        t += b[i]

    t

var xs = [1, 2, 3, 4]

println(sum(xs))
```

```output
108
```

**A pure function may allocate**, which is a deliberate departure from other languages' purity
checks. A caller cannot observe an object that did not exist when the call began, and banning
allocation would put every string operation out of reach. The question allocation raises is a real
one and sysl answers it elsewhere — `no alloc` answers it for a whole module, at the point of
allocation. Two annotations for two questions:

```sysl
@pure
shout(s: string) -> string = s + "!"

println(shout("hi"))
```

```output
hi!
```

Writing through a reference the function was handed is refused, since that is what a caller sees:

```sysl
@pure
f(p: *int) -> int
    *p = 5
    1

println(f(null))
```

```error
a '@pure' function writes through a reference to storage it did not create
```

So is I/O, which is the same rule reaching a call rather than a store:

```sysl
@pure
f(x: int) -> int
    println(x)
    x

println(f(1))
```

```error
which is not marked '@pure'
```

**Purity is not inferred.** A function is pure because it says so — inference would let an unrelated
edit to a leaf break a caller three levels up with no annotation anywhere naming the promise. Nothing
in the standard library is annotated yet, so a pure function today reaches the language and other
pure functions the program wrote.

## `@reads` and `@writes` — what a call may touch

`@pure` says a call touches no module storage at all. Most functions worth reasoning about are not
that, and the looser form says *which* storage they touch:

```sysl
static var count: int = 0
static var limit: int = 100

@reads(limit)
@writes(count)
bump()
    if count < limit then count += 1

bump()
bump()
println(count)
```

```output
2
```

A frame names module storage, so these are `static var` — the entry file's spelling for it. A `var`
in a module of its own is the same storage and is named the same way.

**A frame is what makes a call something other than an eraser.** Given `f()` with nothing written
down, everything a prover knew about module state after the call is `true` — any variable might have
changed. The annotation is the only thing that stops that, which is why it matters more than the
convenience of writing it down suggests.

The compiler holds an annotated function to three rules. **In the body**, a read of a variable needs
it in `@reads` or `@writes`, and a write needs it in `@writes`. **At a call**, the callee's frame
must fit inside the caller's. And an annotated function may call only annotated or `@pure` functions —
not through a value, not through a trait object, and with no `asm` block — because each of those is a
call site with no declaration to consult.

**`@writes` permits reading.** `count += 1` is a read and a write of one variable, and a form that
common should not have to be declared twice:

```sysl
static var count: int = 0

@writes(count)
bump()
    count += 1

bump()
bump()
bump()
println(count)
```

```output
3
```

**Writing any part of a variable is writing the variable.** After `buf[i] = b` the storage holds
something different, which is the only question a prover is asking — so an array reached by index
belongs under `@writes`, not `@reads`:

```sysl
static var buf: [4]u8
static var pos: usize = 0

@reads(buf)
@writes(pos)
put(b: u8)
    buf[pos] = b
    pos += 1

put(65)
```
```error
a function with a frame writes 'buf', which its '@writes' does not name
```

**Writing no frame is not the same as writing an empty one.** A function with no annotation has
effects nobody has written down and may call and be called by anything, exactly as before frames
existed; `@reads()` `@writes()` is the positive claim that it touches nothing. That difference is
what lets the discipline start at the leaves and climb at whatever pace its author sets, rather than
arriving as a flag day. `@pure` is `@reads()` `@writes()` plus the further bans above, so writing a
frame beside it is refused as saying one thing twice.

## `@ghost` — what costs nothing to say

Everything above executes, and that has a cost in exactly one place: a specification is often more
expensive than the code it specifies. `invariant is_sorted(a, i)` is the right invariant for an
insertion sort's outer loop, it is O(n) where the body is O(n), and checking it every iteration turns
an O(n²) sort into O(n³).

`@ghost` marks a declaration that exists for the specification alone. It is erased before codegen and
costs nothing at run time:

```sysl
@ghost
is_sorted(a: []int, n: int) -> bool = for all i in 0..<n - 1 do a[i] <= a[i + 1]

insertion(a: []int, n: int) -> int
    ensure is_sorted(a, n)
    var i = 1

    while i < n
        invariant is_sorted(a, i)
        variant n - i
        var j = i

        while j > 0 && a[j - 1] > a[j]
            variant j
            var t = a[j - 1]

            a[j - 1] = a[j]
            a[j] = t
            j -= 1

        i += 1

    n

var xs = [5, 2, 9, 1, 7]

println(insertion(xs, 5))
println(xs[0], xs[1], xs[2], xs[3], xs[4])
```

```output
5
1 2 5 7 9
```

Two rules make erasing it sound:

1. **Nothing executable may call a ghost function.** If it could, erasing the declaration would
   change what the program computes.
2. **A clause that calls one is a clause that does not run.** Given the first it *cannot* run — the
   callee is not there — so the only question was whether to allow such a clause at all.

The second is the one exception to "a clause means one thing", and it is acceptable because it is
**visible in the source**: a reader asking whether a clause executes reads the names in it. What sysl
refuses is a *switch*, where one program has two meanings depending on how it was built.

An ordinary clause beside a ghost one is untouched, and still traps:

```sysl
@ghost
positive(n: int) -> bool = n > 0

f(n: int) -> int
    require n >= 0
    require positive(n)
    n

println(f(3))
```

```output
3
```

Calling a ghost function from code that runs is refused:

```sysl
@ghost
positive(n: int) -> bool = n > 0

println(positive(1))
```

```error
is '@ghost', so it exists for the specification and is not there when the program runs
```

A ghost function's own body is ordinary code and may read real state freely — that is the whole point
of an `is_sorted`.

## What the optimizer is told

A contract is a branch and a trap, and it used to be nothing else: what a function promised stopped
at the frame that declared it. A caller saw a call and then its own code, with nothing joining the
two — so a `Buf`'s `grow` could promise room for one more element and the store on the very next line
still carried a bounds test of its own.

**A postcondition is now repeated at each call site as a fact rather than as a check.** The clause is
rewritten in the caller's terms — each parameter replaced by the argument that filled it, `result` by
the value the call answered with — and handed to the optimizer, which emits no code for it and folds
whatever the fact settles. The bounds test after a `grow` is the case it was built for, and it goes.

**Only a clause that can be read twice is repeated**, and the compiler decides that by lowering the
clause and looking at what came out: anything that calls, allocates, branches or traps is put back
and the call site is left exactly as it was. `old(e)` is never repeated, since the snapshot it reads
is a slot in the callee's frame, nor is a clause over a `volatile` field, since reading one again is
something the program would do. Nor is an argument the call can change under the caller — a value
read out of a global, a local whose address the same call was handed, or one a later argument assigns
(`f(n, n++)`), is not the value the promise was made about.

**A clause holds when the caller goes on, because it is checked last**: after the function's `defer`s and
the destructors of its locals, and on every way out, a failing `?` among them
([when an `ensure` is checked](/reference/errors/#when-an-ensure-is-checked)). What is let go of after
the check is what the clauses themselves read — a parameter they name that the function holds a count
of, and what `old` kept. Where a destructor may run there, a clause that reads through a pointer, a
reference or a module `var` is not repeated, since that destructor could have changed it, and neither
is one a later clause could have changed by calling something. A clause over the answer and the
parameters alone — `ensure result >= 0` — is out of reach of both and always is. An `async` function's
clauses are checked as its task finishes, so the call that made the task is told nothing.

**A clause that puts an index below a view's length also says the view has storage.** `i < xs.len`
cannot hold of an empty view, and a view of one element or more points into a buffer, an array or a
literal, never at address zero, so the view's storage pointer is assumed not to be null beside the
clause. What that buys is the pointer read again after the call: `Buf.push` grows behind a call whose
promise is `count < elems.len`, so an append loop keeps the storage pointer in a register with the
count and the capacity rather than loading it for every element. A clause written with `<=` or `>=`
allows an empty view and says nothing about its storage.

**A precondition is not assumed at a function's own entry, because there is nothing to add.** A
`require` traps before the body runs, so its branch dominates everything below it and the optimizer
already reads it as a fact about the values it tested; a subscript that the precondition covers folds
into it with nothing said twice.

**A struct's [invariant](/reference/errors/#struct-invariants) is, at every member's entry, because
there the fact is otherwise nowhere in sight.** Every value of the type got past a check — at its
construction, its zero, and every write since — so a member is handed a receiver the clause holds of,
and says so to the optimizer. `Buf[T]` declares `invariant count <= elems.len`, and the subscript is the case
it pays for:

```sysl
struct Seq[T]
    elems: []T
    count: usize
    invariant count <= elems.len

    at(self, i: usize) -> T
        if i >= self.count then exit(3)

        self.elems[i]

var s = Seq([1, 2, 3], 2)

println(s.at(1))
```

```output
2
```

The member compares `i` with `count` to refuse an index past the end, and the subscript would compare
it again with `elems.len`. Told `count <= elems.len`, the second compare is implied by the first and
goes: one compare per element read, where there were two.

The clause is repeated by the same rule a postcondition is — lowered, and kept only if what came out
is arithmetic and comparisons over the receiver's fields. **Each clause is said on its own, and so is
each side of a clause's `&&`**: a value passed every clause, and `a && b` held only where both sides
did, so one side that cannot be repeated — one that calls something, say — leaves the others told. An `||` is not split, since `a || b` holding says nothing of `a`. The receiver may be taken as
`self`, `*self` or `&self`; the struct behind each passed the same checks.

**A difference of two fields the invariant orders is exact.** Where a clause says `lo <= hi` (or
`lo < hi`, `hi >= lo`, `hi > lo`) of two unsigned fields, `s.hi - s.lo` read off one value is told to
the optimizer as a difference that cannot wrap: whatever value the two reads find passed the clause.
Past a guard `if k >= s.hi - s.lo then <leave>`, then, `s.lo + k` is below `s.hi` and cannot wrap
either — so a container that keeps a first and a last index reads its element with the guard's one
compare, its own subscript's test folding into it:

```sysl
struct Window
    elems: []int
    first: usize
    last: usize
    invariant first <= last && last <= elems.len

    at(*self, k: usize) -> Option[int]
        if k >= self.last - self.first then return None

        Some(self.elems[self.first + k])

var w = Window([10, 20, 30, 40], 1, 3)

println(w.at(0), w.at(1), w.at(2))
```

```output
Some(20) Some(30) None
```

**The guard's fact lasts while nothing can change what it read**: `k`, either field, or the value
holding them. It covers the statements after it in its own list and the value that list ends with,
and the first statement that is not a plain read — a call, a store, a block, anything that might reach
the struct through another name — ends it, leaving every later subscript checked as written. A
guard inside a branch says nothing after the branch.

**What it rests on is the checking**, so the
one thing outside it is what the checking cannot see: bytes written into the struct through a pointer
of some other type, or by C, which are the writer's promise to keep exactly as every other guarantee
about raw memory is ([the memory model](/reference/memory/)).

**It is wired to the same switch as the check.** The one clause that does not run is one naming a
[ghost function](#ghost--what-costs-nothing-to-say), and such a clause is not told to the optimizer
either — by that same test, rather than by a second one that could drift from it. There is no build
mode, flag or optimization level that strips a check sysl emitted, and were one ever added it would
have to take the assumption with it: an optimizer told something the program no longer establishes is
a miscompile rather than a missing check.

## `sysl prove`

`sysl prove <file>` translates a module to [WhyML](https://www.why3.org/), the input language of the
Why3 platform, and discharges the resulting goals with whichever provers Why3 is configured with.
Euclid's algorithm, with what it needs said about its arguments:

```sysl
gcd(a: int, b: int) -> int
    require a >= 0
    require b >= 0
    ensure result >= 0
    variant b
    if b == 0 then a
    else gcd(b, a % b)

println(gcd(48, 18))
```

```output
6
```

```bash
$ sysl prove gcd.sysl
File /tmp/sysl-3Sktnh/sysl.mlw:
Goal rem_i32'vc.
Prover result is: Valid (0.01s, 0 steps).

File /tmp/sysl-3Sktnh/sysl.mlw:
Goal gcd'vc.
Prover result is: Valid (0.01s, 165 steps).

every goal was discharged
```

Why3's report is on standard output, one goal per checked operation the translation used and one
per function; the last line is sysl's, on standard error, and the exit status is Why3's own.

**Every `require` there is load-bearing.** Without `require a >= 0` the postcondition does not
follow — `gcd(-4, 0)` is `-4` — and the prover is left searching for a proof of something false
until it gives up: `Goal gcd'vc.` reads `Prover result is: Timeout (5.00s, …)` and the command exits
2, which says the goal was not discharged rather than that it is false.

`--emit-whyml` prints the translation instead of proving it, which is what to reach for when a goal
will not go through.

**A proof is not a build.** Nothing is emitted and nothing about `sysl build` changes. A module that
fails to prove still compiles and still runs, with every check this page describes. What the prover
buys is finding out before the program runs rather than at the trap.

### Integer overflow is a proof obligation

sysl's plain integer arithmetic wraps; WhyML's `int` is the mathematical integers, which do not.
Translating `a + b` to `a + b` would prove theorems about a language sysl is not — silently, which is
the worst kind of wrong. So in code every arithmetic operation goes through a checked wrapper whose
precondition is that the true result is representable:

```
let add_i32 (a b: int) : int
  requires { -2147483648 <= a + b <= 2147483647 }
  ensures  { result = a + b }
= a + b
```

A program that stays in range gets the mathematical model, which is exact for it. One that might not
gets a failed goal naming the operation — so `n * 2` for an `n` known only to be non-negative does
not discharge, and the same function with `require n <= 1000` does. `--overflow ignore` drops the
obligations for somebody reasoning about the rest of a function first.

Every integer parameter carries its own range as a precondition, which is not an extra demand on the
caller: it is the fact that the argument had the type it was declared with.

### Terms and programs

WhyML separates *terms*, which are mathematics and may appear in a `requires`, from *programs*, which
have state and may not. **`@ghost` is what decides which world a function lands in** — a ghost
function becomes a `predicate`, and every other function becomes a program. So a contract that calls
an ordinary function is refused, with the sentence that says to mark it.

That also means a ghost function's body must be one expression: a specification is mathematics, so it
may not declare a variable or run a loop.

### What is translated

The scalar fragment: functions whose parameters, locals and result are integers and booleans;
arithmetic and comparison; `if`; `while`; local variables and assignment; `require`, `ensure`,
`result`, `old`, both quantifiers, loop `invariant` and `variant`, function `variant`, and `@ghost`
declarations. Structs of those, with their invariants, are the next section.

Anything else is refused **by name** — *"the proof backend does not translate an array or a slice"* —
so that a gap in the translator reads as a gap in the translator, and not as a program the prover
disliked. Arrays are the largest absence.

### Structs and their invariants

A struct whose fields translate — integers, booleans, and structs of them, a generic struct at a
concrete instance among them — is a WhyML record. Construction, a field read, a field write on a
`var` or through `*self` or another `*` parameter, passing and returning by value, and a derived `==`
and `!=` (compared field by field) all translate. A member is a function taking its receiver: `self`
by value, `*self` as a WhyML `ref`.

**The struct's `invariant` is assumed and proved at exactly the points the running program checks
it** ([Checked at every write](/reference/errors/#checked-at-every-write-not-only-at-construction)). It is
*assumed* of every struct a function is handed — a `self` or `*self` receiver and every parameter of
the type — because every one of those was checked when it was last written. It is *proved* at every
construction (the zero value of a `var` with no initializer included), after every field write
(through every struct the written place is inside, innermost first), of a struct a function returns,
and of what a `*` parameter points at when the function ends. A `while` loop is told that each struct
it can write still holds its invariant.

A member that keeps the invariant proves:

```sysl
struct Range
    lo: int
    hi: int
    invariant lo <= hi

    grow(*self, k: int)
        require k >= 0 && k <= 1000
        require self.hi <= 1000000
        self.hi += k

var r = Range(2, 5)

r.grow(3)
println(r.lo, r.hi)
```

```output
2 8
```

```bash
$ sysl prove range.sysl
…
Goal range_grow'vc.
Prover result is: Valid (0.01s, 29 steps).

every goal was discharged
```

One that breaks it leaves its goal, naming the member, and the command exits 2. The running program
traps at the same write:

```sysl
struct Range
    lo: int
    hi: int
    invariant lo <= hi

    wreck(*self)
        require self.hi < 1000000
        self.lo = self.hi + 1
```

```bash
$ sysl prove wreck.sysl
…
Goal range_wreck'vc.
Prover result is: Unknown (unknown) (0.01s, 28 steps).
```

What is assumed is a fact the body may use. A count the invariant keeps positive is a safe divisor,
and the division's goal — that the divisor is not zero — follows from the assumption alone:

```sysl
struct Rate
    total: int
    count: int
    invariant count > 0
    invariant total >= 0

    mean(self) -> int = self.total / self.count

println(Rate(12, 4).mean())
```

```output
3
```

```bash
$ sysl prove rate.sysl
…
Goal rate_mean'vc.
Prover result is: Valid (0.01s, 54 steps).

every goal was discharged
```

Without the two `invariant` lines the same `mean` leaves its goal (`Timeout`): nothing says `count`
is not zero.

A struct with a field the translator cannot take is refused with the field and the struct named, as
far out as it is nested — *"the proof backend does not translate the type string, in the field 'name'
of 'Named', in the field 'inner' of 'Box'"*. A tuple, a union, a struct with no fields and one with C
bitfields are refused by name.

### Installing Why3

Why3 installs through opam and has no Homebrew formula:

```bash
$ opam install why3 alt-ergo
$ why3 config detect
```

A shell that has not run `eval $(opam env)` will not see one that is installed. Z3 works as the
prover too, and Why3 finds it once `why3 config detect` has run.
