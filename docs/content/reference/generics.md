---
title: Generics
summary: Type parameters, bidirectional inference, bounds checked at the definition, and monomorphization.
weight: 90
---

A **type parameter list** in square brackets makes a function, struct, or enum generic. A parameter
name stands for a type not yet known, and may appear anywhere a type may — a parameter type, a return
type, a field type, a variant payload, a local annotation.

```sysl
id[T](x: T) -> T = x

struct Pair[A, B]
    first: A
    second: B

var p = Pair(1, "one")

println(id(7), id("hi"), p.first, p.second)
```

```output
7 hi 1 one
```

Three further declarations take parameters without declaring a type of their own: an **`impl` block**,
whose subject is a generic type or a composed shape applied to them; a **member**, which may be generic
over types of its own beyond its type's; and a **trait**, which is then a family of promises rather
than one. All three are on [traits](/reference/traits/).

**Every parameter in one list takes a name of its own**, whatever declaration writes the list and
whatever kind each parameter is — a type, a [value](#a-parameter-may-stand-for-a-value) or a
[pack](#a-parameter-may-stand-for-a-list-of-types). A member may not reuse a name its type's block
already declares either. A function's ordinary parameter, `f[T](T: int)`, is in another namespace
and may share a type parameter's name.

```sysl
twice[U, U](a: U) -> U = a

println(twice(1))
```

```error
'U' is already a parameter of this list
```

## `[]` means type application in a type, indexing in an expression

Square brackets are reused for two things, disambiguated by **position**, with no new token:

- in a **type**, `Box[int]` and `Result[Box[int], string]` *apply* type arguments to a generic type,
  and nesting is ordinary;
- in an **expression**, `a[0]` *indexes*, and never reads as a type application.

The reuse is unambiguous because a type and an expression never occupy the same grammatical slot.
**Explicit type arguments at a call head** are the one place the two meet: the parser reads
`id[int](7)` as "index `id` by `int`, then call". The compiler resolves the head first, and a
function cannot be indexed, so the brackets are read as type arguments:

```sysl
id[T](x: T) -> T = x

println(id[int](7), id[string]("s"))
```

```output
7 s
```

**The list takes `()` and tuple types as the type grammar does**: `id[()](())` instantiates at
`unit`, `id[(int, bool)]((1, true))` at a tuple, and either may sit inside an application
(`Option[()]`, `Result[(), string]`). A subscript holding parentheses still subscripts: `a[(1)]`
indexes, and `b[()]` and `g[(i, j)]` index a type with an `Index` for `()` or for a tuple. On such
a value the parentheses may go: `g[i, j]` is a subscript with two indices
([`reference/arrays.md`](/reference/arrays/#several-indices-in-one-subscript)), read so wherever the
head is a value rather than a generic.

```sysl
id[T](x: T) -> T = x

println(id[()](()) == (), id[Result[(), string]](Ok(())).is_ok())
```

```output
true true
```

**The nearest binding wins**, as it does for every call form. A local that shadows a function's
name makes the brackets an index again, with no diagnostic about type arguments.

## Writing the type arguments

The heads below take an explicit list. A **value** argument is written exactly as a type argument
is, since the two share a list and a position:

| written | what it names |
|---|---|
| `id[int](7)` | a function, qualified or not |
| `chunk[8]()` | a value parameter — `[const N: usize]` |
| `Pair[int, real](1, 2.5)` | a constructor, qualified or not |
| `x.pick[int](3)` | a method — its **own** parameters, not the receiver's — on any receiver, a bounded type parameter's included |
| `Maybe[int].Just(1)` | a variant, which is a construction of its type — qualified or not |
| `Box[int].of(1)` | an associated function, called at the instantiation the list names — qualified or not |
| `va_arg[int](ap)` | a special form: `va_arg` and `ptr_cast` |

**A method reached through a bound takes its list the same way a method on a concrete receiver
does.** The list names the trait member's own parameters, which is the only way to supply one that
no argument mentions. A trait's default body writes it on `self` in the same form:

```sysl
trait Out
    one[A](self) -> int

    two(self) -> int = self.one[string]() + 1

struct Sink
    n: int

impl Out for Sink
    one[A](self) -> int = self.n

via[O: Out](o: *O) -> int = o.one[int]()

var s = Sink(41)
println(s.one[int](), via(&s), s.two())
```

```output
41 41 42
```

**An associated function called on an applied name runs at that instantiation**, exactly as it
does through an alias of it. For a function with no receiver, the applied name may be the only
thing that says what the type's parameters are:

```sysl
struct Of[T]
    x: T

    twice() -> int = 2

    of(x: T) -> Of[T] = Of(x)

type OfInt = Of[int]

val o = Of[u8].of(200)
println(OfInt.twice(), Of[int].twice(), Of[Of[string]].twice(), o.x + 55)
```

```output
2 2 2 255
```

The list belongs to the type, so an instance method is refused there, since a type in front of the
dot is not a value to call it on. A member read without a call is likewise told where the type is
written instead:

```sysl
struct Of[T]
    x: T

    get(self) -> T = self.x

val o = Of(3)
println(Of[int].get(o))
```

```error
'get' is an instance method of 'Of' — call it on a value, not the type
```

**A head reached through its module takes the list exactly where the bare name would**, so a type
from another module is instantiated without importing its name:

```sysl
import sysl.math.complex

val z = complex.Complex[f32](1.5, 2.0)

println(z.re, z.im)
```

```output
1.5 2
```

**Inference supplies the arguments nearly everywhere**, and a list that inference would have found
only adds noise. The explicit form is for a signature neither direction of inference reaches, such
as a kernel whose width is a value parameter that no argument mentions and whose result is `unit`:

```sysl
add[const W: usize](a: []const f32, b: []const f32, out: []f32)
    var i: usize = 0

    while i + W <= a.len
        val l: <W>f32 = a.load(i)
        val r: <W>f32 = b.load(i)

        out.store(i, l + r)
        i += W
end add

val xs: [8]f32 = [1, 2, 3, 4, 5, 6, 7, 8]
val ys: [8]f32 = [10, 20, 30, 40, 50, 60, 70, 80]
var out: [8]f32

add[4](xs[..], ys[..], out[..])

println(out[0], out[7])
```

```output
11 88
```

Without the brackets nothing says what `W` is, and the diagnostic states that directly:

```sysl
add[const W: usize](a: []const f32, out: []f32)
    val v: <W>f32 = a.load(0)

    out.store(0, v)

var xs: [8]f32
var out: [8]f32

add(xs[..], out[..])
```

```error
'W' is in neither the parameters of 'add' nor its result
```

**A list may stop short: it fills the leading parameters, and the trailing ones are inferred.** The
parameter only a bound mentions is written, and the rest come from the arguments and the expected
type, exactly as when no list is written. This holds for a function, a nested function, a method's
own parameters and an associated function's:

```sysl
trait Make
    make(n: int) -> Self

impl Make for int
    make(n: int) -> int = n * 10

decode_as[V: Make, S](n: int, source: S) -> V = V.make(n)

println(decode_as[int](4, "input"))
```

```output
40
```

What the list wrote is not reconsidered, so an argument that disagrees with it is refused rather
than re-solving the parameter. A longer list than the parameters is refused, and so is a trailing
parameter nothing in the call can settle:

```sysl
pick[A, B](a: A) -> A = a

println(pick[int](1))
```

```error
'B' is in neither the parameters of 'pick' nor its result, so nothing in this call says what it should be
```

**A type pack takes a run of the list.** A **type pack** (`..A`) stands for a list of types rather
than one, so in a written list it takes every argument the other parameters leave, and a list that
stops before it leaves it, like any parameter a shorter list does not reach, to the call's arguments
([below](#a-written-list-spreads-over-a-pack)). **A bare arrow's own parameter is always inferred**,
as described below.

An associated function selected from the **plain** name of a generic type takes its type's
parameters from the annotation on the binding. The annotation also reaches through an `unwrap()` or
an `expect(…)` when the function returns an `Option` or a `Result` of the type it builds: the binding
says what the wrapper carries, and that settles the type. The call's own arguments are read first,
so where they already settle the type, the binding is checked against it as usual:

```sysl
struct Gain[S]
    k: S

    of(x: real) -> Result[Self, string]
        if x > 1 then return Err("too loud")
        Ok(Gain(S(x)))
end Gain

val g: Gain[q15] = Gain.of(0.5).unwrap()
val h: Gain[q31] = Gain.of(0.25).expect("in range")

println(g.k, h.k)
```

```output
0.5 0.25
```

### A bare arrow is not in the list

`f: T -> U` is shorthand for a bounded type parameter: the callable's own type, which the compiler
adds and no program writes. A declaration therefore carries more parameters than were written on
it, and **the explicit list covers only the written ones**:

```sysl
chain[A, B](x: int, f: int -> A, g: A -> B) -> B = g(f(x))

println(chain[int, int](3, n -> n * 2, n -> n + 1))
```

```output
7
```

The two arrows add two parameters, and `[int, int]` still names `A` and `B`. The added parameters
cannot be written: their argument is the closure's own anonymous type, and the compiler names them
with a character no identifier may contain.

**This matters for a parameter that only a bound mentions.** Inference does not reach it, so the
list is the only way to supply it, and a declaration that also takes a callback relies on both
rules at once:

```sysl
trait Has[T]
    get(self) -> T

struct Box
    v: int

impl Has[int] for Box
    get(self) -> int = self.v

pick[B: Has[T], T, N](b: B, f: T -> N) -> N = f(b.get())

println(pick[Box, int, int](Box(4), n -> n + 1))
```

```output
5
```

**Taking an address is the one case that cannot be resolved.** `&f[…]` has no arguments to read the
callable's type from and no way to write it, so a function taking a bare arrow has no address, and
the diagnostic says why:

```sysl
chain[A, B](x: int, f: int -> A, g: A -> B) -> B = g(f(x))

val p = &chain[int, int]

println(1)
```

```error
'chain' takes a bare arrow, so it is generic in the callable's own type — and an address has no arguments to read that from, nor any way to write it. Declare the parameter as a counted callable, '&Fn(…) -> …', to give it a type that can be named
```

The [boxed spelling](/reference/types/) is what an address needs: `&Fn(T) -> U` is a type with a name,
so a function declared with one is an ordinary generic and its address is written as any other.


**Every type an annotation can spell can be written in the list.** The parser reads each item as an
expression first, so a subscript, `T`, `*T`, `&T`, `Box[T]` and `(A, B)` read as usual; where that
reading does not end the item at the `,` or `]`, it reads the item again as a type from the same
place. That admits `&sync T`, `[]T`, `[]const T`, `[N]T`, a nested application and a boxed callable:

```sysl
import sysl.buf.{Buf, buf}

struct Shared
    n: int

val shared = buf[&sync Shared]()
val views = buf[[]const u8]()
val rows = buf[[3]int]()
val nested = buf[Buf[&sync Shared]]()

println(shared.len(), views.len(), rows.len(), nested.len())
```

```output
0 0 0 0
```

A type that is refused in an annotation is refused here with the same message, so a bare callable
`int -> int` gets the advice to write `&Fn(int) -> int`. In a subscript, such a type is reported as
not being a value:

```sysl
first(xs: []const int) -> int = xs[&sync Missing]
```

```error
this is a type, and a value is wanted here
```

**The address form** `&f[T]` names one instantiation of a generic function. Its main use is a C
callback whose signature does not mention the type parameter. See
[the FFI reference](/reference/ffi/).

## Construction

Applying a generic type names a concrete instance: `Box[int]` is the type of a box of `int`,
`Pair[int, string]` a pair. **Constructing one is an ordinary construction**, with the type arguments
inferred from the arguments (`Box(41)`, `Pair(1, "one")`) or written on the name, where they mean
what an annotation means: `Pair[int, real](1, 2.5)` fixes the instantiation and checks the fields
against it. The memory mode is chosen as for any construction: `Box(41)` is a value unless a
`&Box[int]` is expected.

## Inference is bidirectional

Type arguments are inferred from two directions.

**From the arguments.** `id(7)` infers `T = int`, and inference reaches *through* a generic
construction, so every nested parameter is solved at once:

```sysl
struct Box[T]
    v: T

id[T](x: T) -> T = x

var b = id(Box(id(5)))

println(b.v)
```

```output
5
```

**From the expected type**, when the arguments cannot determine a parameter. A generic function with
no parameters has nothing in its argument list to fix `T`, so the binding's declared type supplies it
and the return type flows *inward*:

```sysl
empty[T]() -> Option[T] = None

var e: Option[real] = empty()

e match
    Some(v) -> println("some", v)
    None    -> println("none")
```

```output
none
```

**A value gives way to a type that asks for it in a box.** An argument of type `X` settles `T` at
`X`, except where the expected type, another argument or a closure's written parameter type asks for
`&X`, or for a `&Trait` that `X` implements: `T` is then that reference, and the argument is boxed as
it is in any position that takes one.

```sysl
import sysl.buf.{Buf, buf_filled}

struct Cell
    n: int

pair[T](a: T, b: T) -> (T, T) = (a, b)

run(v: int)
    val row: Buf[&Cell] = buf_filled(3, Cell(v))
    val shared: &Cell = Cell(8)
    val both = pair(Cell(v), shared)

    row[0].n += 1
    println(row[2].n, both.0.n, both.1 === shared)

run(4)
```

```output
5 4 true
```

`buf_filled` is called at `&Cell`, so the three elements are one box. A box is all that is supplied.
A width is part of the value's own type, so an `int` variable is not widened to settle `T`:

```sysl
import sysl.buf.{Buf, buf_filled}

run(n: int)
    val b: Buf[long] = buf_filled(3, n)

run(4)
```

```error
cannot initialize 'b': declared Buf[long] but the value is Buf[int]
```

**A binding with no type written waits for its first use that fixes one**
([declarations](/reference/declarations/#a-generic-value-takes-its-type-arguments-from-its-first-use)):
`val e = empty()` is read again at the type of the first `return`, argument or typed place it meets,
so the expected type may come several lines later. A use at a type the value cannot take fixes
nothing; with no use that fixes it, the value is refused where it stands.

```sysl
empty[T]() -> Option[T] = None
total(o: Option[real]) -> real = o.unwrap_or(0.5)

val e = empty()

println(total(e))
```

```output
0.5
```

```sysl
empty[T]() -> Option[T] = None

val e = empty()

println(e.is_some())
```

```error
cannot infer the type argument 'T' of 'empty' here — annotate the expected type
```

**A bare result standing where a `&T` is wanted is the `&T`**, whether the position is a `&T`
parameter or a binding declared `&T`, so the call hands back the reference it was given rather than
a box of a copy. An argument that settles the parameter first still wins, and where the parameter's
own bounds refuse the `&T` (`make[P: Zero]() -> P` at a `&int`), it is read at the `T` and the
position boxes what comes back:

```sysl
struct Mark
    n: int

pick[P](r: &Mark) -> P
    if const P::Kind == Kind.Ref
        r
    else
        *r

bump(t: &Mark)
    t.n += 1

val m: &Mark = Mark(9)
bump(pick(m))
val same: &Mark = pick(m)
println(m.n, same === m)
```

```output
10 true
```

**The expected type reaches through a form that unwraps.** What `?`, `.unwrap()`, `.expect(msg)`,
`.unwrap_or(d)` and `.unwrap_or_else(f)` yield is the success half of an `Option` or `Result`, so
what their position wants is what that half is solved as. A `match` whose arm is `Some(v) -> v` or
`Ok(v) -> v` hands the payload on as it is, and says the same:

```sysl
parse[T: Zero]() -> Result[T, string] = Ok(T.zero())
none[T]() -> Option[T] = None

run() -> Result[int, string]
    val n: u8 = parse()?
    val d: u8 = none().unwrap_or(250)
    val m: u8 = none() match
        Some(v) -> v
        None -> 5

    println(n, d, m)
    Ok(0)

run().unwrap()
```

```output
0 250 5
```

Only the success half is read. The error half is what `?` propagates and `.unwrap()` traps on, and
nothing about unwrapping says what it is, so `both[T, E]() -> Result[T, E]` behind a `?` still asks
for `E`. A `?` with nothing expected (a statement, or the receiver of `g()?.h()`) asks for `T` too:

```sysl
both[T: Zero, E]() -> Result[T, E] = Ok(T.zero())

run() -> Result[int, string]
    val n: int = both()?
    Ok(n)
```

```error
cannot infer the type argument 'E' of 'both' here — annotate the expected type
```

**A closure is read against what the unwrapped value goes to, and what it yields decides.** Its
literal takes the width the position wants. One yielding a `&T` settles the success half at the `&T`,
and one yielding a plain value leaves it the value, which a `&T` position boxes once it is unwrapped:

```sysl
struct Thing
    n: int

struct Held
    thing: &Thing

val spare: &Thing = Thing(1)
val held: Option[&Held] = Some(Held(spare))
val count: Option[int] = Some(3)

val same: &Thing = held.map(h -> h.thing).unwrap_or(Thing(2))
val made: &Thing = count.map(n -> Thing(n)).unwrap_or(Thing(2))
val byte: u8 = count.map(n -> 250).unwrap_or(0)

println(same === spare, made.n, byte + 5)
```

```output
true 3 255
```

A closure yielding something the position cannot take settles the half at what it yields, and the
position is what refuses it.

**An argument is read against what its parameter already knows.** `Ok(1)` alone says nothing of its
error type, but at a parameter written `Result[T, Fault]` the `Fault` is fixed by the declaration, so
the variant takes it and its value settles `T`. The same holds for a closure's result where the
parameter states one:

```sysl
enum Fault
    Bad

keep[T](r: Result[T, Fault]) -> Result[T, Fault] = r
run[T](f: () -> Result[T, Fault]) -> Result[T, Fault] = f()

println(keep(Ok(1)).unwrap(), run(() -> Ok("two")).unwrap())
```

```output
1 two
```

A parameter that leaves the variant's other half open as well (`both[T, F](r: Result[T, F])` called
as `both(Ok(1))`) is still refused.

The model is **unification**: each parameter is solved by matching the declared parameter and return
types against the actual argument types and the expected type. A parameter left undetermined by
**both** directions is a compile error asking for an annotation on the binding, unless the
declaration wrote a default for it ([§ A function's parameter may carry a
default](#a-functions-parameter-may-carry-a-default), and for a struct or a variant [§ A construction
takes a default last](#a-construction-takes-a-default-last)). There is no silent default.

**A literal is consulted last**, because it has no type of its own to offer. A literal takes its type
from where it appears, and a parameter still being solved cannot yet provide one. So an argument that
already has a type settles the parameter first, then the expected type, and a literal's default
applies only where nothing else reached it:

```sysl
pick[T: Add](a: T, b: T, c: T) -> T = a + b + c

println(pick(1, 2, 250u8))
```

```output
253
```

The result is a `u8` because one argument had a type and two did not, while `id(7)` is an `int`
because no argument had one. Once the parameter is solved, the literals are read against it, in the
same order the operand rule uses inside an expression.

**An `if` or a `match` every arm of which is a literal counts as one**, as does a block ending in one,
however they nest; an arm that leaves (`continue`, `return`, a `panic`) is no evidence either way. So
the expected type reaches the arms exactly as it reaches a single literal, and no suffix is needed:

```sysl
import sysl.buf.{Buf, buf_filled}

val c = true
val live: Buf[u8] = buf_filled(3, if c then 255 else 0)

println(live.len(), live[0])
```

```output
3 255
```

An arm that does not fit is refused at that arm, as a lone literal is: under `Buf[u8]`,
`if c then 256 else 0` says `the literal 256 does not fit byte` at the `256`, and `if c then 1 else 2.5`
points at the `2.5`, the one arm the `u8` could not reach:

```sysl
import sysl.buf.{Buf, buf_filled}

val c = true
val b: Buf[u8] = buf_filled(3, if c then 1 else 2.5)
```

```error
'value' of 'sysl.buf.buf_filled' is byte, but real was given
```

**A construction built only from literals is consulted last for the same reason.** `Some(3)` is a
call rather than a literal, but the only thing that gives it the type `Option[int]` is the unsuffixed
`3`. An argument carrying a type of its own therefore outranks it, whichever end of the call it is
written at:

```sysl
same[T: Eq](a: T, b: T) -> bool = a == b

var s: Option[usize] = Some(3)

println(same(s, Some(3)), same(Some(3), s), s == Some(3), Some(3) == s)
```

```output
true true true true
```

An array literal and a generic struct follow the same rule, and it nests: `Some(Some(3))` is built
only from literals at every level.

**Two things stop it, and each is an explicit statement of the type.** A **suffix** anywhere inside
fixes the width, so `Some(3u8)` has a type of its own, and disagreeing with it is a diagnostic. An
ordinary **call** is not a construction: `f(3)` is written exactly as `Some(3)` is, but its result
has nothing to do with the literal passed in, so it keeps its declared return type.

```sysl
f(n: int) -> Option[int] = Some(n)

var s: Option[usize] = Some(3)

println(f(3) == s)
```

```error
'==' needs matching types, got Option[int] and Option[usize]
```

**A parameter is solved to the type that was *written*.** Where that is a
[transparent subtype](/reference/declarations/#type-declarations), the parameter carries the subtype
rather than the base it is stored as, however the call states the type:

```sysl
type Age = int within 0..150

widest[T]() -> T = T::Max

val written = widest[Age]()
val expected: Age = widest()

println(written, expected)
```

```output
150 150
```

The three routes agree because they are three ways of saying the same thing. Writing `Age` at the
call, passing an `Age` as an argument, and annotating the binding `Age` each name the type the call
is instantiated at; a result that depended on which one was used would describe the *call* rather
than the type.

A transparent subtype still **is** its base for every value: an `Age` is accepted where an `int` is
expected, and the reverse. A type parameter is not a value, though. It is the name a body is written
against, and the body may ask it something its base would answer differently. `T::Max` is the only
such question.

**A parameter bounded by `Integer` or `FixedPoint` is the exception: left to inference, it is solved
to the base.** The members those two families promise are the base's — `wrap`, a sum that leaves the
range — and a body written against the bound usually means them there, so an argument of a type that
checks its values passes as its base, and the parameter is the base:

```sysl
type Small = int within 0..2

past[I: Integer](n: I) -> I = I.wrap(n + 5)
top[I: Integer](n: I) -> I = I::Max

val s: Small = 2

println(past(s), top(s))
```

```output
7 2147483647
```

That is a rule about inference and nothing else. A constrained type meets the bound, so naming it
outright is accepted and the parameter is the type named — in a call's own list, in the leading
part of one (`both[Small](s, s)`, the rest inferred), at a function's address (`&past[Small]`), or as a generic type's argument:

```sysl
type Small = int within 0..2

next[I: Integer](n: I) -> I = I.wrap(n + 1)
top[I: Integer](n: I) -> I = I::Max

val s: Small = 1

println(next[Small](s), top[Small](s), top[int](s))
```

```output
2 2 2147483647
```

A subtype that checks nothing — a second name for its base, a plain `new` type — is untouched, and
so is every blanket `impl`: `impl[T: Integer] Show for T` still answers at a `Small`, whose `Self`
is the `Small`. A parameter no value settles as the base stays the type written too — a `[]Small`
handed to a `[]I`, or a `new` type with a range, whose values convert only where a conversion is
written — and a body reaches such a type's base through
[`T::Base`](/reference/reflection/).

**Whatever the bound promised is there at every instance, however the instance was spelled.** Where
the parameter is a subtype — written in the call, inside a slice or a `Buf`, as a generic type's
argument, at a function's address taken with the type written, or a `new` type — `I.wrap` acts on
the base's bits and answers in the subtype, running the subtype's own check as a construction does.
A result that leaves the type traps with the type's message; it never becomes a value the type
promises not to hold:

```sysl
type Small = int within 0..2

past[I: Integer](n: I) -> I = I.wrap(n + 5)

val s: Small = 2

println(past(s))
println(past[Small](s))
```

```output trap
7
```

The same holds whichever way a generic type or a slice carries the subtype in:

```sysl
type Small = int within 0..2

struct Box[T: Integer]
    v: T

impl[T: Integer] Box[T]
    next(self) -> T = T.wrap(self.v + 1)

first[I: Integer](xs: []I) -> I = I.wrap(xs[0] + 1)

val one: Small = 1
var xs: [1]Small = [1]

println(Box(one).next(), first(xs[..]))

val two: Small = 2

println(Box(two).next())
```

```output trap
2 2
```

A bound that *requires* the family promises the same: with `trait Tr: Integer`, a `[I: Tr]` body may
say `I.wrap` exactly as an `[I: Integer]` body may.

**`null` is not consulted at all; it waits.** Unlike a literal, it has no default to fall back on.
The argument that cannot contribute is set aside, the others solve the parameter, and `null` is then
read against the result:

```sysl
two[T](a: *T, b: *T) -> bool = a == b

var x = 3

println(two(&x, null), two(null, &x))
```

```output
false false
```

The order of the arguments does not matter, and setting `null` aside cannot lose the solution,
because an argument with no type of its own has nothing to unify. Where nothing else reaches the
parameter, the call is refused rather than defaulted: inference does not invent a pointee type.

```sysl
one[T](a: *T) -> bool = true

println(one(null))
```

```error
'null' takes its type from its context, and there is none here
```

**A closure waits for the same reason, and contributes once it is typed.** A closure carries no type
of its own, since its parameters come from the position it is written in, so it is set aside at
first. Once typed, its result joins the solution, and the closures still waiting are read against
it. One closure's result can therefore be another's parameter, regardless of *which one is declared
first*:

```sysl
forward[T](f: int -> T, g: T -> int) -> int = g(f(0))

backward[T](g: T -> int, f: int -> T) -> int = g(f(0))

println(forward(n -> n + 1, n -> n * 2), backward(n -> n * 2, n -> n + 1))
```

```output
2 2
```

The two declarations differ only in the order of their parameters. Each round of inference reads the
arguments it *can*, so an argument waits on what it needs rather than on its position.

**A parameter that mentions no type parameter takes no part in inference**, and its argument is
checked against it exactly as for a non-generic function:

```sysl
at[T](x: T, n: usize) -> string = n.to_string()

println(at("v", 7))
```

```output
7
```

This matters because inference examines the arguments before it knows any types. Without this rule a
generic function would lose the rules that need an expected type: a parameter's type fixing an
unsuffixed literal, and the coercions to `&T` and to a trait object. A `usize` parameter stays a
`usize` even in a generic declaration.

### Members and associated functions

**A method needs no inference for its type's parameters.** Its receiver already *is* a `Box[int]`,
so the type's arguments are read rather than solved.

**An associated function has no receiver**, which puts it in the same position as a generic free
function, so it is inferred by exactly the rule above:

```sysl
struct Box[T]
    v: T

    of(x: T) -> Box[T] = Box(x)

var b = Box.of(41)

println(b.v)
```

```output
41
```

`Self` in the signature is the type applied to its own parameters, so writing `-> Self` and writing
`-> Box[T]` infer alike.

**A type reached through its module infers exactly as its imported name does**, a dotted path being
one name, so what receives `complex.Complex.i()` settles its arguments as it would `Complex.i()`'s:

```sysl
import sysl.math.complex

val z: complex.Complex[f32] = complex.Complex.i()

println(z.re, z.im)
```

```output
0 1
```

**A type parameter that stands for a generic type brings that type's arguments with it**, so there
is nothing to infer: when `T` is `Box[int]`, `T.origin()` calls `Box[int].origin`, not `Box.origin`
with its argument still to be found. A generic body therefore reaches an associated function of a
generic type with no annotation, which is what makes [`T.zero()`](/library/math/) usable in a body
that knows neither the width nor whether the type is a `Complex`:

```sysl
trait Origin
    origin() -> Self

impl Origin for int
    origin() -> int = 0

struct Box[T]
    v: T

impl[T: Origin] Origin for Box[T]
    origin() -> Box[T] = Box(T.origin())

seed[T: Origin](xs: []const T) -> T
    var s = T.origin()

    s

var bs: []Box[int] = [Box(7)]

println(seed(bs).v)
```

```output
0
```

**That is also how a composed type's associated function is reached.** A slice has no name a call
could be written through, so `[]int.origin()` is no expression, but an `impl` of a trait for `[]T`
may still supply a member with no receiver: a body bounded by the trait reaches it through its
parameter, which is how `collect` builds a slice ([`FromIter`](/library/iter/)). A slice has no
block of its own members to declare one in — `impl[T] []T` is no declaration — so a trait's is the
only kind it can have.

```sysl
trait Origin
    origin() -> Self

impl[T] Origin for []T
    origin() -> []T = []

seed[T: Origin]() -> T = T.origin()

val xs: []int = seed()

println(xs.len)
```

```output
0
```

`Self` inside the type's own body is the same case seen from inside, and needs no annotation either.
A **bare** type name is different: `Box.origin()` applies `Box` to no arguments, so there the
expected type alone settles them.

**A member's own type parameters are inferred the same way.** The receiver supplies the *type's*
arguments and says nothing about the member's, so those are solved by the rule above:

```sysl
struct Pair[A, B]
    first: A
    second: B

struct Box[T]
    v: T

    with[U](self, x: U) -> Pair[T, U] = Pair(self.v, x)

var b = Box(1)
var p = b.with("x")

println(p.first, p.second)
```

```output
1 x
```

The two lists are checked against their bounds separately, each under its own names. The names must
not collide: a member may not name one of its own parameters the same as one of its type's.

## Bounds

**A type parameter is bounded by a trait, and the bound states what the body of a generic may assume
about the parameter.**

### An unbounded parameter permits only what every type supports

With no bound, `T` may be used only for the operations every sysl value supports. Because of the
memory model, that is a useful set: a value can be **copied, assigned, passed, returned, and stored**
in a struct field, an enum payload, an array, or a slice.

That set covers `id[T]`, `Box[T]`, `Pair[A, B]`, and every other container: they move data around
without inspecting it, and they need no bound.

```sysl
struct Box[T]
    v: T

keep[T](x: T) -> Box[T] = Box(x)

var a = keep(5)
var b = keep("hi")

println(a.v, b.v)
```

```output
5 hi
```

**Every sysl value is copyable**: assignment copies, and copying a value that holds a `&T` retains
it. There is therefore **no `Copy` bound to write.** This is simpler than Rust, where `T` is
move-by-default and `T: Copy` or `T: Clone` appear throughout generic signatures. In sysl, holding
and passing along any `T` is the unmarked baseline.

What an unbounded `T` may **not** do is anything that assumes structure: no operator, no method call,
no field access, no index. Each is a capability some types have and others lack, so each requires a
bound that guarantees it, and each is refused **at the definition** with the bound to write:

```sysl
sum[T](a: T, b: T) -> T = a + b

println(sum(2, 3))
```

```error
'+' needs 'T: Add'
```

A subscript is among them, because a subscript *is* the single method of `Index`, so it is checked
against the bounds exactly as a method call is.

**A field is the exception.** Every other unsupported use names the bound that would allow it. A
field names none, because a trait describes *behaviour* and a field is *layout*, so no bound can
supply one:

```sysl
first[T](x: T) -> int = x.v

println(1)
```

```error
'T' is a type parameter, so it has no fields to read — a field is layout, and no trait declares a property 'v' that a bound could promise instead
```

This is decided at the definition, not by the types that are later passed in: `first[T](x: T) = x.v`
is an error even if every call passes a type with a `v`. A generic reaches a value's data through a
member the bound declares, which also lets two types satisfy one bound while storing the value
differently.

`x.v` looks like a field read but need not be one, so the diagnostic is issued only after looking for
a **property** of that name. A property is behaviour, a trait may declare one, and reading it through
a bound is as ordinary as calling a method.

### A body is checked where it is written

**A generic body is checked against its bounds at its definition, whether or not anything
instantiates it.** A member reached on a type parameter must come from one of its bounds: a bound
written on the parameter, on the enclosing `impl`, or in a `where` clause, a trait any of those
requires, or the bound on an associated type (`[H: Holder[Item: Base]]`). The refusal names the
bounds that were searched and the bound to add:

```sysl
trait Base
    b(self) -> int

count[T: Base](x: T) -> int = x.next().unwrap()

println(1)
```

```error
'next' needs 'T: Iterate' — 'T' is bounded by 'Base', and neither it nor a trait it requires declares 'next'; add 'T: Iterate'
```

The same rule refuses a member missing from a generic type a parameter stands in — `Wrap[T]`,
`Option[T]` — since the type's own name fixes its members and it is missing at every instantiation.
`w` below is never called, and is refused all the same:

```sysl
struct Wrap[T]
    v: T

impl[T] Wrap[T]
    w(self) -> int = self.next() + 1

println(1)
```

```error
type 'Wrap' has no method 'next'
```

With the bound written, the body is accepted, and each instantiation is held to the bound where
it is made:

```sysl
trait Base
    b(self) -> int

struct Two
    n: int

impl Base for Two
    b(self) -> int = self.n * 2

struct Wrap[T]
    v: T

impl[T: Base] Wrap[T]
    w(self) -> int = self.v.b() + 1

println(Wrap(Two(3)).w())
```

```output
7
```

What depends on the type arguments is still asked where they are known: a member a conditional
`impl` supplies (`impl[T: Base] Base for Wrap[T]`), a specialisation, the `where` clauses a use
site must meet, and a value of a concrete-looking type the body computed from a parameter — a lane
comparison's mask, a range's counter — whose type only the instantiation settles.

### A bound is a trait, written `[T: Trait]`

```sysl
sum[T: Add](a: T, b: T) -> T = a + b

smaller[T: Ord](a: T, b: T) -> T = if a < b then a else b

println(sum(2, 3), smaller(9, 4))
```

```output
5 4
```

`a + b` inside `sum` type-checks **because** `T: Add` provides the operator. Without the bound, `sum`
fails *at its own definition*, at the line that made the unsupported assumption. **This is the main
advantage over the template model: the error is reported on the definition that is wrong, not on a
distant caller that instantiated it with the wrong type.** Swift, Kotlin and Scala also check bounds
at the definition; C++ templates defer the check to instantiation.

Operators are available through bounds because [operators *are* trait
methods](/reference/expressions/#operator-dispatch): `+` is `Add`, `<` is `Ord`, `==` is `Eq`.

**Multiple bounds are joined with `+`:** `[T: Ord + Hash]` requires both. The `+` is unambiguous in a
bound position, since it stands between trait names rather than values.

**A bound is the trait *applied***, so it carries the trait's own type arguments where it has any:

| written | means |
|---|---|
| `[X: Sink[int]]` | the body's `x.put(…)` takes an `int` |
| `[X: Into[Y], Y]` | and `Y` is solved at the call |
| `[X: Into[Y], Y: Display]` | a body that may also print what the conversion yields |
| `[F: Fn(int) -> R, R]` | a callable of that shape, called as `f(x)` ([function types](/reference/types/#function-types)) |

The arguments are ordinary types, so one may name another parameter of the same declaration, and
what a body may do with that parameter is what *its* bounds allow. Inference does not run backwards
through a bound: a parameter that appears only there is solved from the result type or annotated.

**A bound also makes the trait's
[associated types](/reference/traits/#a-trait-may-declare-an-associated-type) available**, written
`T::Name`. They cover what the table above cannot: a trait argument is written by whoever names the
trait, but an associated type is chosen by the *implementation*. With `[S: Seq]`, a body names
`S::Item` without the caller having to write it, and `S::Item` is abstract there, allowed exactly
what the trait declares for it, as `S` itself is.

**`S::Item` may appear wherever a type may, including in a callable's signature.** A bare arrow is
shorthand for a bound of its own, so `f: S::Item -> N` is a parameter whose type is never written
out: the implementation chose it, the bound reaches it, and the closure at the call site is
monomorphized against it without being boxed.

```sysl
trait Walk
    type Item

    step(*self) -> Option[Self::Item]

struct Down
    n: int

impl Walk for Down
    type Item = int

    step(*self) -> Option[int]
        if self.n <= 0 then return None

        self.n -= 1
        Some(self.n)

first_of[S: Walk, N](s: *S, f: S::Item -> N) -> Option[N] =
    s.step() match
        Some(t) -> Some(f(t))
        None -> None

var d = Down(3)

println(first_of(&d, n -> n * 10).expect("a step"))
```

```output
20
```

`n` is an `int` because `Down` declares `type Item = int`; `first_of` never mentions `int`.

### A reference meets its referent's bounds

A member call sees through one level of `&` or `*` ([traits]({{< ref "traits" >}})), so `r[i]` and
`r.len()` on a `&Buf[int]` reach the buffer. A bound agrees with it: a `&T`, a `&sync T` or a `*T`
meets `B` wherever `T` does, and the body, instantiated at the reference, reaches the referent's
members exactly as the same call written on the reference would. A write through one lands in the
object the caller holds, and an associated type is the referent's:

```sysl
import sysl.buf.{Buf, buf}

read_at[C: Index[usize, int]](c: C, i: usize) -> int = c[i]

write_at[C: IndexSet[usize, int]](c: C, i: usize, v: int)
    var w = c
    w.index_set(i, v)

struct Up
    i: int
    hi: int

impl Iterate for Up
    type Item = int

    next(*self) -> Option[int]
        if self.i >= self.hi then return None

        self.i += 1
        Some(self.i)

first[I: Iterate](it: I) -> Option[I::Item]
    var c = it
    c.next()

main()
    var b: Buf[int] = buf()
    b.push(1)
    b.push(2)

    val r: &Buf[int] = b

    write_at(r, 0, 10)
    write_at(&b, 1, 20)
    println(read_at(b, 0), read_at(r, 1), read_at(&b, 0))

    var up = Up(0, 3)

    println(first(&up).unwrap(), up.i)
```

```output
10 20 10
1 1
```

**It is the traits a call on a reference reaches its referent through, and no others.** A reference
is refused a bound its referent meets where that would make the body do something the same call on
the reference does not, and the refusal says which:

- **through a `*T`, `Eq` and `Hash`**, which a pointer meets by its address
  ([memory]({{< ref "memory" >}})), and a trait that requires either. A `&T` meets both through its
  referent where the referent has them and by its identity where it does not, so a trait requiring
  either is met through a `&T` like any other;
- **through a `*T`, an operator's trait** — `PartialOrd`, `Add` and the rest, and `Ord`, which
  requires `PartialOrd` — since a pointer's arithmetic is its address's. A `&T` meets them through its
  referent, because [an operator sees through a reference](#operators-see-through-a-reference);
- **a required member naming `Self` away from its receiver**, such as `merge(self, other: Self)`,
  since `Self` would be the reference in the body and the referent in the implementation — whether
  or not the body calls it. A member the trait **provides** in that shape is no refusal where the
  trait takes no parameters of its own (below);
- **an associated function or a static property**, which is reached through the type, and a
  reference's type has none of its referent's;
- **through a `*T`, a member taking `&self`**, which needs the counted box a pointer does not carry;
- **a second level**: a `& &Buf[int]` meets nothing through the buffer, as `rr.len()` does not reach it.

```sysl
struct N
    v: int

impl Ord for N
    lt(self, rhs: N) -> bool = self.v < rhs.v

least[T: Ord](a: T, b: T) -> bool = a < b

main()
    val n: *N = null
    println(least(n, n))
```

```error
'least' requires its type parameter 'T' to implement 'Ord', but *N does not — N implements it, but 'PartialOrd' is an operator's, and an operator does not see through a pointer
```

**A member the trait provides is read with `Self` the reference, as it is read with `Self` the
object** ([traits]({{< ref "traits" >}}), § A provided member is read with `Self` the object). A
call through the bound at `&C` or `*C` to a member the trait reaches only as its default runs the
trait's default made real at `Self = &C`, and the required members it calls see through to the
referent's. So `twin` at a `&Counter` answers the `Pair[&Counter]` a body written against `T`
expects, two shares of the caller's counter, and a `tick` through either reaches the caller's
counter rather than a copy — Rust's `by_ref`. It is the trait's default and never the referent's own,
as on an object: an `impl` that replaced it wrote a body whose `Self` is the referent.

```sysl
struct Pair[T]
    a: T
    b: T

trait Tick
    tick(*self)
    seen(self) -> int

    twin(self) -> Pair[Self] = Pair(self, self)

struct Counter
    n: int

impl Tick for Counter
    tick(*self)
        self.n += 1
    seen(self) -> int = self.n

both[T: Tick](t: T) -> int
    val p = t.twin()
    var x = p.a

    x.tick()
    x.seen() + p.b.seen()

main()
    val c: &Counter = Counter(0)
    val o: &Tick = Counter(3)
    var d = Counter(5)

    println(both(o))
    println(both(c), c.n)
    println(both(&d), d.n)
    println(both(d), d.n)
```

```output
8
2 1
12 6
13 6
```

By value (`both(d)`) the pair holds two copies, and the tick reaches only the first.

A trait **with parameters of its own** keeps the reference out for such a member still, as a required
member does: the default would need the trait's arguments at the reference, and the call is not
made for it.

`Display` and `Debug` are reached through, so `v.display(…)` on a `T` at `*P` is `P`'s. What
`v.to_string()` and `s"${v}"` render is decided by the rule for showing a value, and a raw
pointer is shown as its address there ([traits]({{< ref "traits" >}})), at `T = *P` as on a `*P`
local.

### Operators see through a reference

**An operator resolves through a `&T`.** An operand held as a counted reference — a `&T` or a
`&sync T` — is read through to the `T` it reaches, one level, as a member call's receiver is, and the
operator is `T`'s. That holds for every binary operator, `-` and `~`, the orderings, and the
compound assignments. A reference has no arithmetic and no order of its own, so nothing is taken
from it; `==` keeps its own rule, the referent's `Eq` where it has one and identity where it does
not ([memory]({{< ref "memory" >}})).

- **The forms mix**: `&T op &T`, `&T op T`, `T op &T`, a literal either side, and a `&T` beside a
  `&sync T`. A literal beside a `&T` is read at what `T`'s implementations take, as beside a `T`.
- **The right operand is the one the implementation was written to take.** Where `T` implements the
  operator at the reference — `impl Add[&Big, &Big] for Big` — the right operand stays a reference;
  otherwise it is read through as well.
- **`r op= v` on a `&T` place is `r = r op v`**: the result is stored into the place, a `T` boxed
  into it or the `&T` the implementation gives back. What the place held before is not written, so
  another reference to it keeps its value. The place is read twice, so it is a name, or fields and
  subscripts of one by a name or a literal; a place with a call in it is refused, as is a write of
  several places at once.
- **A bound on an operator's trait is met through a `&T`**: `[T: Add]` at `&V` is met by `V`'s `Add`,
  whose `Rhs = Self` is `V` on both sides of the body's `a + b`, and a member of the trait named in
  the body (`a.lt(b)`) reads through the same way. Through a `*T` it is not: a pointer's arithmetic
  is its address's.
- **One level**: a `& &T` reads through to the `&T`, which has no operators.

So **a type with a `Drop`, held only as a `&T`, has operators**. Its implementations take `self` —
the copy a method is handed — and name `&Big` where they take or give another value:

```sysl
struct Big
    n: int

impl Drop for Big
    drop(self) = println("free", self.n)

impl Add[&Big, &Big] for Big
    add(self, rhs: &Big) -> &Big = Big(self.n + rhs.n)

impl Add[int, &Big] for Big
    add(self, rhs: int) -> &Big = Big(self.n + rhs)

impl Ord for Big
    lt(self, rhs: Big) -> bool = self.n < rhs.n

total[T: Add](a: T, b: T) -> T = a + b

run()
    val a = Big(1)
    val b = Big(2)
    var acc = a + b

    acc += 10
    println(acc.n, a < b, total(a, b).n)

run()
```

```output
free 3
13 true 3
free 3
free 13
free 2
free 1
```

A referent with no implementation is the one the refusal names:

```sysl
struct W
    n: int

main()
    val a: &W = W(1)
    println((a + a).n)
```

```error
operator '+' is not defined for W
```

### A trait object satisfies a bound on the trait it dispatches through

A bound asks whether the members it names can be called on the value. A `*Trait` or a `&Trait` does
not know which type it holds, but it carries a **table** of exactly those members, so it satisfies
the bound, and one generic function accepts both a concrete type and an object erased from it:

```sysl
trait Shape
    area(self) -> int

struct Rect
    w: int
    h: int

impl Shape for Rect
    area(self) -> int = self.w * self.h

total[T: Shape](x: T) -> int = x.area()

var o: &Shape = Rect(3, 4)

println(total(Rect(3, 4)))
println(total(o))
```

```output
12
12
```

**[Monomorphization](#monomorphization) works unchanged.** An object type is a concrete type, a pair
of words, so the body is instantiated at `&Shape` exactly as it is at `Rect`, once each. The two
instantiations differ in what `x.area()` compiles to: a direct call in one, an indirect call through
the table in the other. That difference is decided as for any two instantiations, by the type the
parameter is bound to.

**This works because of object safety.** A trait that *requires* a member which cannot be
dispatched, such as one that mentions `Self` outside its receiver, has no object type *at all*,
rather than an object missing that member. So the existence of a `&Shape` guarantees that every
member of `Shape` is reachable through it.

**A member the trait provides is reachable without a slot.** One that declares type parameters of
its own, or mentions `Self` away from its receiver, is not in the table, and an object reaches it as
the trait's default body read with `Self` the object
([traits](/reference/traits/#a-provided-member-is-read-with-self-the-object)). So it takes nothing
from the bound: an object of a trait with a provided `map` or `fold` meets `[I: It]` exactly as one
of a trait without them does, and the bounded body may call either.

**The one exception is a *required* member that declares type parameters of its own**, which is left
out of the *table* rather than out of the object ([traits](/reference/traits/#object-safety)) and has
no body to be read in its place. A bound requires every member, so an object does not satisfy a bound
on such a trait. The diagnostic names the reason, since otherwise it would read as a `&Applies`
failing to implement `Applies`:

```sysl
trait Applies
    tag(self) -> int
    apply[U](self, f: &Fn(int) -> U) -> U

struct N
    v: int

impl Applies for N
    tag(self) -> int = self.v
    apply[U](self, f: &Fn(int) -> U) -> U = f(self.v)

total[T: Applies](x: T) -> int = x.tag()

val o: &Applies = N(3)

println(total(o))
```

```error
a bound promises every member and an erased value reaches only what its table holds
```

The concrete value is unaffected: `N(3).apply(…)` is an ordinary call, and a bound on a type
parameter reaches it at every instantiation. Only the erased form lacks the member.

**Required** traits follow without a rule of their own. `trait Shape: Display` puts the slots of
`Display` in the object's table, and a bound on a trait is satisfied wherever a bound on a trait that
requires it is, so a `show[T: Display](x: T)` accepts the same `o`.

An object does not satisfy a bound on any *other* trait: the table answers the bound, and a trait
with no slots in it cannot.

```sysl
trait Shape
    area(self) -> int

trait Weighed
    weight(self) -> int

struct Rect
    w: int
    h: int

impl Shape for Rect
    area(self) -> int = self.w * self.h

heft[T: Weighed](x: T) -> int = x.weight()

var o: &Shape = Rect(3, 4)

println(heft(o))
```

```error
'heft' requires its type parameter 'T' to implement 'Weighed', but &Shape does not
```

**Satisfying a bound is not the same as being erasable again.** A bound asks what may be *called*
through a value; forming an object asks what may be *assembled* from its type, and a table is built
from a type's implementations. An object has none, so a `&Shape` cannot be converted to a `&Display`
even though the slots of `Display` are inside its table: a run of slots in one table is not a table
of its own ([traits]({{< ref "traits" >}})).

### A trait object stands in for a parameter behind a mode

A parameter written `p: *P` or `p: &P` asks for a pointer to *some* type implementing the bound. An
object is exactly that, a pointer to a type nobody remembers, so handed a `*Port`, `P` binds to the
trait `Port` itself and `*P` is the object. Every call through `p` dispatches through its table:

```sysl
trait Port
    mask(self) -> u32

struct Board
    level: u32

impl Port for Board
    mask(self) -> u32 = self.level

send[P: Port](p: *P, v: u32) -> u32 = p.mask() + v

var b = Board(40)
val port: *Port = &b

println(send(port, 1))
println(send[Port](port, 2))
println(send(&b, 3))
```

```output
41
42
43
```

The first two calls are one instantiation, at `Port`, whatever type the object was made from; the
third is the ordinary one, at `Board`. An object of a trait that requires `Port` stands in the same
way, and `P` can be handed on to another generic, inferred or written as `inner[P](p)`.

**A trait has no layout, so the body may only ever reach `P` behind `*` or `&`.** A `P` by value, as a
parameter, a local or a result, `sizeof(P)`, `[4]P`, `Buf[P]`, `P(…)`, a static member and an
associated type `P::Item` all need the type rather than an object of it, and the call says which line
of the body asked for one:

```sysl
trait Port
    mask(self) -> u32

struct Board
    level: u32

impl Port for Board
    mask(self) -> u32 = self.level

copy[P: Port](p: *P) -> u32
    val held: P = *p
    held.mask()

var b = Board(40)
val port: *Port = &b

println(copy(port))
```

```error
'copy' uses 'P' by value at line 11, so a trait object cannot stand in for it
```

**An associated type is refused rather than read off the object.** The object's type fixes it, but a
body written against `P::Item` reads it as a type to lay out, which is the same need. **The parameter
must be bounded**: the calls go through the table of the trait a bound names, so a `[P](p: *P)`
handed an object is refused rather than bound to a trait it asks nothing of. A generic *type* inferred
at an object, such as `Wrap(port)` for a `struct Wrap[P: Port]` holding `p: *P`, follows the same rule,
and a field holding `P` by value is refused where it is declared.

**A generic type applied to the parameter is a use behind a mode exactly when the type reaches it only
behind one.** `Wrap[P]` lays out a pointer to the object, so it may be a parameter's type, a result, a
local or another generic type's field:

```sysl
trait Port
    mask(self) -> u32

struct Board
    level: u32

impl Port for Board
    mask(self) -> u32 = self.level

struct Wrap[P: Port]
    p: *P

wrap[P: Port](p: *P) -> Wrap[P] = Wrap(p)

send[P: Port](p: *P, v: u32) -> u32
    val w = wrap(p)
    w.p.mask() + v

var b = Board(40)
val port: *Port = &b

println(send(port, 2))
```

```output
42
```

A type that holds the parameter by value somewhere along its fields — directly, in an array, or in
another generic type that does — needs its layout even behind a pointer, and the refusal names the
fields that hold it:

```sysl
trait Port
    mask(self) -> u32

struct Board
    level: u32

impl Port for Board
    mask(self) -> u32 = self.level

struct Cell[T]
    v: T

struct Shelf[P: Port]
    cell: Cell[P]

peek[P: Port](p: *P) -> u32
    val s: *Shelf[P] = null
    p.mask()

var b = Board(40)
val port: *Port = &b

println(peek(port))
```

```error
'peek' uses 'P' in 'Shelf[P]' (its field 'cell.v' holds 'P') at line 17
```

### A type's own parameters carry bounds too

The same bracketed list means the same thing on a struct or an enum, and it is where the type states
what it assumes:

```sysl
struct SortedPair[T: Ord]
    lo: T
    hi: T

    ordered(self) -> bool = self.lo < self.hi

var s = SortedPair(1, 2)

println(s.ordered())
```

```output
true
```

A bound on a type has two effects.

**Every application of the type must satisfy it**, wherever the application is written: a declared
parameter, a result, a field of another type, a variant's payload, a construction:

```sysl
struct SortedPair[T: Ord]
    lo: T
    hi: T

struct P
    v: int

var s = SortedPair(P(1), P(2))

println(1)
```

```error
'SortedPair' requires its type parameter 'T' to implement 'Ord', but P does not
```

Where the argument is itself a type parameter, its own bounds decide, so a function taking a
`SortedPair[U]` must bound `U` by at least what `SortedPair` requires. A bound is satisfied by a
bound one level out.

**The type's members may assume the bound, so they are checked at their definition.** A member of a
generic type is checked once, with the parameters standing for themselves, by the same pass that
checks a bounded generic function. A method calling something no bound allows is reported on its
own line whether or not anything instantiates the type. A generic type's fields are laid out once
the same way, which catches a field that applies another bounded type to this one's parameter.

**A bound is declared once, at the type, and is in force everywhere its parameters appear**: a
member's signature and body, a field's type, a variant's payload. It is not restated per member, as
in Swift and Kotlin; Rust requires it to be repeated on each `impl`.

### A bound may be written out of line, with `where`

A declaration with several parameters and several bounds pushes its parameter list, its result and
its body to the right, and the most important part, what the function *takes*, becomes harder to
read. `where` puts the bounds after the signature instead:

```sysl
show[T](x: T) -> string where T: Display = x.to_string()

println(show(42))
```

```output
42
```

**It is the same bound in a different place.** A clause is folded into the bracketed list, so
`show[T: Display](x: T)` and the form above are one declaration written two ways, with the same
inference, diagnostics and monomorphization. The choice is about layout, not meaning.

**The two may be mixed**, so the choice is made per bound: a short constraint stays in the
brackets, and a long one that would crowd the signature goes after it.

```sysl
same[T: Eq](a: T, b: T) -> string where T: Display =
    if a == b then a.to_string() else "different"

println(same(3, 3))
println(same(3, 4))
```

```output
3
different
```

The clause is a comma-separated list, and each entry joins its traits with `+` exactly as a bracketed
bound does. It goes at the end of the header line, after the result type and before the `=` or the
indented block, and it is written the same way on a function, a member, a struct, an enum, a trait
and an `impl`:

```sysl
struct SortedPair[T] where T: Ord
    lo: T
    hi: T

    ordered(self) -> bool = self.lo < self.hi

var s = SortedPair(1, 2)

println(s.ordered())
```

```output
true
```

**A clause bounds a parameter the declaration declares, or one associated type of it**: `where
M::Item: Spare` is the bound `[M: Maker[Item: Spare]]` written after the signature, asked of the
[associated type](/reference/traits/#a-trait-may-declare-an-associated-type) that one of `M`'s bounds declares, directly or
through a trait it requires. It reads, infers and is checked exactly as the bracket form is, on a
function, a member, a struct, an enum, a trait and an `impl` alike, and it joins whatever the bracket
already asks of `Item`:

```sysl
trait Spare
    spare() -> Self

trait Maker
    type Item

struct Cell
    v: int

impl Spare for Cell
    spare() -> Self = Cell(8)

struct Box
    n: int

impl Maker for Box
    type Item = Cell

spare_of[M: Maker]() -> M::Item where M::Item: Spare = M::Item.spare()

println(spare_of[Box]().v)
```

```output
8
```

A call whose argument's choice fails the clause is refused naming the projection, `which asks that
'M::Item' implement 'Spare'`. The parameter must have a bound declaring the name — with none, or with
two that both declare it, there is no one `M::Item` to bound — and a clause reaches one step: a deeper
path, `M::Item::Inner`, is asked through the bound on `M::Item`, as `where M::Item: Holder[Inner: Spare]`.

Any other name is refused where it is written:

```sysl
show[T](x: T) -> string where U: Display = x.to_string()

println(show(1))
```

```error
this declaration has no type parameter 'U', so a 'where' clause has nothing to bound — it takes 'T'
```

The one other thing a clause may name is `Self`, on a **member**: `where Self: Trait` and `where
Self::Item: Trait` are the member's own
[condition](/reference/traits/#a-member-may-carry-a-condition-of-its-own), which says where it may be
called rather than bounding a parameter. On a generic type's member the body is read once, at its
definition, with the condition taken as given: `where Self::Item: Ord` on a member of `Stack[T]`
whose `Item` is `T` reads the body as `[T: Ord]` would. What the condition does not grant is refused
there, whether or not anything calls the member:

```sysl
trait Walk
    type Item
    next(*self) -> Option[Self::Item]

struct Stack[T]
    top: T

impl[T] Walk for Stack[T]
    type Item = T
    next(*self) -> Option[T] = Some(self.top)

impl[T] Stack[T]
    over(self, x: T) -> bool where Self::Item: Ord = self.top > x
    doubled(self) -> T where Self::Item: Ord = self.top + self.top

println(Stack(3).over(2))
```

```error
'+' needs 'T: Add'
```

**`Self` inside a bound is the type the bound's member belongs to**, so it is written only in a
member of a trait, an `impl` block or a type's body. On a free function, and in the header of a
type, a trait or an `impl` block, it names nothing and is refused, in the brackets and in a `where`
clause alike; the parameter is written by its own name:

```sysl
trait Scale[T]
    scale(self, by: T) -> T

struct Pair[T: Scale[Self]]
    a: T
    b: T

println(1)
```

```error
'Self' names nothing in this bound: no member of a 'trait', an 'impl' or a type encloses it, so there is no type for it to stand for — write the parameter's name, 'T'
```

A **value** parameter cannot be bounded. `[const N: usize]` already states a type, and that type is
what the argument must *be*, not a statement about what it implements. A value implements no trait,
so there is nothing for a clause to add:

```sysl
sum[const N: usize](xs: [N]int) -> int where N: Display = 0

println(sum([1, 2]))
```

```error
'N' stands for a value rather than a type, and a value implements no trait — its 'const' declaration is where the type its argument must have is written
```

**`where` is not a reserved word.** It also introduces a
[constrained type's predicate](/reference/errors/#constrained-types) in a `type` declaration,
where it follows a type rather than a signature, and it is an ordinary name everywhere else, so a
program may still name something `where`:

```sysl
type Even = new int where value % 2 == 0

where(n: int) -> int = n + 1

var e = Even(4)

println(int(e), where(1))
```

```output
4 2
```

## A parameter may carry a default

A parameter of a **trait**, a **struct**, or an **enum** may name the type to use when a use leaves it
out (a function's and a method's may too, as a last resort, in
[§ A function's parameter may carry a default](#a-functions-parameter-may-carry-a-default)):

```sysl
struct Pair[A, B = A]
    x: A
    y: B

total(p: Pair[int]) -> int = p.x + p.y

println(total(Pair(1, 2)))
```

```output
3
```

The **bound comes first and the default last** (`[R: Show = Self]`), and either may be written
without the other. Four rules govern defaults:

- **Defaults are filled left to right**, each resolved under the arguments already fixed, so a default
  may name a parameter written **before** it; naming one written after it is a forward reference.
- **They form a suffix.** A parameter with no default may not follow one that has a default, because
  arguments are written in order and a use cannot omit an earlier one while supplying a later one.
- **Defaults are filled before instantiations are identified**, so `Pair[int]` and `Pair[int, int]`
  are one instantiation, not two with the same fields.
- **A default is exposed like a field.** A public declaration may not default to a type less visible
  than itself, or a caller who leaves the argument out would hold a value whose type they cannot
  name. A default also may not lead back to the declaration it belongs to, directly or through
  another declaration's default.

A **value parameter** may carry a default too. It stands for the argument a use would have written,
so the same four rules govern it: it fills the same gap, counts toward the same arity and sits in
the same suffix. A type default and a value default may share one list, and a value default may be a
constant expression over the value parameters written before it:

```sysl
struct Ring[T, const N: usize = 4]
    items: [N]T

struct Pad[const M: usize, const N: usize = M * 2]
    a: [M]int
    b: [N]int

val r: Ring[int] = Ring([1, 2, 3, 4])
val p: Pad[2] = Pad([1, 2], [3, 4, 5, 6])

println(r.items.len, p.b.len)
```

```output
4 4
```

`Ring[int]` is `Ring[int, 4]`, a single instantiation. The default has to fit the parameter's
declared type, exactly as a written argument does: `[const N: u8 = 300]` is refused with *"the
default for 'N' does not fit byte: 300"*.

**`Self` is the main use of a default.** In a trait's default it means the implementing type, exactly
as in a method's signature, so `impl Scale for P` means `impl Scale[P] for P`, and `[T: Scale]` asks
for `Scale[T]`. A struct and an enum have no implementing type, so `Self` in one of their defaults is
refused. A **trait object** has none either: an object does not know which type it holds, so a
default of `Self` has nothing to name, and the argument must be written out.

### A function's parameter may carry a default

A **function** and a **method** may give a parameter a default too, a type, a value or a count kind
alike. Their parameters are *solved* rather than written, so the default is the **last resort**: it
stands in only where nothing else settles the parameter. In order, the written list, the arguments,
the expected type and a binding's first use that fixes its type each win over it, the same way the
arguments win over the expected type:

```sysl
struct Vec2[T, count K = plain]
    xs: []const T

vec_of[T, count K = plain](xs: []const T) -> Vec2[T, K] = Vec2(xs)

plain_only[T](v: Vec2[T, plain]) -> string = "plain"
sync_only[T](v: Vec2[T, sync]) -> string = "sync"

val xs = [1, 2, 3]
val a = vec_of(xs[..])
val b = vec_of[int, sync](xs[..])
val c: Vec2[int, sync] = vec_of(xs[..])
val d = vec_of(xs[..])

println(plain_only(a), plain_only(vec_of[int](xs[..])), sync_only(b), sync_only(c), sync_only(d))
```

```output
plain plain sync sync sync
```

`a` is plain because nothing in its program says otherwise. `vec_of[int]` leaves out the defaulted
parameter as `Vec2[int]` does. `b` writes it, `c`'s annotation settles it, and `d` is fixed by its
first use, as `val n = 0` is fixed by the first use that gives it a type. A binding that no use fixes
keeps the default.

An argument wins even when it is a bare literal, which takes its own type before the default is
asked. A parameter that neither the arguments nor the result mention can still be settled by its
default:

```sysl
size_of[T = u16](x: T) -> usize = sizeof(T)
size[T = u16]() -> usize = sizeof(T)
ring[const N: usize = 4]() -> usize = N

println(size_of(1u8), size_of(1), size(), size[u64](), ring(), ring[9]())
```

```output
1 4 2 8 4 9
```

The four rules above hold as written for a type. Defaults form a suffix, a default may name only
the parameters written before it, and a method's default may also name its type's parameters and
`Self`. **A default is also held to its parameter's bounds where it is written**, because every
call that falls back on it would be refused for the same reason:

```sysl
trait Named
    name(self) -> string

named[T: Named = u16](x: int) -> int = x

println(named[u16](1))
```

```error
the default for 'T' is ushort, which does not implement 'Named' — function 'named' asks that of 'T'
```

### A construction takes a default last

**Building a struct or an enum's variant takes a parameter's default as the last resort too**, where
nothing else in the program says what the parameter is. The values come first, then the expected
type, then whatever else the body says: another argument of the same call, the other branch or
element beside it, an early `return`, a later use of the binding. The default never competes with
any of these:

```sysl
enum Arg[A = string]
    Short(name: char)
    Value(v: A)
    End

strings(x: Arg[string]) -> string = "string"
ints(x: Arg[int]) -> string = "int"

val a = Short('c')
val b: Arg[int] = Short('c')
val c = Short('c')
val d = [Short('c'), Value(1)]
val e = End

println(strings(a), ints(b), ints(c), ints(d[0]), strings(e))
```

```output
string int int int string
```

`a` and the bare `e` are left open by everything else, so they are `Arg[string]`. The annotation
settles `b`, the later use settles `c`, and the element beside it settles the first one of `d`. A
default does not choose between two enums or two overloads either: a name that is ambiguous without
it is still refused.

A default that names an earlier parameter takes what settled that one, and a parameter with no
default is refused where nothing settles it:

```sysl
enum Step[T, U = T]
    From(t: T)
    To(u: U)
    Stop(code: char)

val s = From(1)
val t = Stop('c')
```

```error
cannot infer the type argument 'T' of 'Stop' here — annotate the expected type
```

### An `impl` block takes none

**An `impl` block may not carry one.** Its parameters are fixed by the type it is for and nothing
else, so there is never a gap for a default to fill:

```sysl
struct Hold[count K]
    n: int

impl[count K = plain] Hold[K]
    get(self) -> int = self.n

println(Hold[plain](1).get())
```

```error
'K' is a count parameter of the 'impl' block 'Hold[K]', whose type parameters are solved from what it is given rather than written where it is used — so '= plain' has nothing to stand in for
```

## Converting through a parameter

A conversion is the one capability no bound provides, because a conversion is between concrete
scalar kinds rather than something a trait declares. **Both directions can be written, and both are
checked at each instantiation** rather than at the definition:

```sysl
low[T](x: T) -> u8 = u8(x)

make[T](b: u8) -> T = T(b)

var n: int = make(7)

println(low(65), n)
```

```output
65 7
```

`T(b)` is a conversion written with the parameter's name, resolved at each instantiation, so both
directions follow one rule. An instantiation at a **constrained subtype** or a **simple enum** uses
that type's own checked cast, since the scalar conversion has no meaning for either: `T(x)` at an
`Age` is `Age(x)`, including its trap. (A function's parameter bounded by `Integer` or `FixedPoint`
is never a constrained subtype: [it is solved to the base](#inference-is-bidirectional).)

**Construction is deliberately excluded.** A struct's positional constructor takes a field list
rather than a value, and a generic body should not fill in an unknown struct's fields by position
by accident:

```sysl
struct P
    v: int

make[T](b: u8) -> T = T(b)

var p: P = make(7)

println(p.v)
```

```error
cannot convert byte to P
```

`T(b)` stays a **conversion** at every instantiation, so at a struct it is refused exactly as `u8(x)`
is, naming the struct, rather than becoming a constructor. A container that needs to build a `T`
uses a bound that provides one.

**The parameter takes precedence over a declaration of the same name**, consistently: `var y: T`
inside a `[T]` body means the parameter, so `T(x)` on the next line means it too.

## Monomorphization

Each distinct set of type arguments produces its **own** specialized function or aggregate. `id`
called at `int` and at `real` emits two functions; a `Box[int]` and a `Box[string]` are two distinct
layouts. The IR carries exactly one definition per instantiation, not one per call.

This is why bounds can be checked once at the definition yet compile to direct, monomorphic code with
no dictionary passed at run time.

- **The cost is code size**, the standard monomorphization tradeoff, which C++ templates and Rust
  generics also make. It suits a systems language, where a direct, inlinable call matters, and
  [dynamic dispatch](/reference/traits/#the-two-dispatch-strategies) is available when a single copy
  is preferable.
- **Recursion is fine.** A recursive generic function recurses at a *fixed* instantiation, so it
  monomorphizes like any other.
- **A recursion that asks for itself at a new type at every level is refused.** Its instantiations
  would never end, whatever value stops it at run time, so one chain of calls may hold at most 64
  instantiations of one function at types that do not shrink (a recursion down a type the program
  wrote is bounded by it, and not counted), and an instantiation's name at most 32768 bytes, which a
  type that doubles at every level reaches first. The same holds of a [by-name
  parameter](/reference/types/#a-parameter-passed-by-name) forwarded as a new expression, each
  level's thunk being a new callable; forwarding the parameter itself is fine.
- **A struct or an enum that holds itself at a new type at every level is refused** by the same limits,
  counted over the types being laid out around it: `struct H[T]` with a field `p: *H[H[T]]`, two
  generics growing by turns, or a value parameter that counts up, `*F[N + 1]`. In a chain of more than
  512 types, 8 instantiations of one generic are the most rather than 64. It is refused behind a
  pointer too, though the field is one address: no function could follow it, because one that did would
  ask for itself at a new type at every level. A chain that ends is fine, such as a ring of values,
  `*F[(N + 1) % 8]`.
- **A function that only counts a value down is not growing**: `sum[N]` calling `sum[N - 1]` until a
  [constant `if`](#if-const--the-arm-each-instance-takes) stops it may go 1024 instantiations deep. A
  larger count is work for a loop, since each level is one more function to compile.

Why 64: a chain that ends does so within a few levels, one for each type parameter or for each value it
runs through. The compiler's own source reaches 1 level and the standard library's tests 3, so 64 is
far past what a program means to write, and small enough that a chain without an end is refused at once.
The refusal points at the call, or at the field, that makes the type grow:

```sysl
nest[T](n: int, x: T) -> int = if n == 0 then 0 else 1 + nest(n - 1, (x, x))

println(nest(3, 1))
```

```error
the call here asks for 'nest' at a new type at every level
```

### A nested function may be generic

A function declared inside a body takes type parameters, bounds and bare-arrow parameters exactly as
a top-level one does, and each call instantiates it the same way. Each instantiation is another
function over the environment its block shares, so each reads and writes the body's variables as any
nested function does.

```sysl
tally() -> int
    var total = 0

    noted[T: Display](x: T, n: int) -> string
        total += n
        s"$x"

    println(noted("a", 2), noted(true, 3), noted(1.5, 4))
    total

println(tally())
```

```output
a true 1.5
9
```

Two bodies may each declare a nested generic with the same name: an instantiation is identified by
the frame it belongs to as well as by its type arguments, so the two are never one function. A type
argument the call cannot settle is written out, `sized[u32]()`, and a bound is checked at the call:

```sysl
struct Point
    x: int

describe() -> string
    shown[T: Display](x: T) -> string = s"<$x>"

    shown(Point(1))
```

```error
'shown' requires its type parameter 'T' to implement 'Display', but Point does not
```

## Variance does not arise

sysl has no variance rules. Variance decides when `G[A]` may stand in for `G[B]`, which only matters
with a subtyping relation among concrete types, and sysl has none. There is no inheritance, and a
trait bound is a constraint rather than a supertype relation between values.

```sysl
trait Sensor
    unit(self) -> string

struct Thermometer
    channel: int

impl Sensor for Thermometer
    unit(self) -> string = "degC"

struct Box[T]
    v: T

label(b: Box[&Sensor]) -> string = b.v.unit()

var t = Box(Thermometer(2))

println(label(t))
```

```error
'b' of 'label' is Box[&Sensor], but Box[Thermometer] was given
```

`Box[Thermometer]` and `Box[&Sensor]` are unrelated types. This removes a whole category of design
difficulty found in languages with nominal subtyping: polymorphism over a set of types is expressed
by a bound or a trait object, never by a covariant container.

## A parameter may stand for a value

A type parameter stands for a **type**. A parameter written `const` stands for a **value**, which
lets one declaration cover every array length:

```sysl
total[const N: usize](xs: [N]int) -> int
    var t = 0
    for i in 0..<N do t = t + xs[i]
    t

var a = [1, 2, 3]
var b = [10, 20, 30, 40, 50]

println(total(a))
println(total(b))
```

```output
6
150
```

`N` is inferred from the argument exactly as a type parameter is: matching `[3]int` against `[N]int`
binds `N` to 3, the way matching `Box[int]` against `Box[T]` binds `T`. Inside the body `N` is an
ordinary `usize`: it can be used as a loop bound, computed with, and passed on.

`total` at `N = 3` and at `N = 5` are two functions, just as `id` at `int` and at `real` are two: the
value is part of what identifies the instantiation, so the length is a constant inside each copy.

### It is the same `const` as everywhere else

A constant is declared `const NAME: Type = expr`. A value parameter is that declaration with the
initializer left to the caller, so `[const N: usize]` is existing grammar in a new position.

The `const` marker is required. `[N: usize]` on its own has the same shape as a bounded type
parameter such as `[T: Ord]`, and only name resolution could tell them apart, by asking whether the
name after the colon is a trait or a type. A misspelled trait name that happened to name a type
would then silently change the kind of parameter.

### Written where a value goes, it has that place's type

A value parameter written bare as a type's value argument, or as an array's length, **is** that
argument, so it is declared with exactly the type the place declares: a `usize` for `Ring`'s `N`
below, and a `usize` for any array's length. There is no widening between the two, not even from
`int` to `usize`, since an `int` parameter would let the place be handed a value it cannot hold.
The rule is the same in an `impl` block's subject, whether it covers the whole type or picks some
instances of it, and in a generic function's signature:

```sysl
struct Ring[T, const N: usize]
    items: [N]T

impl[const N: int] Ring[bool, N]
    count(self) -> int = 0
```

```error
the value parameter 'N' is 'int', but it stands at 'N' of 'Ring', which is 'usize'
```

A constant or an expression in that place is a value of its own, and is checked by its value:
`Ring[int, 3]` and `Ring[int, L + 1]` over a `const L: int` both stand.

### Which values

**Integers, `bool`, `char`, `string`, and a simple enum's variants.** A value parameter puts a value
into a type's *identity*, so the compiler must decide when two values are the same and must encode
each into a mangled name. Each of these kinds supports both.

A **type** declares its value parameters the same way, and its arguments are written out rather than
inferred, because a type has no call to infer them from:

```sysl
struct Buf[const N: usize]
    data: [N]byte

struct Flag[const B: bool]
    v: int

var buf: Buf[4] = Buf([1, 2, 3, 4])
var on: Flag[true] = Flag(1)

println(buf.data.len, on.v)
```

```output
4 1
```

`Buf[2]` and `Buf[4]` are two types with two layouts, and neither is accepted where the other is
expected.

**An argument may be any constant expression** (a `const`, arithmetic over one, an `if` or `match`
over one, or a call evaluated at compile time), in a type and in a call alike
([declarations.md § Calls where a type is read](/reference/declarations/#calls-where-a-type-is-read)):

```sysl
struct Ring[const N: usize]
    data: [N]byte

double(n: usize) -> usize = n * 2

const Base: usize = 2

var r: Ring[double(Base) + 1] = Ring([0; 5])

println(r.data.len)
```

```output
5
```

An associated function's own parameters are written the same way, through the type:

```sysl
struct Sq
    n: u32

impl Sq
    scaled[U: Integer, const K: u32](x: U) -> U = x * U(K)

const Two: u32 = 2

println(Sq.scaled[i64, Two](5))
```

```output
10
```

An integer constant is read at the parameter's type wherever it is handed to the parameter itself,
and refused only where its value does not fit, so `const Base: int = 2` still makes `Ring[Base]` and
`Ring[Base + 1]`. Inside the expression the ordinary rules hold: a function's parameter takes what
any call to it takes, and an `int` is not converted to a `usize` implicitly. That argument is refused
at the part that does not read, as the same call would be anywhere else — where an
[untyped constant](/reference/modules/#untyped-and-typed-constants), `const Base = 2`, would be the
literal `2` and read as a `usize`:

```sysl
struct Ring[const N: usize]
    data: [N]byte

double(n: usize) -> usize = n * 2

const Base: int = 2

var r: Ring[double(Base) + 1] = Ring([0; 5])

println(r.data.len)
```

```error
'n' of 'double' is usize, but int was given
```

**An argument is of its parameter's type.** An integer of any width is read at an integer parameter,
and nothing else stands in for another kind: `true` is not `1`, `65` is not `'A'`, and `1` is not an
enum's second variant. An argument of another type is refused as a call's argument is, naming the
parameter:

```sysl
struct Flag[const B: bool]
    v: int

var on: Flag[1] = Flag(1)

println(on.v)
```

```error
'B' of 'Flag' is bool, but int was given
```

A **member** reads the parameter as an ordinary value of its declared type, and each length gets its
own body:

```sysl
struct Buf[const N: usize]
    used: usize

    room(self) -> usize = N - self.used

var a: Buf[8] = Buf(3)
var b: Buf[2] = Buf(1)

println(a.room())
println(b.room())
```

```output
5
1
```

A **simple enum**, one whose variants carry no payload, gives a parameter that takes one of its
variants. The parameter's declared type names the enum, so the variant is written bare, as it is
wherever an expected type names the enum; `Level.High` names the same value:

```sysl
enum Level
    Low
    High

struct Gauge[const L: Level = Low]
    reading: int

    alarm(self) -> bool = L == High

var quiet: Gauge = Gauge(3)
var loud: Gauge[High] = Gauge(9)
var same: Gauge[Level.High] = loud

println(quiet.alarm(), loud.alarm(), same.reading)
```

```output
false true 9
```

`Gauge[Low]` and `Gauge[High]` are two types, and the default makes a bare `Gauge` the first. A
variant of any other enum is not a value of this one, bare or qualified:

```sysl
enum Level
    Low
    High

enum Tide
    Low
    Slack

struct Gauge[const L: Level]
    reading: int

var g: Gauge[Slack] = Gauge(1)
println(g.reading)
```

```error
'Slack' is not a variant of Level
```

An enum whose variants carry values cannot be the type of a value parameter, since its value is more
than a tag, and neither can a float:

```sysl
enum Shape
    Dot
    Circle(r: int)

struct Holder[const S: Shape]
    n: int

println(1)
```

```error
'S' is a value parameter, and Shape cannot be the type of one
```

Floats are excluded because `NaN != NaN` under the ordinary comparison, which would make a type
unequal to itself.

### A string value parameter

**A `string` argument is compared by its content.** `tag["ab"]`, `tag["a" + "b"]` and `tag[AB]`
with `const AB = "ab"` are one instantiation, and `Box["x"]` and `Box["y"]` are two types. Any text
may be an argument: the empty string, a NUL, quotes, non-ASCII, any length. Inside the body the
parameter is a `string` constant. It folds wherever a constant string does: in a `const` function,
an `if const`, `.len`, a subscript, interpolation, and `compile_error`. A check over it therefore
runs at each instantiation, and only a call that gives a bad argument is refused:

```sysl
const checked(s: string) -> bool = s.len > 0 && s[0] == u8('x')

const AB = "a" + "b"

tag[const S: string]() -> string = S

shown[const S: string, T: Display](x: T) -> string
    if const !checked(S)
        compile_error(s"bad spec '$S'")
    s"$S:$x:${S.len}"

struct Box[const Name: string]
    v: int

    name(self) -> string = Name

println(tag["ab"](), tag["a" + "b"](), tag[AB]())
println(shown["x1", int](3), Box["n"](4).name())
```

```output
ab ab ab
x1:3:2 n
```

```sysl
const checked(s: string) -> bool = s.len > 0 && s[0] == u8('x')

shown[const S: string, T: Display](x: T) -> string
    if const !checked(S)
        compile_error(s"bad spec '$S'")
    s"$S:$x"

println(shown["y1", int](3))
```

```error
bad spec 'y1'
```

The argument must be a `string` constant: an integer, a `char` or a `bool` is refused as a mismatch
(`'S' of 'tag' is string, but int was given`), and a string read at run time is not a value argument
at all. A string parameter is not an integer either, so it is never an array length or an operand of
arithmetic. Like an integer parameter, it is inferred only from a type that carries it:
`name_of[const S: string](b: Box[S])` is called as `name_of(Box["q"](1))`. A string argument passed
as an ordinary parameter never fixes it. A type shows the argument quoted and escaped as source
writes it, `Box["z\"é"]`.

### What may be written with `N`

`N` may be used as an array's length, and a body may compute with it freely. A computed result may
not be carried into a **signature** — an array's length, a vector's lane count, or a type's value
argument:

```sysl
f[const N: usize](xs: [N]int) -> [N + 1]int = xs

println(1)
```

```error
the length 'N + 1' computes with the value parameter 'N'
```

```sysl
struct Buf[const N: usize]
    used: usize

grow[const N: usize](b: Buf[N]) -> Buf[N + 1] = Buf(b.used)

println(1)
```

```error
the value argument 'N + 1' computes with the value parameter 'N'
```

A signature's types are what a call is solved from, and solving `N` out of `Buf[N + 1]` is type-level
arithmetic, which sysl does not provide.

**Inside its own declaration a value parameter is a symbol.** `Buf[N]` and `Buf[M]` are two types
there, just as `Box[T]` and `Box[U]` are, and a struct's value argument computed in a field or a body
— `Buf[N + 1]` — is that computation over the symbols. Two such arguments are one type when they are
the same polynomial: `N + M` is `M + N`, `2 * N` is `N + N`, `N * (M + 1)` is `N * M + N`, and a
division by a constant that divides every coefficient is exact (`(2 * N + 4) / 2` is `N + 2`). A
comparison whose two sides differ by a constant is that constant's truth (`Flag[N + 1 > N]` is
`Flag[true]`), and a call to a `const` function is the same call however it is named (`double(N)`
and `util.double(N)`). Any other operation over a parameter (`N / 2` alone, `!B`, `N > M`) is
compared as written. A form too large to compare — over 64 terms, or of degree over 8 — is refused
where it is written:

```sysl
struct Buf[const N: usize]
    used: usize

deep[const N: usize]() -> usize
    val x: Buf[N * N * N * N * N * N * N * N * N] = Buf(1)
    x.used

println(1)
```

```error
the type argument 'N * N * N * N * N * N * N * N * N' is too large to compare (of degree over 8)
```

**A field's array length is such a computation too.** Nothing is solved from a field, so a type may
size one from its value parameters, `[B + 1]T`, and the length is compared by the same polynomial:
`[B + 1]T` and `[1 + B]T` are one type, as is the `a` of an `Arr[T, B + 1]` whose field is `a: [N]T`.
Each instantiation folds its own, and one whose length comes out below zero is refused. A local's
declared type inside a body is still held to the length that is the parameter alone.

```sysl
struct Node[K, const B: usize]
    keys: [B]K
    kids: [B + 1]usize

impl[K, const B: usize] Node[K, B]
    room(self) -> usize = self.keys.len + self.kids.len

var small: Node[int, 2]
var wide: Node[string, 16]

println(small.kids.len, wide.kids.len, wide.room())
```

```output
3 17 33
```

```sysl
struct Node[const B: usize]
    kids: [B + 1]int

impl[const B: usize] Node[B]
    short() -> Node[B] = Node([0; B])

println(1)
```

```error
'kids' of 'Node[B]' is [B + 1]int, but [B]int was given — the two differ by 1 for every B
```

So a body that yields what its signature does not name is wrong for every instantiation, and it is
refused at the declaration, whether or not anything calls it:

```sysl
struct Buf[const N: usize]
    used: usize

wrong[const N: usize](b: Buf[N]) -> Buf[N] = Buf[N + 1](b.used)

println(1)
```

```error
function 'wrong' should return Buf[N], but its body yields Buf[N + 1] — the two differ by 1 for every N
```

```sysl
struct Buf[const N: usize]
    used: usize

cast[const N: usize, const M: usize](b: Buf[N]) -> Buf[M] = b

println(1)
```

```error
function 'cast' should return Buf[M], but its body yields Buf[N] — 'N' and 'M' are different value parameters
```

Where what parts the two is an operation compared as written, the refusal names it — the two may be
one at every instantiation, but the form cannot show it:

```sysl
struct Buf[const N: usize]
    used: usize

half[const N: usize](b: Buf[N]) -> Buf[N] = Buf[N / 2 * 2](b.used)

println(1)
```

```error
function 'half' should return Buf[N], but its body yields Buf[N / 2 * 2] — '/' by 2 is compared as written, and 'N / 2 * 2' is not 'N' for every N
```

The same holds where a local's declared type, an argument or a field meets such a value, and a
parameter is never the constant one instantiation might choose: `-> Buf[3] = b` is refused with
*"'N' stands for every value an instantiation chooses, not only 3"*. Forms that agree are accepted,
and each instantiation computes its own:

```sysl
struct Buf[const N: usize]
    used: usize

    room(self) -> usize = N - self.used

struct Pair[const N: usize, const M: usize]
    inner: Buf[N + M]

join[const N: usize, const M: usize](b: Buf[N]) -> Pair[N, M] = Pair(Buf[M + N](b.used))

println(join[2, 3](Buf[2](1)).inner.room())
```

```output
4
```

**An array's length and a vector's lane count are symbols there too.** `[N]int` and `[M]int` are two
types inside the declaration, and neither is `[3]int`, so a result, a local's declared type, an
argument or a field that meets the wrong one is refused at the declaration, called or not:

```sysl
cast[const N: usize, const M: usize](xs: [N]int) -> [M]int = xs

println(1)
```

```error
function 'cast' should return [M]int, but its body yields [N]int — 'N' and 'M' are different value parameters
```

```sysl
f[const N: usize]() -> usize
    val ys: [N]int = [1, 2, 3]
    ys.len

println(1)
```

```error
cannot initialize 'ys': declared [N]int but the value is [3]int — 'N' stands for every value an instantiation chooses, not only 3
```

A vector's lane count is held the same way (`<N>f32` is not `<M>f32`, and a four-lane literal does
not fill `<N>f32`). What carries the length carries the symbol: a repeat `[x; N]` is an `[N]T`, a
lane-wise comparison of two `<W>f32` is a `<W>bool`, and a generic called with an `[N]T` solves its
own parameter to `N`, so its result is an `[N]T` again:

```sysl
same[const M: usize](xs: [M]int) -> [M]int = xs

fill[const N: usize](x: int) -> [N]int = same([x; N])

println(fill[3](7)[2])
```

```output
7
```

A length the reading cannot follow — one a `shuffle` or a `lookup` makes, or a written `[0]T` —
stays a number there, and each instantiation answers for it.

**A type parameter held in a type is a symbol in the same way.** A `Box[T]` where a `Box[U]` was
declared is refused at the declaration, in every position above, and a call at `[int, int]` — where
the two happen to be one type — does not make the body right:

```sysl
struct Box[T]
    v: T

cast[T, U](b: Box[T]) -> Box[U] = b

println(cast[int, int](Box(1)).v)
```

```error
function 'cast' should return Box[U], but its body yields Box[T] — 'T' and 'U' are different type parameters
```

A **bare** `T` where `U` was asked for is left to each instantiation, because one may convert the
other: `widen[T: Integer, U: Integer](x: T) -> U = x` widens at `[u8, int]` and is refused at
`[int, u8]`. Nothing converts a `Box[u8]`, an `Option[u8]`, a `[2]u8` or a `&u8` into its `int`
twin, which is why under a type the two must be one. A parameter against a concrete type
(`-> Box[int] = b`) and an associated type a bound fixes (`S::Error` with `S: Source[Error = E]`)
are also answered by the instantiations, which know what they are.

Writing a **type** parameter where a length belongs is refused for the opposite reason, since a
length is a value:

```sysl
f[T](xs: [T]int) -> usize = 0

println(1)
```

```error
'T' is a type parameter, and an array's length is a value rather than a type
```

### What it is for: a fixed array renders

`impl[const N: usize, T: Display] Display for [N]T` is one block covering every array, which is why
`println` shows one:

```sysl
var a = [1, 2, 3]
var b = ["x", "y"]

println(a)
println(b)
```

```output
[1, 2, 3]
[x, y]
```

Value parameters are what let a library implement a trait for arrays of every length: `[2]T` and
`[3]T` are different types, and `[N]T` is generic over the difference.

An array has two shapes an `impl` may match, the length written out and the length as a parameter,
and the written-out one is more specific, so it is found first. A block for `[2]T` takes precedence
over a block for `[N]T` on arrays of two, the same "written out before a parameter" ordering that
`override` uses.

A block may instead keep the **element** written out and leave the length as its one parameter:
`impl[const N: usize] Checksum for [N]u8` covers every array of `u8`, whatever its length, and `N`
is a value in its body as anywhere else:

```sysl
trait Checksum
    checksum(self) -> int

impl[const N: usize] Checksum for [N]u8
    checksum(self) -> int
        var total = 0

        for b in self
            total += int(b)

        total * int(N)

sum_of[T: Checksum](v: T) -> int = v.checksum()

val header: [4]u8 = [1, 2, 3, 4]
val empty: [0]u8 = []

println(header.checksum(), sum_of(header), empty.checksum())
```

```output
40 40 0
```

So an array has three shapes, found most specific first after the array written out in full:
every array of one length, `[2]T`; every array of one element, `[N]u8`; and every array, `[N]T`.
The first two each drop one argument, and a `[2]u8` is covered by both with neither more specific
than the other, so **one trait may have blocks of one kind or the other, not both**:

```sysl
trait Tag
    tag(self) -> string

impl[T] Tag for [2]T
    tag(self) -> string = "pair"

impl[const N: usize] Tag for [N]u8
    tag(self) -> string = "bytes"
```

```error
'[2]T' and '[N]u8' would both implement 'Tag' for '[2]u8', with neither more specific than the other — a trait's blocks over arrays may fix the length or fix the element type, not some of each
```

An array written out in full beside either of those two shapes is an overlap, and the written-out
block says `override`, as for [any other shape](/reference/traits/#a-shape-is-covered-the-same-way).
An element mentioning another of the block's parameters is the every-array shape, where the element
must be a parameter of its own.

A vector's lane count is a value parameter on the same terms, so `impl[const N: usize] LaneMath for
<N>f32` is one block covering every vector of `f32`, and `<N>T` every vector. A vector keeps its
*lane* written out where an array keeps its length: `<N>f32` is found before `<N>T`, and `<4>T` is
not a shape at all. [Vectors](/reference/vectors/#a-trait-for-every-width) has the rules.

### A member declares its own

A method's parameter list is its own, exactly as a function's is, so it may take a value parameter
the *type's* parameters know nothing about. The type's parameters are fixed by the receiver; the
member's are solved at the call:

```sysl
struct Sum
    seen: usize

    take[const N: usize](*self, xs: [N]int) -> usize
        self.seen = self.seen + N
        N
end Sum

var s = Sum(0)

println(s.take([1, 2, 3]))
println(s.take([4, 5]))
println(s.seen)
```

```output
3
2
5
```

Both calls reach one written method and neither passes a length, because `N` is read from the
argument as it is for a free function.

### A trait declares one too

A trait's parameter list is like a struct's, so it may take a value. The members read it in their
signatures and default bodies, and an `impl` fixes it, the way `impl Mul[int]` fixes a type:

```sysl
trait Bytes[const N: usize]
    bytes(self) -> [N]u8
    size(self) -> usize = N

struct W
    x: u8

impl Bytes[4] for W
    bytes(self) -> [4]u8 = [self.x, 0, 0, 0]

val w = W(7)

println(w.size())
println(w.bytes()[0])
println(w.bytes().len)
```

```output
4
7
4
```

A bound names it at a value, `f[T: Bytes[4]]`, and so does a trait object, `&Bytes[4]`. Two values
give two implementations, exactly as two type arguments do, so one type may implement `Bytes[2]` and
`Bytes[4]` side by side. A generic block may abstract over the value too:
`impl[const M: usize] Bytes[M] for Bits[M]`.

A default follows the struct rules ([§ A parameter may carry a default](#a-parameter-may-carry-a-default)):
a block or an object that leaves the argument out takes it.

```sysl
trait Hash[const N: usize = 32]
    digest_len(self) -> usize = N

struct Sha
    x: int

impl Hash for Sha

val o: &Hash = Sha(0)

println(o.digest_len())
```

```output
32
```

A value is checked against the parameter's type wherever it is written, the default included:

```sysl
trait Small[const N: u8]
    n(self) -> u8 = N

struct S
    x: int

impl Small[300] for S
```

```error
this argument does not fit byte: 300
```

### A parameter fixed by its argument

A function's ordinary parameter may be marked `const`. It is passed in the call like any other
argument, in its place or by name, but it is a value parameter: the argument must be a constant,
and each value makes its own instantiation, exactly as `[const N: usize]` does.

```sysl
enum Barrier
    sy
    ish

fence(const o: Barrier) -> string = s"dmb $o"

scaled(x: int, const k: int = 2) -> int = x * k

const twice = 2 * 3

println(scaled(4, 5), scaled(4), scaled(4, k = 10), scaled(1, twice + 1))
println(fence(ish), fence(Barrier.sy))
```

```output
20 8 40 7
dmb Barrier.ish dmb Barrier.sy
```

`scaled(4, 5)` and `scaled(4, k = 10)` call two functions, `scaled` at `k = 5` and at `k = 10`. A
`const` parameter takes the kinds of value a bracketed one takes ([§ Which values](#which-values)),
and a default the way any parameter does: `scaled(4)` is `scaled` at `k = 2`. A bare variant is read
against the parameter's enum, as `fence(ish)` shows.

The declaration is `[const k: int]` written where the reader wants the argument, so the order of the
call is the order of the parameters. `show` and `sysl doc` print it as it was written:
`scaled(x: int, const k: int = 2) -> int`.

Inside the body the parameter is a constant, so it may stand wherever one is required: an array
length, an `if const`.

```sysl
sized(const n: usize) -> usize
    val a: [n]int = [0; n]
    a.len

shown(const verbose: bool, x: int) -> string
    if const verbose then s"x is $x" else s"$x"

println(sized(4), shown(true, 3), shown(false, 3))
```

```output
4 x is 3 3
```

An argument that is not a constant is refused, since there is no value to instantiate at:

```sysl
scaled(x: int, const k: int = 2) -> int = x * k

var n = 2
println(scaled(4, n))
```

```error
'k' of 'scaled' is a 'const' parameter, so its argument must be a constant — a literal, a 'const', or an expression over them
```

One with no default that the call leaves out is a missing argument, counted against the parameters
as they were written:

```sysl
scaled(x: int, const k: int) -> int = x * k

println(scaled(4))
```

```error
function 'scaled' takes 2 arguments, but 1 argument was given
```

A check in the body may point at the argument: `at = k` in a `compile_error` or a
`compile_warning` names a `const` parameter as it names any other, and the message lands on what the
caller wrote there, through every function that hands the parameter on. The length of a `string` one
is a constant too.

```sysl
field(const name: string, const v: u64) -> u64
    if const name.len == 0 || v > 15
        compile_error(s"'$name' holds four bits", at = v)
    v

println(field("daif", 99))
```

```error
'daif' holds four bits
```

The `const` parameters become the leading value arguments of one instantiation, in the order they
were written. One left to its default ahead of one that is given would leave a hole in that list, so
it is refused:

```sysl
clamp(x: int, const lo: int = 0, const hi: int = 10) -> int = x

println(clamp(3, hi = 5))
```

```error
'lo' of 'clamp' is a 'const' parameter left to its default before 'hi', which is given — give it too
```

In an overload set a `const` parameter counts toward the arguments a declaration can take. Where
only that declaration takes as many arguments as the call passes, its own refusal is the call's
error. Where the call fits none and several take that many, the list of declarations shows each as
written, `pick(x: int, const k: int)` included.

## A parameter may stand for a list of types

A type parameter stands for one type and a `const` parameter for one value. A parameter written `..`
stands for a **list of types**, a *pack*, which lets one declaration cover every tuple:

```sysl
joined[..A: Display](t: (..A)) -> string
    var s = ""

    for const i in 0..<A.len
        if i > 0 then s = s + "-"

        s = s + t.i.to_string()

    s

println(joined((1, 2)))
println(joined((1, "two", true, 4.5)))
```

```output
1-2
1-two-true-4.5
```

The example uses three constructs.

**`..A` declares the pack**, and `(..A)` is its tuple, the way to *write* a pack wherever it is
declared. It matches a tuple of any arity, and the arity is inferred from the argument exactly as an
array's length is: a `(int, string, bool)` matched against `(..A)` binds `A` to those three types.
The one other place a pack is written is a parameter that collects the rest of the call, `xs: ..A`,
which takes the arguments themselves rather than a tuple of them ([below](#a-pack-may-collect-the-rest-of-a-call)).

**The bound applies to every member.** `[..A: Display]` says every type in `A` implements `Display`;
it is the ordinary `[T: Display]` read over a list, and a pack needs no other bound syntax. Because
the bound is known before any body is compiled, a tuple holding something that cannot be displayed
is refused where it is written:

```sysl
struct Point
    x: int
    y: int

joined[..A: Display](t: (..A)) -> string = t.0.to_string()

println(joined((1, Point(2, 3))))
```

```error
Display
```

**`for const` is unrolled.** Its range must be known at compile time (`A.len` is the number of types
in the pack), and the body is repeated once per value, with `i` substituted as a compile-time
`usize`. Each copy is type-checked **separately**. The parts of a tuple have different types, so
`t.i` is a different selection in each copy, and one written line covers all of them.

`t.i` at a compile-time `i` is the same selection as `t.0`, with the position given as a constant
rather than a literal. It reaches the parts of a tuple and nothing else: a struct's fields have
names, and a number does not address one.

### A `for const` over a type's own make-up

**The subject may also be a descriptor list**: `for const f in T::Fields` unrolls once per field of a
struct, tuple or union, and `for const c in T::Variants` once per variant of an enum. `f` and `c` are
compile-time descriptors, `v.(f)` is that field of a value in each copy, `f::Type` its type, and
`c::Fields` the payload's own list, which a nested `for const` walks. Each copy is checked separately,
as a tuple's `t.i` is, so one body serves fields of every type. The descriptors, and a derivation
written with them, are on [reflection](/reference/reflection/).

**A walk of a type's own parts unrolls once per part**, with no limit: the type's declaration bounds
it, visibly, and a derivation over a hundred-variant enum emits what a hundred hand-written arms
would. The limit described below applies only to a range.

### What a `for const` will not do

A range computed at run time cannot be unrolled; the ordinary `for` walks one:

```sysl
f(n: usize)
    for const i in 0..<n
        println(i)

f(3)
```

```error
must be known at compile time
```

A range is unrolled to at most 65 copies (its two ends at most 64 apart). `for const i in
0..<100000` would be one line producing a hundred thousand copies of its body, with nothing in the
source to show it. A loop that long belongs in a run-time `for`, which costs one copy however far it
counts:

```sysl
f()
    for const i in 0..<100
        println(i)

f()
```

```error
a 'for const' over 100 values would emit that many copies of its body, and 64 is the most one is unrolled to
```

`break` and `continue` are refused as well. There is no loop at run time for either to act on: the
copies are straight-line code inside whatever encloses the `for const`, so a `break` would silently
leave *that* enclosing loop. A loop written inside the body is an ordinary loop and breaks out of
itself as usual.

`return` works, and `Eq` and `Ord` on a tuple are written with it: an unrolled copy is straight-line
code in the enclosing function, so a `return` in one is an ordinary return.

### `if const` — the arm each instance takes

**`if const cond` picks an arm at compile time, and only that arm is compiled.** The condition is a
constant: a value parameter, a `const`, a call that can be evaluated at compile time, or folded
arithmetic over them. Each instance of a generic and each copy of a `for const` decides it again, so
one body can hold an arm that makes sense only for some of them:

```sysl
describe[const N: usize]() -> string
    if const N > 64
        "big"
    elif const N == 0
        "empty"
    else
        "small"

pick[T](x: T) -> int
    if const sizeof(T) == 1
        x.nothing_here()
    else
        7

println(describe[100](), describe[0](), describe[3](), pick(5))
```

```output
big empty small 7
```

`pick(5)` compiles: `x.nothing_here()` is never type-checked for an `int`, because its arm is not the
one `int` takes. An ordinary `if` would check both arms for every instance.

**A `const` member reached through a type parameter is a constant too**, so a generic body can ask
the type it was given a question and keep the arm that answers it; the arm not taken is not checked
for that type:

```sysl
trait Format
    keyed() -> bool

struct Json
end Json

struct Compact
end Compact

impl Format for Json
    const keyed() -> bool = true

impl Format for Compact
    const keyed() -> bool = false

shape[F: Format](x: int) -> string
    if const F.keyed()
        "keys"
    else
        x.nothing_here()

println(shape[Json](1))
```

```output
keys
```

**A module `val` whose initializer folds is a constant here too**, read as the value laid down for
it — its `.len`, an element at a constant index, a field — so an arm can follow a table or an
[`embed_dir`](/reference/arrays/) list. A `val` filled while the program runs is refused by name, as
in [`@assert`](/reference/attributes/):

```sysl
static val WIDTHS = [8, 16, 32]

widest[T]() -> string
    if const sizeof(T) * 8 <= WIDTHS[WIDTHS.len - 1]
        "fits"
    else
        "too wide"

println(widest[u16](), widest[u64]())
```

```output
fits too wide
```

**A chain is decided entirely at compile time.** Every `elif` after an `if const` is an `elif const`,
and a plain `else` covers the rest; a run-time test goes in a plain `if` inside that `else`. A
condition not known at compile time is refused:

```sysl
main()
    var n = 3
    if const n > 2
        println("x")
```

```error
an 'if const' is decided while compiling, so its condition has to be known then
```

A generic body is also checked once before any instance, for what does not depend on its parameters.
That check reads no arm of an `if const` but one: the first arm of **`if const N == c`**, a value
parameter against a constant (either way about), is read there with `N` as `c`, since only the
instance at `c` takes it. So `[]` and `Buf[0]` are the `[N]int` and `Buf[N]` asked for under
`N == 0`:

```sysl
struct Buf[const N: usize]
    used: usize

zeros[const N: usize]() -> [N]int = if const N == 0 then [] else [0; N]

empty[const N: usize]() -> Buf[N] = if const N == 0 then Buf[0](0) else Buf[N](1)

println(zeros[0]().len, zeros[3]().len, empty[0]().used, empty[4]().used)
```

```output
0 3 0 1
```

and what that arm yields is held to it there, called or not:

```sysl
struct Buf[const N: usize]
    used: usize

one[const N: usize]() -> Buf[N] = if const N == 1 then Buf[2](0) else Buf[N](1)

println(1)
```

```error
the first arm of this 'if const' yields Buf[2], but Buf[N] is expected — the arm is taken only where N is 1, and there they are Buf[1] and Buf[2]
```

Any other condition, the `else`, and an `elif const` are left to the instances, each reading the
arm it takes. A
[`const` function](/reference/declarations/)'s promise is held the same way: the arm an instance
takes is refused there if it cannot run while compiling, and an arm no instance takes may hold
anything.

### Every constant position reads the same expressions

**What a `const` function's body can compute, every place a constant is read accepts**: a value
argument, an `if const`, a `const` and an array's length. That includes an enum's variant and a
comparison of two, `T::Make(c, p)` in a `for const` copy, and a field of a struct literal, so a
table of handlers can be built from a walk over an enum's variants:

```sysl
enum Op
    Add
    Sub

apply[const o: Op](x: int) -> int = if const o == Op.Add then x + 1 else x - 1

for const c in Op::Variants
    println(c.name, apply[Op::Make(c, ())](10))

const Differ = Op.Add != Op.Sub

var lanes: [if Op.Add == Op.Sub then 2 else 3]int = [1, 2, 3]

println(Differ, lanes.len)
```

```output
Add 11
Sub 9
true 3
```

**A simple enum's variant converted to an integer is its discriminant**, at the conversion's type, in
every one of those positions and in a declaration's own — a field's length, an `@assert` beside it.
It converts exactly as it does in a `const` body, so an explicit discriminant comes out as written:

```sysl
enum Op: u8
    Nop
    Load = 4
    Store

struct Slots
    regs: [u8(Op.Store) - 1]int

@assert(u8(Op.Load) == 4)

opcode[const K: u8]() -> u8 = K

const Next = u8(Op.Store) + 1

if const u8(Op.Load) > u8(Op.Nop)
    println(opcode[u8(Op.Store)](), Next, Slots([0, 0, 0, 0]).regs.len)
```

```output
5 6 4
```

**A condition that does not type is refused for that**, not as a test made while the program runs. A
`for const` variable over a range is a `usize`, and a function's parameter takes what any call to it
takes, so a `uint` parameter wants it converted, `fast(uint(k))`, as it would anywhere else. (A value
parameter is the one place an integer of any width is read at its declared type, fit-checked by its
value: `H[k]` over a `const N: uint` is accepted.)

```sysl
const fast(x: uint) -> bool = x > 1

for const k in 0..<3
    if const fast(k)
        println(k)
```

```error
'x' of 'fast' is uint, but usize was given
```

### What it is for: the catalog covers every tuple

`impl[..A: Display] Display for (..A)` is one block covering every tuple, and `Eq`, `Ord` and `Hash`
are one block each. Packs are what let the library implement a trait for tuples of every arity: a
pair and a triple are different types, and `(..A)` is generic over the difference.

A tuple has three shapes an `impl` may match, and they are found most specific first: the tuple
written out in full, then one arity, then every arity.

```sysl
trait Tag
    tag(self) -> string

impl[..A: Display] Tag for (..A)
    tag(self) -> string = "any"

impl[A: Display, B: Display] Tag for (A, B)
    tag(self) -> string = "pair"

override impl Tag for (int, int)
    tag(self) -> string = "two ints"

println((1, 2).tag(), (1, "x").tag(), (1, 2, 3).tag())
```

```output
two ints pair any
```

This is the same "written out before a parameter" ordering an array's two shapes have, with one more
level. The `override` is a separate rule: coherence says where a block may be written, and
`override` says which of two valid blocks answers. A block for a tuple **written out in full** is the
specific one, so it carries the `override`.

### A member declares one too, and a trait's member as well

A pack may appear in a method's own parameter list on the same terms as a value parameter, for the
same reason: the list belongs to the member:

```sysl
struct Row
    n: usize

    take[..A: Display](*self, t: (..A))
        for const i in 0..<A.len
            self.n = self.n + t.i.to_string().len
end Row

var r = Row(0)

r.take((1, "abc", true))
println(r.n)
```

```output
8
```

A **trait's** member takes one too: a member may declare parameters of its own of any kind, and a
pack is one more kind. The cost falls on the trait **object**, not the declaration: a member with
parameters of its own is not a function until a call names them, so no slot of a `&Trait`'s table
can point at it.

The `impl` writes the same list, matched by position so the names need not agree, and the types are
named at the call, whether that call is on the type or through a bound:

```sysl
trait Take
    take[..A: Display](self, t: (..A)) -> usize

struct Row
    n: usize

impl Take for Row
    take[..A: Display](self, t: (..A)) -> usize
        var total = self.n

        for const i in 0..<A.len
            total = total + t.i.to_string().len

        total

through[S: Take](s: S) -> usize = s.take((1, "abc", true))

println(Row(0).take((1, "abc", true)))
println(through(Row(2)))
```

```output
8
10
```

**Such a member has no table slot.** This is a rule about erasure, not about packs: no slot can hold
a function that does not exist until a call names its types. The trait still has an object type, and
the object still dispatches every other member; only reaching *that* member through it is refused
([traits](/reference/traits/#object-safety)).

```sysl
trait Take
    tag(self) -> usize
    take[..A: Display](self, t: (..A)) -> usize

struct P
    n: usize

impl Take for P
    tag(self) -> usize = self.n
    take[..A: Display](self, t: (..A)) -> usize = self.n

val o: &Take = P(5)

println(o.tag())
println(o.take((1, "ab")))
```

```error
'take' of 'Take' declares type parameters of its own, so it is not a function until a call names them
```

A `struct`, an `enum` and a `trait` may not take a pack, for a different reason: their parameters
**are** their shape, and there is nothing to spread a list over. A member has no shape of its own, so
that reason does not apply to it.

### A written list spreads over a pack

A pack is usually read off the tuple it is handed, but a declaration whose pack appears in no
parameter has nothing to read it off, and a written list names it. **The pack takes every argument
the other parameters leave**: those before it take the leading ones and those after it the trailing
ones, one type each, and the pack the run between.

```sysl
struct Pos
    x: int
    y: int

count[..A]() -> usize = A.len
last[T, ..A](x: T) -> usize = A.len

println(count[int, bool](), count[Pos](), count[(Pos, Pos)](), last[string, int, int]("s"))
```

```output
2 1 1 2
```

**One type named for a pack is a pack of that one type**, never its parts: `count[Pos]` counts one,
and a tuple named in the list is one type of the pack like any other. A pack bound to one type is a
[tuple of one part](/reference/types/#a-tuple-of-one-part), `(Pos,)`, wherever `(..A)` is written.
The same list is written at a member, through a bound, and at an address (`&count[int, bool]`), and
the argument a pack's tuple parameter is handed is checked against the types the list named.

**A list that stops before the pack is a prefix**, as in C++: it settles the parameters it names,
and the call's arguments fill the pack and whatever follows it. So `tup[int]` below names only `T`,
and the tuple it is handed says what `A` is:

```sysl
tup[T, ..A](x: T, t: (..A)) -> usize = A.len
pair[T, U, ..A](x: T, y: U) -> usize = A.len

println(tup[int](1, (2, "x")), pair[string]("s", 1))
```

```output
2 0
```

A pack stands for **any number of types, none included**, and the **empty pack's tuple is `()`**,
since there is no tuple of no parts and `unit` fills that role. The pack is empty only when nothing
could fill it: a list that stops before a pack no parameter mentions leaves it empty, and `()` handed
to a `(..A)` binds it the same way:

```sysl
last[T, ..A](x: T) -> usize = A.len
count[..A](t: (..A)) -> usize = A.len

println(last[string]("s"), count(()), count((1,)))
```

```output
0 0 1
```

What the list names, the arguments are checked against, and a single parameter that neither the list
nor the arguments settle is still asked for:

```sysl
tail[T, ..A: Display](x: T, xs: ..A) -> usize = A.len

println(tail[string](1, 2))
```

```error
'x' of 'tail' is string, but int was given
```

An address (`&last[string]`) has no arguments, so there the list is all there is: a list stopping
before the pack takes the empty one, and every single parameter must be written.

`unit` is not a tuple for any other purpose: the implementations every tuple has are over `(..A)`
with at least one part, and `()` keeps its own.

A declaration with **two** packs has no written list, since nothing in one says where the first pack
ends; its arguments settle both:

```sysl
two[..A, ..B](a: (..A), b: (..B)) -> usize = A.len + B.len

println(two[int, int, int]((1, 2), (3,)))
```

```error
'two' takes two type packs, '..A' and '..B', so a written list cannot say where one ends and the next begins — let the arguments settle them
```

### A pack may collect the rest of a call

**`xs: ..A` takes a call's trailing arguments as the pack**, one type per argument, and the body sees
`xs` as `(..A)`. It is the [rest parameter](/reference/declarations/#a-parameter-may-collect-the-rest-of-the-call)
`xs: ...T` with the pack's two dots in place of the slice's three: `...T` takes any number of one type
into a `[]const T`, and `..A` any number of any types into a tuple, monomorphised per list. It is what
lets a function be called the way `println` is — `println` is one:

```sysl
line[..A: Display](sep: string, xs: ..A) -> string
    var s = ""

    for const i in 0..<A.len
        if i > 0 then s = s + sep

        s = s + xs.i.to_string()

    s

shout[..A: Display](xs: ..A) -> string = line("! ", xs...) + "!"

println(line(", ", 1, "two", 3.5), shout("a", 'b'), shout())
```

```output
1, two, 3.5 a! b! !
```

A call that writes nothing for it binds the empty pack, and `xs...` forwards a tail, empty or not, to
another. The bound is asked of every argument at the call, an overload of exact arity beside it wins
the call it fits, and a method and a trait member may each take one.

### A callable may be bounded over a pack

**`[F: Fn(..A) -> R]` is met by a callable of any arity**: a closure, a named function, a `&Fn`
object, or a type with its own `impl FnN`. It binds `A` to the callable's parameter types and `R` to
what it yields, and in the body `f(xs...)` spreads the pack over the parameters. Each instantiation
calls the callable of its own arity directly, with nothing allocated and nothing boxed. The arguments
settle the pack, so a call that hands `f` something it does not take is refused where it is made.
That one shape lets a function forward a call it knows nothing about:

```sysl
call_with[F: Fn(..A) -> R, ..A, R](f: F, xs: ..A) -> R = f(xs...)

sum3(a: int, b: int, c: int) -> int = a + b + c

println(call_with(() -> 42), call_with((n: int) -> n > 0, 5), call_with(sum3, 1, 2, 3))
```

```output
42 true 6
```

The pack is the callable's **whole** parameter list. A pack beside other parameters names no one call
trait, so it is refused where it is written:

```sysl
first[F: Fn(int, ..A) -> R, ..A, R](f: F, xs: ..A) -> R = f(1, xs...)
```

```error
'Fn(..A)' takes the pack as its whole parameter list — a pack beside other parameters names no one call trait
```

A callable may take [any number of parameters](/reference/types/#function-types). A type may
implement the call traits of several arities, whose `call`s are [one overload
set](/reference/traits/). A fixed-arity bound reads such a type at its own arity, and the family
bound at the arity its other arguments settle:

```sysl
call_with[F: Fn(..A) -> R, ..A, R](f: F, xs: ..A) -> R = f(xs...)

struct Both
    k: int

impl Fn1[int, int] for Both
    call(self, a: int) -> int = a + self.k

impl Fn2[int, int, int] for Both
    call(self, a: int, b: int) -> int = a * b + self.k

println(call_with(Both(100), 7), call_with(Both(100), 7, 8))
```

```output
107 156
```

With nothing in the call to settle which arity is meant, the call is refused, naming the arities:

```sysl
struct Both
    k: int

impl Fn1[int, int] for Both
    call(self, a: int) -> int = a + self.k

impl Fn2[int, int, int] for Both
    call(self, a: int, b: int) -> int = a * b + self.k

arity_of[F: Fn(..A) -> R, ..A, R](f: F) -> int = 0

println(arity_of(Both(1)))
```

```error
'Both' is callable with 1 and 2 arguments, and 'arity_of' asks for 'F: Fn(..A) -> R' with nothing in the call to settle which
```

A value with no call at all is told so, at either kind of bound:

```sysl
struct Plain
    k: int

apply[F: Fn(int) -> R, R](f: F, x: int) -> R = f(x)

println(apply(Plain(1), 5))
```

```error
'Plain' is not callable, but 'apply' asks for 'F: Fn(int) -> R' — it implements no call trait
```

The same bound may be an `impl`'s subject: `impl[..A, R, F: Fn(..A) -> R] Tr for F` gives every
callable a trait, reading `A` and `R` off each one
([traits](/reference/traits/#a-block-over-every-callable)).

```sysl
trait Arity
    arity(self) -> string

impl[R, F: Fn(int) -> R] Arity for F
    arity(self) -> string = "one"

impl[R, F: Fn(int, int) -> R] Arity for F
    arity(self) -> string = "two"

println(((x: int) -> x).arity())
println(((x: int, y: int) -> x + y).arity())
```

```output
one
two
```

A pack is still a compile-time list of *types*: C's ellipsis is a run-time walk over untyped storage
([ffi](/reference/ffi/)), and the two are unrelated. And there is no general pack **expansion**: a
tuple is spread only into a pack tail or over a callable's parameters, where its width must be the
callable's arity, never over a function's ordinary parameters, and `(..A, int)` cannot append to one.
The unrolled loop takes the place of expansion, in the one direction the catalog needs.

## A parameter may stand for a kind of count

**`[count K]` declares a parameter that stands for how a reference is counted**: ordinary, as a
[`&T`](/reference/memory/#t--counted-references) is, or atomic, as a
[`&sync T`](/reference/memory/#sync-t-t-and-t) is. The two are distinct types and a field names one of
them, so without it a tree node that serves both a one-thread collection and a shared one is written
twice. `count` is a marker, as `const` and `..` are: `K` is neither a type nor a value, and takes no
bound.

```sysl
struct Node[T, count K]
    item: T
    kids: [2]Option[&K Node[T, K]]

depth[T, count K](n: &K Node[T, K]) -> int = n.kids[0] match
    Some(k) -> 1 + depth(k)
    None    -> 1

val a: &Node[int, plain] = Node(1, [None, None])
val b: &sync Node[int, sync] = Node(2, [None, None])
val c: &sync Node[int, sync] = Node(3, [Some(b), None])

println(depth(a), depth(c), depth[int, sync](b))
```

```output
1 2 1
```

- **The reference is `&K T`**, written wherever `&sync T` may be: a field, a parameter, a result, a
  local's annotation, a type argument, and a receiver, **`&K self`**. `K` is written in three places
  only: after `&`, as the argument of another declaration's count parameter (`Node[T, K]`), and in a
  default.
- **The two arguments are `plain` and `sync`**, read as those words only where a count is expected.
  At `plain`, `&K T` *is* `&T`, and at `sync` it *is* `&sync T`: the same type, not a third kind.
  `Node[int, plain]` and `Node[int, sync]` are two types, each lowered as the declaration written out
  by hand with that reference would be.
- **A call infers it** as it infers a type: a `&sync X` argument at a `&K Y` parameter settles
  `K = sync`, a `&X` settles `plain`, and a member written `[count K](&K self)` reads it off its
  receiver. A construction with nothing expected of it cannot settle `K` and is refused, as one that
  cannot settle `T` is.
- **A struct, an enum, an alias, a function, an `impl`, a member and a nested function may declare
  one.** A trait may not, yet; a generic type implements an ordinary trait once for both kinds
  (`impl[T, count K] Show for Node[T, K]`), and a trait's *member* may declare one, as it may declare
  any parameter of its own.
- **A default is written, never implied**: `struct PVec[T, count K = plain]` makes `PVec[int]` the
  one-thread kind, and a default may hand on a count written before it (`[count K, count J = K]`). A
  function's or a method's default (`vec_of[T, count K = plain](…)`) is its last resort, used only where
  nothing in the call or its binding settles the kind ([§ A function's parameter may carry a
  default](#a-functions-parameter-may-carry-a-default)); an `impl` block's takes none.
- **`count`, `plain` and `sync` remain ordinary names** everywhere else. A count parameter sits
  beside type and `const` parameters in any order.

### A body generic in `K` does what both kinds allow

**A `&K T` is checked once, where the generic is written, as the intersection of the two kinds**:
read-only as a `&sync T` is, and bound to its domain as a `&T` is.

| through a `&K T`, in a body generic in `K` | |
|---|---|
| read a field, index, compare, hold in an `Option`, copy, store, return | yes |
| construct one: a position expecting `&K T` allocates with the instance's kind | yes |
| call a `self` member, or a `&K self` member of the same `K` | yes |
| `is_unique()`, `into_raw()` | yes, each instance its own |
| call a `&self` or a `&sync self` member | refused: each is one kind's |
| pass it as a `&T`, a `&sync T`, or another parameter's `&J T` | refused: distinct types |
| write a field, call a `*self` member | refused as through `&sync T`, with [its exceptions](/reference/memory/#sync-t-t-and-t): an `Atomic`, a `@guards` field, an `@unchecked(Share)` type |
| capture it in a `&sync Fn`, hand it to a `@crossing` parameter, meet `Send` or `Share` | refused: a `&T` may not cross |
| `weak K T`, or weakening one | refused: an atomic reference has no weak form |
| erase a closure into a `&K Fn(…)` | refused, yet; one handed in may be held, called and passed on |
| `if const K == sync` | refused, yet: one body serves both kinds |

```sysl
struct Cell
    n: int

bump[count K](c: &K Cell)
    c.n += 1

val a: &Cell = Cell(1)

bump(a)
```

```error
this '+=' writes a field reached through a '&K Cell', which is a '&sync Cell' where 'K' is 'sync' and so read-only
```

```sysl
struct Cell
    n: int

impl Cell
    get(&self) -> int = self.n

peek[count K](c: &K Cell) -> int = c.get()

val a: &Cell = Cell(1)

println(peek(a))
```

```error
'get' takes '&self', and this receiver is a '&K Cell', whose count is ordinary in one instance and atomic in another — a body generic in 'K' may do only what both kinds allow. Declare 'get' with '&K self' where its type declares 'K', or with 'self' where it only reads
```

**Code that crosses a thread names the kind.** The crossing rule is asked of each instance, where it
is written: a function over `&sync Node[int, sync]` is ordinary code and may capture, send and share
it, and a `sync` instance holding an ordinary count is refused where it is spelled.

```sysl
struct Cell
    n: int

run(f: &sync Fn() -> int) -> int = f()

go[count K](c: &K Cell) -> int = run(() -> c.n)

val a: &sync Cell = Cell(1)

println(go(a))
```

```error
the 'c' it captures reaches a '&K Cell', whose count is ordinary where 'K' is 'plain'. Name the kind: '&sync Cell'
```

```sysl
struct Cell
    n: int

struct Node[T, count K]
    item: T
    next: Option[&K Node[T, K]]

val c: &Cell = Cell(1)
val fine: &Node[&Cell, plain] = Node(c, None)
val shared: &sync Node[&Cell, sync] = Node(c, None)
```

```error
'&sync Node[&Cell, sync]' may be reached from two domains at once, so every count inside it has to be atomic — but its 'item' reaches a '&Cell', whose count is not
```

### One destructor, one trait implementation, both kinds

**An `impl` generic in `K` is one body for both instances.** A type with a destructor stays a
reference type, held as `&Res[T, plain]`, `&sync Res[T, sync]` or `&K Res[T, K]`:

```sysl
struct Res[T, count K]
    item: T
    next: Option[&K Res[T, K]]

impl[T: Display, count K] Drop for Res[T, K]
    drop(*self)
        println(s"drop ${self.item}")

impl[T, count K] Res[T, K]
    first(&K self) -> T = self.item

chain[count K](tail: Option[&K Res[int, K]]) -> &K Res[int, K] = Res(2, Some(Res(1, tail)))

one()
    val a: &Res[int, plain] = chain(None)

    println(a.first())

two()
    val a: &sync Res[int, sync] = chain(None)

    println(a.first())

one()
two()
```

```output
2
drop 2
drop 1
2
drop 2
drop 1
```

### What a count parameter refuses

```sysl
trait Walk[count K]
    step(self) -> int
```

```error
a trait takes no count parameter yet — 'count K' belongs on a struct, an enum, a function or an 'impl'
```

```sysl
struct Cell[count K]
    v: int
    up: weak K Cell[K]
```

```error
a weak reference has no atomic kind, so it cannot follow a count parameter
```

```sysl
make[count K](n: int) -> int
    val f: &K Fn(int) -> int = x -> x + n

    f(2)

println(make[plain](1))
```

```error
a closure is not erased into a '&K Fn(int) -> int' yet — whether its captures may be shared depends on 'K'
```

```sysl
which[count K]() -> int
    if const K == sync
        return 1

    0

println(which[sync]())
```

```error
'K' is a count parameter, and an 'if const' does not read one yet
```

```sysl
struct Cell[count K]
    v: K
```

```error
'K' is a count parameter: it is written after '&', as '&K T', or handed to another count parameter, and is not a type
```

```sysl
struct Cell[count K]
    v: int
    next: Option[&K Cell[K]]

val a: &Cell[int] = Cell(1, None)
```

```error
'K' of 'Cell' takes a count — 'plain', the ordinary count of a '&T', or 'sync', the atomic count of a '&sync T' — but 'int' was given
```

## What is deliberately not here

| absent | why, and what to write instead |
|---|---|
| type-level arithmetic in a signature (`-> [N + 1]T`, `Buf[N + 1]`) | a value parameter may be named in a signature but not computed with there, since a call is solved from it; a body and a field may compute a struct's value argument, and a field an array's length, compared by its polynomial |
| pack expansion over ordinary parameters (`f(..a)`, `(..A, int)`) | a pack may be matched, walked and handed whole to a pack tail (`xs...`) or spread over a callable's parameters (`f(xs...)`), not spread over ordinary parameters or appended to; use `for const` instead |
| higher-kinded parameters (`F[_]`) | **excluded** by design: they push inference toward undecidability, and traits and bounds already serve abstraction over containers |

Explicit type arguments at a call are available, at the heads listed
[above](#writing-the-type-arguments). They matter most for a generic function with **no
parameters**, which has no argument to infer from: `buf()` and `map()` are otherwise solved only by
what receives the result, and `buf[u8]()` states it at the call:

```sysl
import sysl.buf.buf

var b = buf[u8]()

b.push(3)
println(b.len())
```

```output
1
```

---

Next: [modules](/reference/modules/).
