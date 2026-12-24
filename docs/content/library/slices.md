---
title: The slices module
summary: "`sysl.slices` — the operations over a built-in slice: searching, comparing, reversing, a copy that is right where the two slices overlap, two sorts that neither of them allocates, a binary search that answers where a missing value belongs, a median and percentiles that are always an element of the slice, a sum and a dot product whose float order is the back end's, a zeroize the optimizer may not remove, and the pointer a C binding hands across."
weight: 55
---

**Every declaration in `sysl.slices`, with its signature:** [the generated API page](/api/sysl-slices/#index). This page is the argument — what the module is for, and how its pieces fit; that one is the list.

`sysl.slices` is what a program does *to* a `[]T` once it has one. Everything here is a **free
function** rather than a member of anything, which is the same call [`sysl.math`](/library/math/)
made for `min`: a built-in slice is indexed by the compiler walking to an address, so none of this
goes through a trait, and what each function needs is written in its own bound.

**Nothing here allocates and nothing here needs a capability.** That is deliberate and it is load
bearing — this is the module a C binding reaches into, and it is reachable from a target with no
allocator and no operating system. **The questions answered by calling something the caller wrote —
`map`, `filter`, `fold` — are [`sysl.seq`](/library/seq/) for exactly that reason**: every one of
them allocates, so they are a module a freestanding program can leave out.

```sysl
import sysl.slices.{sort, is_sorted, binary_search}

var xs = [5, 3, 8, 1, 9, 2]

sort(xs)

println(xs)
println(is_sorted(xs))
```

```output
[1, 2, 3, 5, 8, 9]
true
```

## Looking things up

`index_of` and `last_index_of` answer an `Option[usize]` rather than a sentinel — a library answering
`-1` hands back a number that indexes when it should not, and `usize` has no negative to spare in any
case.

```sysl
import sysl.slices.{index_of, last_index_of, contains, min_index, max_index}

var xs = [1, 2, 3, 2, 5]

println(index_of(xs, 2).unwrap(), last_index_of(xs, 2).unwrap())
println(contains(xs, 5), contains(xs, 4))
println(min_index(xs).unwrap(), max_index(xs).unwrap())
```

```output
1 3
true false
0 4
```

The extremes answer an **index** rather than a value, because the index answers both questions: an
element is one subscript away, and a caller that wanted to *modify* the extreme element could not have
got there from a copy. Ties go to the first, which is the choice `min` makes and for the same reason.

Both searches have a `_from` form, and it reads the same way `sysl.text`'s does: `from` names a place
to **start**, so the search is over `xs[from..]` and the answer is an index into the whole slice.
Walking every occurrence is therefore `index_of_from(xs, x, k + 1)` from the last one, with nothing to
slice and nothing to add back on — and the **backward** form looks at that same suffix, answering with
the last occurrence in it rather than running downwards from `from`.

```sysl
import sysl.slices.{index_of, index_of_from, last_index_of_from}

var xs = [1, 2, 3, 2, 5, 2]
var at = index_of(xs, 2)

while at.is_some()
    val k = at.unwrap()

    println(k)
    at = index_of_from(xs, 2, k + 1)

println(last_index_of_from(xs, 2, 4).unwrap())
println(index_of_from(xs, 2, 99).is_none())
```

```output
1
3
5
5
true
```

**An offset past the end answers `None` rather than trapping**, which is what makes the loop above
safe: at the last element `k + 1` is the length, and beyond it is anything at all.

### Element queries

The five questions asked by equality are members too, through the trait `Elements[T]`: every slice
and every array answers `contains(x)`, `index_of(x)` and `last_index_of(x)` for one element, and
`starts_with(prefix)` and `ends_with(suffix)` for a run of them — the same five a
[`Buf`](/library/buf/) answers, under the same names, so a buffer and the view it holds read alike.
No import is needed, and a writable `[]T` reaches them through its read-only view:

```sysl
struct Point derives Eq
    x: int
    y: int

val xs = [3, 1, 3, 2]
var store = [5, 6]
val ys: []int = store[..]
val ps: []const Point = [Point(0, 0), Point(1, 2)]

println(xs.contains(2), xs.index_of(3), xs.last_index_of(3), xs.index_of(9))
println(xs.starts_with([3, 1]), xs.ends_with([2]), ys.contains(6), ps.contains(Point(1, 2)))
```

```output
true Some(0) Some(2) None
true true true true
```

**A `[]const u8` has both kinds of search.** `sysl.text`'s `Search` gives it `contains`, `index_of`
and `last_index_of` that look for a **run** of bytes, and these give it the ones that look for one
byte. A type's members are one set whoever wrote them
([`reference/traits.md`](/reference/traits/#a-shape-and-a-type-of-that-shape)), so each call reaches
the one its argument is for — a bare integer literal is a byte, and `[]` is the empty run. Where both
take the same `[]const u8`, as `starts_with` and `ends_with` do, the byte search answers:

```sysl
val b = "abcb".bytes

println(b.contains(u8('c')), b.contains(100), b.index_of(98), b.last_index_of(u8('b')))
println(b.contains("cb".bytes), b.index_of("cb".bytes), b.starts_with("ab".bytes), b.contains([]))
```

```output
true false Some(1) Some(3)
true Some(2) true true
```

A generic body bounded by `Eq` reaches the element search at every element type, `u8` included:

```sysl
holds[T: Eq](xs: []const T, x: T) -> bool = xs.contains(x)

println(holds("abc".bytes, u8('c')), holds([4, 5], 6))
```

```output
true false
```

## Comparing and rearranging

```sysl
import sysl.slices.{equal, starts_with, ends_with, reverse, fill, swap}

var a = [1, 2, 3, 4]

println(equal(a, [1, 2, 3, 4]))
println(starts_with(a, [1, 2]), ends_with(a, [3, 4]))

reverse(a)
println(a)

swap(a, 0, 3)
println(a)

fill(a, 7)
println(a)
```

```output
true
true true
[4, 3, 2, 1]
[1, 3, 2, 4]
[7, 7, 7, 7]
```

**`equal` is not the only way to ask that any more.** A slice is
[`Eq` when its elements are](/library/core/#a-slice-or-an-array-of-anything-equatable), so `a == b`
answers the same question, and `assert_eq` takes two slices and prints both when they disagree.

**And ordering came with it.** A slice is
[`Ord` when its elements are](/library/core/#a-slice-or-an-array-of-anything-equatable) — first
differing element deciding, and a prefix ordering before what extends it — so `a[..] < b[..]` is a
question this module never had a function for:

```sysl
var a = [1, 2, 3]
var b = [1, 2]

println(a[..] < b[..], b[..] < a[..])
```

```output
false true
```

**A slice hashes by its contents**, the length first, agreeing with `==`. A view's storage stays
writable by whoever owns it, so key a table on something that owns its elements, or leave the
storage alone while it is a key; [`core`](/library/core/#hashing) has the reasoning.

What `equal` still has is its **signature and its module**: it takes `[]const T` and it lives here,
under `@no_alloc`, reachable from a freestanding target — so a caller holding two slices and wanting
a `bool` loses nothing by keeping it, and a binding that must not acquire an allocator has it
whatever the core module gains. `starts_with` and `ends_with` are the same story one step along:
both are `equal` over a sub-slice, and both stay for the same reason.

## Clearing a secret

**`zeroize` sets every element to zero in a way the optimizer may not remove.** A key or a password
is cleared before its buffer is dropped, and that clearing is exactly the store an optimizer
deletes: nothing reads the buffer again, so at `-O2` a `fill(key, 0)` there is gone and the secret
stays in memory for whoever is handed the page next. `zeroize` takes a `[]volatile T` for any
integer `T`, and every store through a [volatile](/reference/memory/#device-memory) view is
emitted, once each, whether or not anything reads the element again.

```sysl
import sysl.slices.zeroize

derive_tag(seed: u8) -> u8
    var key: [16]u8
    for i in 0..<key.len
        key[i] = seed ^ u8(i)
    var tag = seed
    for b in key
        tag = tag ^ b
    zeroize(key)
    tag

println(derive_tag(42))

var session = [7u8, 7, 7, 7]
zeroize(session[1..<3])
println(session)
```

```output
42
[7, 0, 0, 7]
```

**A cipher's key schedule is cleared at its own width.** `T` is read off the argument, so a `[]u32`
of round keys is cleared with one 32-bit store per word, and a byte buffer with one per byte:

```sysl
import sysl.slices.zeroize

expand(key: u32) -> [8]u32
    var ks: [8]u32
    var w = key
    for i in 0..<ks.len
        w = (w << 5) ^ (w >> 3) ^ u32(i)
        ks[i] = w
    ks

var schedule = expand(0x2b7e1516)
var check = 0u32
for w in schedule
    check ^= w
println(check != 0)

zeroize(schedule)
println(schedule)
```

```output
true
[0, 0, 0, 0, 0, 0, 0, 0]
```

**A view is handed over as it stands** — it widens to a view of the same elements as `volatile`, the
same way it widens to a `[]const` one. A view that may not be written is refused, since this writes:
a `val` array, a string's bytes, a `[]const u8`.

```sysl
import sysl.slices.zeroize

val key = [1u8, 2, 3]
zeroize(key)
```

```error
views elements it may not write
```

It costs one store per element, which is what makes it unremovable; memory that holds nothing
secret is cleared with `fill`. It says nothing about copies the program made elsewhere, a register
still holding a value, or a page the system swapped out.

## Moving elements from one slice to another

`copy` writes as much of the source as fits in the destination and answers how much that was.
`copy_exact` writes the whole of the source or nothing at all, and answers whether it fitted.

```sysl
import sysl.slices.{copy, copy_exact}

var dst = [0, 0, 0, 0]
var tight = [0, 0]
var room = [0, 0, 0, 0]
var small = [0, 0]
var src = [1, 2, 3]

println(copy(dst, src), dst)
println(copy(tight, src), tight)

println(copy_exact(room, src), room)
println(copy_exact(small, src), small)
```

```output
3 [1, 2, 3, 0]
2 [1, 2]
true [1, 2, 3, 0]
false [0, 0]
```

**The short answer is the point rather than a failure.** A caller streaming into a buffer writes what
fits and asks again; one that has already sized the destination wants `copy_exact`, where a mismatch
is a mistake in the program rather than a state to handle. A destination *larger* than the source is
a fit — a buffer sized once and written into in runs is the ordinary caller.

**The two slices may be views of one array**, and the copy is right in both directions. That is
`memmove`'s guarantee rather than `memcpy`'s, and it is the one worth making: two views into one
array is an ordinary thing to have.

```sysl
import sysl.slices.copy

var a = [1, 2, 3, 4, 5]
var b = [1, 2, 3, 4, 5]

copy(a[0..<3], a[2..<5])
copy(b[2..<5], b[0..<3])

println(a)
println(b)
```

```output
[3, 4, 5, 4, 5]
[1, 2, 1, 2, 3]
```

### Why there are two declarations of each

`copy` is [overloaded](/reference/declarations/#overloading): a generic declaration over any `[]T`,
and one taking `[]u8`. A call over bytes reaches the second, which hands the move to the platform's
`memmove`; every other element type reaches the first, which assigns element by element.

**That is not an optimization detail — it is what makes the generic one correct.** An element
carrying a reference count needs the retain and the release an assignment does. A bitwise move over a
`[]string` leaks what the destination held and hands the source's boxes out twice, and it *prints the
right answer* while doing so: the fault is a use-after-free that arrives later, if it arrives at all
where anybody is looking. So the fast path is exactly as wide as the type where it is sound.

The byte declaration earns its place because the loop is genuinely a byte at a time. The destination's
bounds check survives inside the loop body, which stops the optimizer recognising the idiom, so what
the generic form compiles to is one load and one store per element — the same reason
[`sysl.io`](/library/io/)'s line reader reaches `memchr` rather than scanning bytes itself.

**On a freestanding target it walks the elements instead, because there is nothing to call.** A bare
board is linked with no C library, so a `memmove` reached from here would be an undefined symbol —
and this is a module a board reaches, `sysl.harness` being written for exactly that. The declaration
and what it promises are the same on every target; only what it costs differs, which is what keeps
this module usable where the operating system is not.

## Two sorts, and neither of them allocates

`sort` is **unstable**, works in the slice it was given, and uses no extra storage. It is an
introsort: insertion sort below sixteen elements, a median-of-three quicksort above that, and
heapsort once the recursion has gone deeper than a well-behaved input ever would — which is what holds
the worst case at O(n log n) rather than letting a chosen input make it quadratic.

`sort_stable` keeps equal elements in the order they arrived, and merges through **scratch the caller
supplies**. That is the honest shape: a stable sort needs somewhere to merge into, and a library that
allocated on your behalf would be unusable on the targets this module exists to stay available on. It
answers `false` if the scratch is shorter than the slice.

```sysl
import sysl.slices.sort_stable

var xs = [(2, 1), (1, 1), (2, 2), (1, 2)]
var scratch = [(0, 0); 4]

println(sort_stable(xs, scratch))
println(xs)
```

```output
true
[(1, 1), (1, 2), (2, 1), (2, 2)]
```

Both come in a `_by` form taking a comparison, which is where the work actually is — the `Ord` forms
are one line handing it `<`. The comparison is a [bare arrow](/reference/types/#function-types), so it is
monomorphized and inlined rather than boxed, and the pair costs nothing over one function.

```sysl
import sysl.slices.sort_by

var xs = [1, 5, 3, 2]

sort_by(xs, (a, b) -> b < a)

println(xs)
```

```output
[5, 3, 2, 1]
```

The pair is `sort_by` and `sort_stable_by`, and `is_sorted_by` asks the same question of a slice
somebody else ordered — which is what an assertion in a test wants, and what a caller checks before
paying for a sort it may not need:

```sysl
import sysl.slices.{is_sorted, is_sorted_by}

var xs = [5, 3, 2, 1]

println(is_sorted(xs), is_sorted_by(xs, (a, b) -> b < a))
```

```output
false true
```

Each also comes in a `_by_key` form, which orders by what a function makes of each element:
`sort_by_key`, `sort_stable_by_key` and `is_sorted_by_key`. The key is worked out at each comparison
rather than once per element. Keeping a table of keys would take storage, and nothing here allocates,
so a key that is costly to compute is better stored beside its element and sorted with `sort_by`. On
ties, a stable sort by key keeps the elements in the order they came in:

```sysl
import sysl.slices.{sort_stable_by_key, is_sorted_by_key}

var xs = [(2, "b"), (1, "x"), (2, "a"), (1, "y")]
var scratch = [(0, ""); 4]

println(sort_stable_by_key(xs, scratch, p -> p.0))
println(xs)
println(is_sorted_by_key(xs, p -> p.0))
```

```output
true
[(1, x), (1, y), (2, b), (2, a)]
true
```

**Which one you want is a real question.** `sort` is faster and says nothing about equal elements;
`sort_stable` promises their order survives. That only matters for a type whose equality does not mean
identity — a record ordered on one field — and when it matters, it matters a great deal.

### Why these are written in sysl rather than calling qsort

It is the first question anybody arriving from C asks, and the answer is not that the C library is
slow.

The binding is perfectly writable, in a dozen lines, and everything it needs is in the language: the
address of a per-instantiation comparison, the address of a slice's storage, and the size of an
element. [The foreign interface](/reference/ffi/) writes exactly this one out.

What decides it is what this module **promises**. `sysl.slices` requires no capability, which is a
promise made to every machine sysl builds for — and several of those are freestanding, where there is
no C library to call at all and `qsort` is an undefined symbol at the end of somebody's link. On a
hosted machine the same promise fails more quietly: glibc's `qsort` sorts by merging into a temporary
buffer and calls `malloc` to obtain one, while Darwin's sorts in place. One source text therefore
allocates on one platform and not on the other.

**Neither fact is visible to the compiler**, because what is behind an `extern` is behind it. A
module whose whole selling point is that it needs nothing cannot offer a function whose needs are
unknowable.

Two smaller reasons stand behind that one. There is no portable **stable** sort in a C library —
`mergesort` and `heapsort` are BSD extensions, present on macOS and absent from glibc, and ISO C has
only the unstable `qsort` — so a binding could have replaced `sort` and never `sort_stable`. And a
bound comparison is an indirect call per step, where a monomorphized `[T: Ord]` body inlines the
same comparison.

## Searching a sorted slice

`binary_search` answers a **pair**: whether the value was found, and the index it is at *or would be
inserted at*.

```sysl
import sysl.slices.binary_search

var xs = [1, 3, 5, 7, 9]

val (found, at) = binary_search(xs, 5)
val (missing, where) = binary_search(xs, 4)

println(found, at)
println(missing, where)
```

```output
true 2
false 2
```

The insertion point is wanted on a miss and is the expensive half of the answer, so throwing it away
would mean computing it twice. An `Option[usize]` does exactly that; a `Result[usize, usize]` — Rust's
spelling — keeps it but calls a miss a *failure*, which it is not.

Where several elements compare equal, the answer is the index of the **first**. That makes it a
function of the values rather than of how the search happened to land, which is what lets two searches
of one slice be compared.

The slice must already be sorted by the same order you are searching with. Nothing checks it — that
would cost a linear scan on every search and defeat the point — and the answer for an unsorted slice
is unspecified rather than wrong in some particular way.

`binary_search_by` takes the comparison, exactly as the sorts' `_by` forms do, and it is the one to
reach for on a slice ordered by anything but `<` — searching with an order the slice was not sorted
by is the mistake the paragraph above describes, and it is easiest to make when the sort took a
comparison and the search did not.

`binary_search_by_key` searches a slice sorted by a key for a key. `partition_point` is the search
underneath both of them. It takes a slice in which every element that passes a test comes before
every element that fails it, and answers where the failures start. `binary_search` is
`partition_point` with the test "less than the value":

```sysl
import sysl.slices.{binary_search_by_key, partition_point}

var xs = [(1, "a"), (3, "b"), (3, "c"), (8, "d")]

println(binary_search_by_key(xs, 3, p -> p.0))
println(binary_search_by_key(xs, 5, p -> p.0))
println(partition_point(xs, p -> p.0 < 4))
```

```output
(true, 1)
(false, 3)
3
```

## Rearranging in place

Every function in this section works in the slice it is given and moves elements by **exchanging**
them. So the slice afterwards holds the same elements, in another order. An element with a
destructor is never copied and never lost.

`partition` moves the elements that pass a test to the front and answers how many passed: the index
where the two groups meet. It is **unstable**, so neither group keeps its order. `is_partitioned`
asks whether a slice is already split that way, which is what `partition_point` needs:

```sysl
import sysl.slices.{partition, is_partitioned}

var xs = [1, 2, 3, 4, 5, 6]
val evens = partition(xs, x -> x % 2 == 0)

println(evens, is_partitioned(xs, x -> x % 2 == 0))
println(xs[..<evens])
```

```output
3 true
[2, 4, 6]
```

`dedup` keeps the first element of each run of equal neighbours and answers the new length. On a
sorted slice that leaves each value once. A slice cannot shrink, so the elements taken out are still
there, from the new length on, in no particular order. A caller that owns the storage drops them,
and [`Buf.dedup()`](/library/buf/) truncates to the new length for you. `dedup_by` takes the test
for "the same", and it is asked about the last element **kept** and the next one, so a run is
measured against its first element. `dedup_by_key` compares keys:

```sysl
import sysl.slices.{dedup, dedup_by}

var xs = [1, 1, 2, 3, 3, 3, 1]
val n = dedup(xs)

println(xs[..<n])

var ys = [1, 2, 3, 4, 10]
val m = dedup_by(ys, (kept, next) -> next - kept <= 1)

println(ys[..<m])
```

```output
[1, 2, 3, 1]
[1, 3, 10]
```

`rotate_left(xs, k)` moves every element `k` places toward the front, and the first `k` wrap around
to the back. `rotate_right` moves them toward the back. Each does it with three reversals and no
storage of its own. A `k` of 0 or of the length changes nothing. A `k` past the length traps before
anything moves, as a subscript past the end does:

```sysl
import sysl.slices.{rotate_left, rotate_right}

var xs = [1, 2, 3, 4, 5]

rotate_left(xs, 2)
println(xs)
rotate_right(xs, 3)
println(xs)
```

```output
[3, 4, 5, 1, 2]
[5, 1, 2, 3, 4]
```

## Merging two sorted slices

`merge(a, b, out)` writes every element of two sorted slices into `out`, in order. As with
`sort_stable`, the caller supplies the storage. It answers `false` and writes nothing when `out` is
shorter than the two together, and it leaves any slots past them alone. Where an element of `a` and
an element of `b` tie, **`a`'s comes first**, so merging two runs of a stable sort keeps the result
stable. `merge_by` takes the order:

```sysl
import sysl.slices.merge

val a = [1, 4, 9]
val b = [2, 4, 5]
var out = [0; 7]

println(merge(a, b, out[..<5]))
println(merge(a, b, out), out)
```

```output
false
true [1, 2, 4, 4, 5, 9, 0]
```

## The least and the greatest

`min` and `max` answer the element itself, or `None` for an empty slice. `min_index` and
`max_index` answer where it is. `min` answers the **first** of several equal least elements and
`max` the **last** of several equal greatest ones, as [`Iterate`'s](/library/iter/) do. On a slice
sorted stably, then, they are its first and last elements. `max_index` answers the first, because
what it answers is a place. Each has a `_by` and a `_by_key` form:

```sysl
import sysl.slices.{min, max, min_by_key, max_by_key}

val xs = [(3, "a"), (1, "b"), (3, "c"), (1, "d")]

println(min(xs), max(xs))
println(min_by_key(xs, p -> p.0), max_by_key(xs, p -> p.0))
println(min([0][..<0]))
```

```output
Some((1, b)) Some((3, c))
Some((1, b)) Some((3, c))
None
```

## The median and the percentiles

Of a slice that is already in order, `median_sorted(xs)` answers the middle element and
`percentile_sorted(xs, p)` the `p`th percentile, each `None` for an empty slice. **The answer is
always an element of the slice**: nothing is averaged and nothing is interpolated, so neither asks
anything of the element type, and an integer has no rounding question. The median of an even count
is the **lower** of the two middle elements. A percentile is the **nearest-rank** one — the element
at rank `ceil(p / 100 · n)`, counting from 1 — so `0` is the first element, `100` the last, and
`percentile_sorted(xs, 50)` is `median_sorted(xs)`. Each is one subscript, allocates nothing, and is
what a target with no allocator calls:

```sysl
import sysl.slices.{sort, median_sorted, percentile_sorted}

var latencies = [31, 12, 250, 18, 22, 15, 19, 14, 90, 17]

sort(latencies)
println(median_sorted(latencies), percentile_sorted(latencies, 90), percentile_sorted(latencies, 99))
println(percentile_sorted(latencies, 0), percentile_sorted(latencies, 10), percentile_sorted(latencies, 11))
println(median_sorted(latencies[..<0]))
```

```output
Some(18) Some(90) Some(250)
Some(12) Some(12) Some(14)
None
```

Nothing checks that the slice is in order; the answer for an unsorted one is merely whichever
element is at that place. `p` must be within `0..100`, and a debug build stops on one that is not —
a NaN included — with `panic: percentile: p must be within 0..100` and the place of the call; a
release build holds the rank within the slice instead.

**The forms that take a slice in any order** — `median`, `percentile`, `median_by`,
`percentile_by` — sort a copy and leave the slice as it was, which takes an allocator, so they are
in [`sysl.buf`](/library/buf/#the-median-and-the-percentiles-of-a-slice-in-any-order) beside
`sorted`.

## Adding a slice up

`sum` adds every element, starting from the type's zero, and `dot` adds the products of the elements
two slices hold at the same index — over the pairs they have in common, as a zip is, so the longer
slice's tail is not read. Both take any element type with `+` and a zero (`dot` with `*` as well):

```sysl
import sysl.slices.{sum, dot}

var xs = [1.5, 2.5, 3.0, 0.25]
var ys = [2.0, 4.0, 0.5, 8.0]
var counts = [3, 1, 4]
var none: []real = []

println(sum(xs), dot(xs, ys), sum(counts), sum(none))
```

```output
7.25 16.5 8 0
```

**Over floats the order is the back end's, and the result may differ from a left-to-right sum in
the last bits.** Both are [`@reassociate`](/reference/attributes/#reassociate--float-sums-the-back-end-may-regroup)
functions, which is what lets the optimizer split the sum over the lanes of a vector register and
add them together at the end instead of making each addition wait for the one before — and in
`dot`, fuse each product into its sum where the machine has the instruction. Every partial sum above
is exact, so any grouping gives the same answer; a sum that must be the written one is a loop
written out, which keeps its order. Integers are associative already, so over them nothing changes.

## Handing a slice to C

Every binding to a C library needs a pointer to a slice's first element, because C's convention is a
pointer beside a length. `as_ptr` and `as_mut_ptr` are that, and they exist here because every binding
was otherwise writing them.

**`as_ptr` answers a `*const T`, `as_mut_ptr` a `*T`.** `as_ptr` takes a `[]const T`, so anything can
be handed to it — a string's bytes, a `val` array — and what it answers may be read through and not
written. An `extern` that only reads its buffer takes it as `*const u8` (C's `const char *`), and
`as_ptr` reaches it directly; one that writes takes a `*u8`, which only `as_mut_ptr` of a writable
slice answers.

```sysl
import sysl.slices.as_ptr

f(p: *u8) = ()

f(as_ptr("hi".bytes))
```

```error
a '*const byte' may be read through and not written, and a '*byte' is a licence to write
```

```sysl
import sysl.slices.as_ptr

var xs = [10, 20, 30]

println(*as_ptr(xs))
println(as_ptr(xs[0..<0]) == null)
```

```output
10
true
```

**An empty slice answers `null`.** An empty slice is a real input — a length of zero is a loop that
does not run — but `&xs[0]` on one is an out-of-bounds index and traps rather than yielding the
pointer C would have accepted.

The cost, said plainly: ISO C leaves passing a null pointer to `memcpy` undefined even at a length of
zero, and a small number of libraries assert non-null on entry. Every real interface takes the pair
`(null, 0)`, and the length is what says not to look — but a binding whose C asserts otherwise must
pass storage it owns rather than an empty slice.

## Placing a C struct in storage you supplied

A binding that hands C a slice to keep its state in has a second problem after the pointer: a `[]u8`
promises nothing about its own address, and the struct C is about to read wants its natural
alignment. `align_up` answers the first address at or after a pointer that a given alignment divides,
and `is_aligned` asks whether one already is. Neither needs C — an address read as a `usize` is an
ordinary conversion, and `ptr_cast` reads it back.

```sysl
import sysl.raw.ptr_cast
import sysl.slices.align_up
import sysl.slices.is_aligned
import sysl.slices.as_mut_ptr

var storage: [sizeof(u64) + alignof(u64) - 1]u8 = [0; sizeof(u64) + alignof(u64) - 1]

val state: *u64 = ptr_cast(align_up(as_mut_ptr(storage[..]), alignof(u64)))

*state = 42

println(is_aligned(state, alignof(u64)))
println(*state)
```

```output
true
42
```

The storage is over-sized by `alignment - 1`, which is the most the rounding can ever cost, so the
value fits wherever the slice happens to start. `alignof(T)` is a compile-time constant, so the call
asks for what the type wants rather than repeating a number.

**A pointer that is already aligned is answered unchanged.** On a 64-bit machine storage usually is
aligned already, which is what makes a missing call so easy to ship: it works until the day the
storage does not start on a boundary.

**`alignment` must be a power of two, and a debug build traps on one that is not.** The arithmetic
is a mask, and a mask means something only for a power of two — in a release build any other value
quietly answers an address that is aligned to nothing, exactly as it would in C.

```sysl
import sysl.slices.align_up

var storage: [16]u8 = [0; 16]

println(usize(align_up(&storage[0], 3)))
```

```output panic
panic: align_up: the alignment must be a power of two (main.sysl:5)
```

The panic names the caller's line, not the library's.

**Both take a pointer to read-only data too.** `as_ptr` answers a `*const T`, and `is_aligned` takes
one (a `*T` converts to it). `align_up` is an overload pair: a `*T` is answered as a `*T`, and a
`*const T` as a `*const T`, so the answer never gains write access the argument lacked.

```sysl
import sysl.slices.{align_up, as_ptr, is_aligned}

val xs: [4]u64 = [1, 2, 3, 4]
val p: *const u64 = as_ptr(xs[..])
val q: *const u64 = align_up(p, alignof(u64))

println(is_aligned(p, alignof(u64)), is_aligned(q, 8))
```

```output
true true
```

### Aligning an offset

The same two take an integer of any width, for an offset rather than an address — a field's place in
a layout, a section's start in an image, a length rounded up to a block. They are one overload set
with the pointer forms, so the one import brings both, and the alignment is the value's own type:

```sysl
import sysl.slices.{align_up, is_aligned}

println(align_up(13u64, 8), align_up(16u64, 8), align_up(0u64, 8))
println(align_up(u8(13), 4), align_up(u12(4000), 64))
println(is_aligned(4096u32, 4096), is_aligned(13u32, 8))
```

```output
16 16 0
16 4032
true false
```

The alignment must be a power of two here too, and a debug build traps on one that is not. **An
answer past the top of the type traps in a debug build**, because the sum the mask is applied to is
ordinary checked `+`; a release build wraps, so `align_up(u8(250), 8)` is `0` there.

```sysl
import sysl.slices.align_up

println(align_up(u8(250), 8))
```

```output trap
```

`align_down` is the other direction: the last multiple at or below the value, which never overflows.
`align_up_wrapping` is `align_up` with the sum taken by `+%`, so the answer past the top of the type
is `0` in every build rather than a trap in a debug one.

```sysl
import sysl.slices.{align_down, align_up_wrapping}

println(align_down(13u64, 8), align_down(16u64, 8), align_down(u8(255), 8))
println(align_up_wrapping(13u64, 8), align_up_wrapping(u8(250), 8))
```

```output
8 16 248
16 0
```
