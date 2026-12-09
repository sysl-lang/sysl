---
title: Lazy iteration
summary: "`Iterate`'s adapters and consumers — `map`, `filter`, `take`, `zip`, `fold`, `sum`, `collect` and the rest — lazy, named, and free of cost; `Back` for a walk from either end, and `FromIter` for what `collect` builds."
weight: 55
---

**Every declaration, with its signature:** [the generated API page](/api/sysl/#iterate). This page is the argument — what the layer is for, and how its pieces fit; that one is the list.

A cursor is anything with a `next`: [`Iterate`](/library/core/) is one required member, and a `for`
walks whatever has it. Everything else on the trait is **provided**: adapters that describe work
and consumers that do it. An adapter answers a cursor and runs nothing; a consumer drains a cursor
and answers. So a chain reads left to right as what it does, and costs what the loop would.

```sysl
import sysl.buf.Buf

val xs = [3, 1, 4, 1, 5, 9, 2, 6]
val big: Buf[int] = xs[..].iter().filter(x -> x > 2).map(x -> x * 10).collect()

println(big)
println((1..10).filter(x -> x % 3 == 0).sum())
println(xs[..].iter().enumerate().find(p -> p.1 > 4))
```

```output
[30, 40, 50, 90, 60]
18
Some((4, 5))
```

The layer lives in the core module beside `Iterate` itself, so none of it needs an import.

## Where a chain starts

A **container's cursor** is what its `walk()` answers — a `List`'s, a `Deque`'s, a `Map`'s, a
`Ring`'s — and a **range** is a cursor already. A **slice** and a **`Buf`** start one with `iter()`,
which answers a `SliceIter`; an **array** starts one from its view, `arr[..].iter()`.

```sysl
import sysl.buf.{Buf, buf}
import sysl.container.{List, list_of}

var b: Buf[int] = buf()

b.push(1)
b.push(2)

val arr = [10, 20, 30]
val l: List[int] = list_of(arr[..])

println(b.iter().map(x -> x + 1).sum(), arr[..].iter().count(), l.walk().max())
println((0..<5).map(x -> x * x).last())
```

```output
5 3 Some(30)
Some(16)
```

**`iter()` is not `walk()`.** A `for` over a slice, an array or a `Buf` walks it by address, and a
`Buf`'s `walk` answers its view so the loop stays an index: a method that answers an element found by
such a loop answers a place of its receiver, and is called without a count
([memory](/reference/memory/#a-method-s-answer-borrowed-from-its-receiver)). Through a cursor the element
would come out of `next`, and that would no longer be followed. So `walk` is what a `for` uses, and
`iter` is the cursor a chain starts from. **A slice is not itself an `Iterate`**, so the eager
[`Sequence`](/library/seq/) members — `xs.map(f)` answering a slice — keep their names and answers
beside the lazy ones.

## The adapters

Each answers a named struct holding its source **by value**: `map` a `MapIter`, `filter` a
`FilterIter`, and so on, every one with the `Iter` suffix.

| adapter | answers |
|---|---|
| `map(f)`, `filter(p)`, `filter_map(f)` | each element transformed; the ones `p` keeps; the `Some` payloads of `f` |
| `take(n)`, `skip(n)` | the first `n`; all after the first `n` |
| `take_while(p)`, `skip_while(p)` | the elements before the first `p` refuses; every one from it on |
| `step_by(n)` | the first, then every `n`-th; **`n == 0` traps** |
| `enumerate()` | `(index, element)`, the index counted in this walk from 0 |
| `zip(other)` | pairs, ending with the **shorter** side |
| `chain(other)` | this walk, then `other`'s |
| `flat_map(f)`, `flatten()` | the cursors `f` answers, or the walk's own, laid end to end |
| `peekable()` | the walk with `peek()`, the next element without passing it |
| `inspect(f)` | every element unchanged, handed to `f` first |
| `rev()` | the walk from the back (a `Back` cursor's) |
| `dedup()` | `where Self::Item: Eq`; each run of equal neighbours once, by its first |
| `merge(other)`, `union`, `intersection`, `difference`, `symmetric_difference` | two **sorted** walks read side by side ([below](#sorted-walks)) |

```sysl
import sysl.buf.Buf

val a = [1, 2, 3, 4, 5][..]
val pairs: Buf[(int, int)] = a.iter().zip(10..<13).collect()
val skipped: Buf[int] = a.iter().skip_while(x -> x < 3).step_by(2).collect()
var p = a.iter().peekable()

println(pairs, skipped)
println(p.peek(), p.next(), p.next())
println((1..3).flat_map(n -> (0..<n)).count())
```

```output
[(1, 10), (2, 11), (3, 12)] [3, 5]
Some(1) Some(1) Some(2)
6
```

```sysl
println((0..<3).step_by(0).count())
```

```output trap
```

**Nothing runs until something drains the chain.** A closure in an adapter is called when `next`
reaches it, once per element that gets that far — so `take` stops the stages above it as well.

```sysl
var calls = 0
val c = (0..<100).map(x ->
    calls += 1
    x * 2)

println(calls)
println(c.take(3).sum(), calls)
```

```output
0
6 3
```

## The consumers

| consumer | answers |
|---|---|
| `fold(init, f)`, `each(f)` | the running value; nothing, each element handed to `f` |
| `count()`, `count_where(p)` | how many; how many `p` accepts |
| `any(p)`, `all(p)`, `find(p)`, `position(p)` | stopping at the first that settles it; `all` of nothing is `true` |
| `last()`, `nth(n)` | the last element; the one at index `n` of this walk |
| `min()`, `max()` | `where Self::Item: Ord`; **the first** of equal least ones, **the last** of equal greatest |
| `min_by(lt)`, `max_by(lt)`, `min_by_key(k)`, `max_by_key(k)` | the same under a `lt` comparator or a key |
| `sum()`, `product()` | `where Self::Item: Add + Zero` / `Mul + One`; `zero()` and `one()` for an empty walk |
| `is_sorted()`, `is_sorted_by(lt)` | whether no element is less than the one before it |
| `eq_iter(other)` | the same elements, in the same order, ending together |
| `is_subset(other)` | over two **sorted** walks: whether every value of this one is in `other` ([below](#sorted-walks)) |
| `collect()` | the collection the context asks for (below) |

A consumer takes the cursor **by value**, so it drains a copy, as a `for` does: a cursor counted is
still where it was.

```sysl
val ps = [(1, 'a'), (0, 'b'), (1, 'c'), (0, 'd')][..]
val c = (1..4).map(x -> x * x)

println(ps.iter().min_by_key(p -> p.0), ps.iter().max_by_key(p -> p.0))
println(c.count(), c.sum(), (0..<0).sum())
println((1..3).eq_iter([1, 2, 3][..].iter()), [1, 1, 2][..].iter().is_sorted())
```

```output
Some((0, b)) Some((1, c))
4 30 0
true true
```

## Sorted walks

Six members read **two sorted walks side by side**: a sorted slice's or `Buf`'s `iter()`, a
`Range`, a sorted `Deque` or `List`, or any chain whose answers come in order. They are lazy merges:
each `next` compares the two heads and passes the smaller on, keeps it, or drops it. `Item` must be
`Ord`.

| member | answers |
|---|---|
| `a.merge(b)` | every element of both, in order |
| `a.union(b)` | every value in either |
| `a.intersection(b)` | the values in both |
| `a.difference(b)` | the values of `a` that are not in `b` |
| `a.symmetric_difference(b)` | the values in one and not the other |
| `a.is_subset(b)` | whether every value of `a` is in `b`, stopping at the first that is not |

**On a tie the left walk's element is the one answered**, and the right's is passed over with it.
That is visible for a type whose order reads only part of it, and it means a merge of two runs of a
stable order stays stable. Where a value repeats, these are the multiset forms. A value held `m`
times on the left and `n` times on the right is answered `m + n` times by `merge`, `max(m, n)` times
by `union`, `min(m, n)` by `intersection`, `m - n` (or not at all) by `difference`, and `|m - n|` by
`symmetric_difference`. `is_subset` asks for each value at least as many times on the right.

```sysl
import sysl.buf.Buf

val a = [1, 2, 2, 4, 6][..]
val b = [2, 3, 4, 4][..]

println(a.iter().merge(b.iter()).collect[Buf[int]]())
println(a.iter().union(b.iter()).collect[Buf[int]]())
println(a.iter().intersection(b.iter()).collect[Buf[int]]())
println(a.iter().difference(b.iter()).collect[Buf[int]]())
println(a.iter().symmetric_difference(b.iter()).collect[Buf[int]]())
println((1..2).is_subset(a.iter()), (2..4).is_subset(a.iter()))
```

```output
[1, 2, 2, 2, 3, 4, 4, 4, 6]
[1, 2, 2, 3, 4, 4, 6]
[2, 4]
[1, 2, 6]
[1, 2, 3, 4, 6]
true false
```

`dedup()` answers each run of equal neighbours once. On a sorted walk that is each value once, and
on any walk it drops only repeats that sit next to each other. The answers are themselves walks, so
a chain goes on from them:

```sysl
println((0..<10).filter(x -> x % 2 == 0).union((0..<10).filter(x -> x % 3 == 0)).count())
println([1, 1, 2, 1, 1][..].iter().dedup().sum(), [4, 4, 4][..].iter().dedup().count())
```

```output
7
4 1
```

Nothing checks that a walk is sorted. Checking would cost a comparison per element that the merge
does not need, and the answer for an unsorted walk is unspecified.

## `Back`: a walk from either end

`Back` is a cursor that can also be walked from the back, with `next_back`; `next` and `next_back`
take from the two ends of what is left, and the walk ends where they meet. Slices' and `Buf`s'
`SliceIter`, `Range`, and the `Deque` and `Ring` cursors are `Back`, and so is any `map`, `filter`,
`filter_map`, `inspect`, `chain` or `rev` over one. It provides `rev()`, `rfind(p)`, `rfold(init, f)`
and `rposition(p)` — the last answering the index **from the front**.

```sysl
import sysl.buf.Buf

val back: Buf[int] = [1, 2, 3][..].iter().map(x -> x * 10).rev().collect()
var r = 1..5

println(back)
println(r.next(), r.next_back(), r.next(), r.next_back(), r.next(), r.next())
println([1, 4, 2, 4][..].iter().rposition(x -> x == 4), (250u8..255).rev().nth(0))
```

```output
[30, 20, 10]
Some(1) Some(5) Some(2) Some(4) Some(3) None
Some(3) Some(255)
```

## `collect` and `FromIter`

`collect` builds what the context asks for — a binding's type, an argument's, or the brackets
`collect[Buf[int]]()` — through `FromIter[E]`. The library gives one to a slice `[]T`, `Buf`, `List`, `Deque`,
`Heap` (heaped at once, in linear time), `Set` (each key once), `Map` from `(key, value)` pairs (a
key met twice keeps its last value), and `string` from `char`s. Each reserves the walk's
`size_hint` lower bound first.

```sysl
import sysl.buf.Buf
import sysl.container.{Heap, Map, Set}

val words = ["b", "a", "b"][..]
val s: Set[string] = words.iter().collect()
val m: Map[string, int] = words.iter().enumerate().map(p -> (p.1, int(p.0))).collect()
var h: Heap[int] = (1..4).rev().collect()
val t: string = "héllo".chars.filter(c -> c != 'l').collect()

println(s.len(), m.get("b"), h.pop(), t)
```

```output
2 Some(2) Some(1) héo
```

**A slice is one too**: `collect` into a `[]T` answers a slice that owns its storage, grown as a
`Buf` grows and holding exactly the elements the walk gave.

```sysl
val squares: []int = (1..5).map(x -> x * x).collect()

println(squares, squares.len)
```

```output
[1, 4, 9, 16, 25] 5
```

## A closure reads its captures when the chain is drained

A chain built and drained in one frame captures by reference
([expressions](/reference/expressions/)), so a closure sees a captured `var` **as it is when the
chain runs**, not as it was when the chain was built. Rust refuses this program with a borrow error;
sysl runs it.

```sysl
var k = 1
val c = (1..<3).map(x -> x * k)

k = 101
println(c.sum())
```

```output
303
```

**A chain returned from a function captures by value.** Its closure's type cannot be written, so the
function names it as a boxed `&Fn`, and the adapter's struct is the result type:

```sysl
scaled(n: int, k: int) -> MapIter[Range[int], &Fn(int) -> int, int]
    val f: &Fn(int) -> int = x -> x * k

    (0..<n).map(f)

println(scaled(4, 5).sum(), scaled(3, 2).zip(0..<9).count())
```

```output
30 3
```

## Lazy, and free of cost

A callable is taken as a written type parameter (`F: Fn1[Self::Item, U]`) or a bare arrow, so it is
monomorphized, never boxed, and every adapter's `next` inlines into its consumer. A five-stage chain
built and drained in a function is, at `-O2`, **one function with no call, no allocation and no
adapter struct in memory** — the state lives in registers. It is not instruction for instruction the
hand loop: the `Option` between stages survives as a value, and `take`'s counter as a second loop
level. A `SliceIter` moves two indices rather than cutting its view, so a chain over a slice is a
loop of loads with no share taken a step. `tests_izc_iter_zero_cost` pins all of it in the IR.

An **erased** cursor, `*Iterate[int]`, has the adapters too: each turn is one call through the
table's `next`, and the rest inlines as before. It is a pointer, so a chain over it advances the
cursor it points at.

```sysl
var r = 0..<6
val o: *Iterate[int] = &r

println(o.take(2).sum(), o.sum())
```

```output
1 14
```
