---
title: The cmp module
summary: "`sysl.cmp` — orders as types: `Rev`, an order turned round, and `Total`, a float under IEEE 754's totalOrder; with `Order`, the three-way answer every `Ord` gives through `compare`."
weight: 54
---

**Every declaration in `sysl.cmp`, with its signature:** [the generated API page](/api/sysl-cmp/#index). This page is the argument — what the module is for, and how its pieces fit; that one is the list.

A sort, a search, a heap and `max` all ask one question of their element: its `Ord`. That is the
default order, and most of the time it is the one wanted. This module is for the other times, and it
answers them the way the library answers everything about an order: **a different order is a
different type.** `Rev[T]` is `T` ordered the other way round, and `Total[F]` is a float ordered so
that every value — a NaN included — has a place. Wrap the element, and every algorithm that asks
`Ord` gets the order you meant, a container's element type included, where a comparator closure
cannot go.

```sysl
import sysl.cmp.{Rev, Total}
import sysl.container.{Heap, heap}
import sysl.slices.sort

var h: Heap[Rev[int]] = heap()

for x in [3, 9, 1]
    h.push(Rev(x))

print(h.pop().unwrap().v)

var fs = [Total(2.5), Total(real.nan()), Total(-1.0)]
sort(fs[..])
print(fs[0], fs[1], fs[2])
```

```output
9
-1 2.5 NaN
```

## `compare` and `Order`

`Ord` has one member beside the comparisons it inherits: **`compare`, the three-way answer**, an
`Order` that is `Less`, `Equal` or `Greater`. `Order` is the core's, declared beside `Ord`, so it needs
no import, as `Option` needs none — and a program declaring an `Order` of its own still has its own in
its own files. (It is not `Ordering`: that name is [`sysl.sync`](/library/sync/)'s memory order.)

```sysl
print(3.compare(5), 5.compare(5), "b".compare("a"))
print([1, 2][..].compare([1, 2, 3][..]), (2, "a").compare((1, "z")))
```

```output
Less Equal Greater
Less Greater
```

Its members read the answer back: `reverse` exchanges the ends, `is_lt`, `is_le`, `is_gt`, `is_ge`,
`is_eq` and `is_ne` ask it as the operators would against `Equal`, and `then` chains a second key
behind a first — the first answer, unless it was `Equal`. `then` is a reserved word, so today the
member is written and called in backticks:

```sysl
struct Name
    last: string
    first: string

by_name(a: Name, b: Name) -> Order = a.last.compare(b.last).`then`(a.first.compare(b.first))

print(by_name(Name("Ng", "Al"), Name("Ng", "Bo")), by_name(Name("Ab", "Zed"), Name("Ng", "Al")))
print(Order.Less.reverse(), Order.Equal.is_le(), Order.Greater.is_lt())
```

```output
Less Less
Greater true false
```

**`compare` comes with every order.** Its default is two `lt`s, so a type that writes `lt` — or
derives `Ord` — has it with nothing more to write. A type with a cheaper three-way answer writes
`override compare` in the same block as its `lt`: a slice, `BigInt`, `Decimal` and `Rational` do,
so a search over them asks once per key, not twice.

```sysl
struct Id
    n: int

impl Ord for Id
    lt(self, rhs: Self) -> bool = self.n < rhs.n

    override compare(self, rhs: Self) -> Order = self.n.compare(rhs.n)

print(Id(1) < Id(2), Id(2).compare(Id(1)), [Id(1), Id(3)].compare([Id(1), Id(2)]))
```

```output
true Greater Greater
```

**Equality under an order is equivalence**, `compare` answering `Equal`, and `Ord` does not require
`Eq`. Two `Decimal`s `1.5` and `1.50` compare `Equal`; nothing in a sort or a search needs more.

## `Rev` turns an order round

`Rev(a) < Rev(b)` exactly when `b < a`, so a `Heap[Rev[T]]` pops the largest first and a sort of
`[]Rev[T]` is descending. Its `compare` is the value's own, reversed — one comparison of `T`, never
two. Equality, hashing and printing are the value's, untouched, and the value is `v`:

```sysl
import sysl.cmp.Rev
import sysl.slices.sort

var xs = [Rev("pear"), Rev("fig"), Rev("plum")]
sort(xs[..])
print(xs[0], xs[1], xs[2])
print(Rev(3).compare(Rev(5)), Rev(Rev(3)).compare(Rev(Rev(5))), Rev(4) == Rev(4))
```

```output
plum pear fig
Greater Less true
```

`Rev[Rev[T]]` is `T`'s own order again: the wrapper is a type like any other, and it composes.

## `Total`, a float ordered by IEEE totalOrder

**A float is never `Ord`**: a NaN is unordered with everything, itself included, so `<` over floats
is a partial order and a sort is promised nothing. `Total[F]` wraps any `Float` in the order IEEE 754
defines as **totalOrder**, which places every encoding:

`-NaN < -inf < … < -0.0 < +0.0 < … < +inf < +NaN`

with NaNs of one sign ordered by their payload. It is
[`Float.total_lt`](/library/math/) made the type's order, so a float can key a heap or an ordered
container, and `sort` takes a `[]Total[real]` directly.

**Equality and the hash follow the order, not the float's `==`.** Two `Total`s are equal exactly
when their encodings are, so a NaN equals itself and the two zeros differ — which is what lets a
`Total` be a key where the float itself cannot:

```sysl
import sysl.cmp.Total

val nan = real.nan()

print(Total(nan) == Total(nan), nan == nan)
print(Total(-0.0) == Total(0.0), -0.0 == 0.0, Total(-0.0) < Total(0.0))
print(Total(real.infinity()) < Total(nan), Total(-nan) < Total(-real.infinity()))
```

```output
true false
false true true
true true
```

## One generic body takes every order

Because the order is the type's, a function bounded by `Ord` needs nothing else to sort descending
or to handle a NaN — the caller chooses by what it passes:

```sysl
import sysl.cmp.{Rev, Total}

largest[T: Ord](xs: []T) -> T
    var best = xs[0]

    for x in xs[1..]
        if x.compare(best).is_gt() then best = x

    best

print(largest([3, 9, 1][..]), largest([Rev(3), Rev(9), Rev(1)][..]))
print(largest([Total(1.0), Total(real.infinity()), Total(real.nan())][..]))
```

```output
9 1
NaN
```

Where the order is one call site's rather than the type's, every `_by` algorithm in
[`sysl.slices`](/library/slices/) takes a comparator closure instead, `(a, b) -> bool`, which is
inlined into the loop.
