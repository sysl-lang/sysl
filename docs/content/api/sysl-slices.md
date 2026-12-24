---
title: sysl.slices
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.slices
summary: "Operations over a built-in slice, and the pointer a C binding needs to hand one across."
requires: "no alloc"
---

**These are free functions over `[]T` rather than members of anything**, which is the call
`math/compare.sysl` already made for `min` and `integer.sysl` made for `gcd`. A slice is indexed by
the compiler walking to an address, so none of this goes through `Index` or `Iterate` -- those say
what indexing and walking mean for a type *someone wrote*, and a built-in has neither to offer. A
bound written on each function is also the specification: `contains` asks for `Eq` because it
compares, `max_index` asks for `Ord` because it orders, and a program with a type of its own
satisfying the bound gets these for nothing.

**Nothing here allocates and nothing here needs a capability.** The module is reachable from a
freestanding target, which is deliberate and is what keeps it usable by a C binding: `as_ptr` is
the first thing a binding reaches for, and acquiring an allocator by asking for it would be a poor
trade. Sorting is in `sort.sysl` beside this file and holds to the same rule, and so do
`median_sorted` and `percentile_sorted` in `stats.sysl`. The forms of an algorithm here that must
allocate -- a sorted copy, a median of a slice in any order -- are in `sysl.buf`.

**The byte `copy` reaches libc, and it is gated on the target rather than reaching it everywhere.**
A bare board is linked `-nostdlib` and has no `memmove` to call, so a hosted target hands the move
to libc and a freestanding one walks the elements. Nothing about what `copy` promises differs
between the two; only what it costs does.

## Index

[`INSERTION_LIMIT`](#insertion_limit) [`align_down`](#align_down) [`align_up`](#align_up) [`align_up`](#align_up-1) [`align_up`](#align_up-2) [`align_up_wrapping`](#align_up_wrapping) [`as_mut_ptr`](#as_mut_ptr) [`as_ptr`](#as_ptr) [`binary_search`](#binary_search) [`binary_search_by`](#binary_search_by) [`binary_search_by_key`](#binary_search_by_key) [`contains`](#contains) [`copy`](#copy) [`copy`](#copy-1) [`copy_exact`](#copy_exact) [`copy_exact`](#copy_exact-1) [`dedup`](#dedup) [`dedup_by`](#dedup_by) [`dedup_by_key`](#dedup_by_key) [`dot`](#dot) [`ends_with`](#ends_with) [`equal`](#equal) [`fill`](#fill) [`index_of`](#index_of) [`index_of_from`](#index_of_from) [`is_aligned`](#is_aligned) [`is_aligned`](#is_aligned-1) [`is_partitioned`](#is_partitioned) [`is_sorted`](#is_sorted) [`is_sorted_by`](#is_sorted_by) [`is_sorted_by_key`](#is_sorted_by_key) [`last_index_of`](#last_index_of) [`last_index_of_from`](#last_index_of_from) [`max`](#max) [`max_by`](#max_by) [`max_by_key`](#max_by_key) [`max_index`](#max_index) [`median_sorted`](#median_sorted) [`merge`](#merge) [`merge_by`](#merge_by) [`min`](#min) [`min_by`](#min_by) [`min_by_key`](#min_by_key) [`min_index`](#min_index) [`partition`](#partition) [`partition_point`](#partition_point) [`percentile_sorted`](#percentile_sorted) [`reverse`](#reverse) [`rotate_left`](#rotate_left) [`rotate_right`](#rotate_right) [`sort`](#sort) [`sort_by`](#sort_by) [`sort_by_key`](#sort_by_key) [`sort_stable`](#sort_stable) [`sort_stable_by`](#sort_stable_by) [`sort_stable_by_key`](#sort_stable_by_key) [`split_at`](#split_at) [`starts_with`](#starts_with) [`sum`](#sum) [`swap`](#swap) [`zeroize`](#zeroize) [`Elements`](#elements) [Elements for \[\]const E](#elements-for-const-e) [Elements for \[N\]E](#elements-for-ne)

## Constants

### `INSERTION_LIMIT`

```sysl
const INSERTION_LIMIT: usize = 16
```

Below this many elements, insertion sort. It is where the recursion bottoms out and where a simple
quadratic sort genuinely wins -- the constant factor is small and the data is in cache.

## Functions

### `align_down`

```sysl
align_down[T: Integer + Bits + BitAnd + Not](x: T, alignment: T) -> T
```

The last multiple of `alignment` at or below `x`: `align_down(13u64, 8)` is `8`.

The rounding-down twin of the integer `align_up`, for the same uses. **It never overflows**: the
answer is never above `x`. `alignment` must be a power of two, and a debug build traps on one that is
not; a release build masks with `alignment - 1` regardless, which answers nothing meaningful. A value
already aligned is answered unchanged, `0` included.

Meant for the unsigned widths; at a signed one a non-negative value answers the same way.

### `align_up`

```sysl
align_up[T](p: *T, alignment: usize) -> *T
```

The first address at or after `p` that `alignment` divides.

**This is what a binding needs to place a C struct in storage the caller supplied.** A `[]u8`
promises nothing about its own address, while the struct C is about to read wants its natural
alignment -- so a caller over-sizes its storage by `alignment - 1` and puts the state at the first
aligned address inside it. `miniz` is the package that does this, and it wrote the arithmetic in C
because a comment there says sysl has no pointer-to-integer cast. It has one: an address read as a
`usize` is an ordinary conversion (`reference/memory.md`), and reading it back is `ptr_cast`, so
this needs no C at all.

The alignment a type wants is `alignof(T)`, which is a compile-time constant, so the usual call
spells it rather than repeating a number the C header already knows.

**A pointer that is already aligned is answered unchanged**, which is what makes it safe to call
on storage that happens to be aligned already -- the common case on a 64-bit machine, and the one
that hides a missing call until the day it does not.

**`alignment` must be a power of two, and a debug build traps on one that is not.** The mask this
is computed with means something only for a power of two; any other value answers an address that
is not aligned to anything, which is what a release build does, exactly as C would. Zero is not a
power of two.

### `align_up`

```sysl
align_up[T](p: *const T, alignment: usize) -> *const T
```

`align_up` for a pointer to read-only data: a `*const T` in, a `*const T` out.

One overload set with the mutable form, so one import brings both and the argument's own type
picks: a `*T` is answered as a `*T`, a `*const T` (what `as_ptr` answers) as a `*const T`, and the
answer never gains write access it was not given. Everything else is as the mutable form says.

### `align_up`

```sysl
align_up[T: Integer + Bits + BitAnd + Not](x: T, alignment: T) -> T
```

The first multiple of `alignment` at or above `x`: `align_up(13u64, 8)` is `16`.

**The integer form of the pointer `align_up` above**, for an offset rather than an address -- a
field's place in a layout being computed, a section's start in an image being written, a length
rounded up to a block. It is one overload set with the pointer form, so one import brings both, and
the argument says which is meant. `alignment` is the value's own type, so a literal takes it.

**`alignment` must be a power of two, and a debug build traps on one that is not**, as the pointer
form does. **An answer past the top of `T` traps in a debug build** -- the sum the mask is applied to
is ordinary checked `+` -- and wraps in a release one, where `align_up(u8(250), 8)` would be `0`.
A value already aligned is answered unchanged, `0` included.

Meant for the unsigned widths; at a signed one a non-negative value answers the same way.

### `align_up_wrapping`

```sysl
align_up_wrapping[T: Integer + Bits + BitAnd + Not](x: T, alignment: T) -> T
```

`align_up` that wraps, in every build, where the plain one traps in a debug build.

The sum the mask is applied to is the wrapping `+%`, so an answer past the top of `T` is the
two's-complement result: `align_up_wrapping(u8(250), 8)` is `0`, as the release build of `align_up`
answers. Named for the library's wrapping operators (`+%`, `-%`, `*%`). For address arithmetic modulo
2^N, where a round-up that carries out of the top is meant to come back to zero.

**`alignment` must be a power of two, and a debug build traps on one that is not**, as `align_up` does.

### `as_mut_ptr`

```sysl
as_mut_ptr[T](xs: []T) -> *T
```

The same, where the caller may write through it.

Separate from `as_ptr` because `[]const T` and `[]T` are different types and the const one must not
yield a pointer something can write through. The empty case answers `null` for the same reason.

### `as_ptr`

```sysl
as_ptr[T](xs: []const T) -> *const T
```

A pointer to the first element, for handing a slice to C as the pointer-and-length pair every C
interface takes.

**It is a `*const T`**: the slice is a `[]const T`, so what it points at may be read through and
not written. An `extern` that only reads takes its buffer as `*const u8`, as C's `const char *`
does; one that writes is handed `as_mut_ptr` of a writable slice.

**This exists because every binding was writing it.** `qcbor` and `monocypher` each carried a
private copy and the QOI survey needed the same one, and each copy had to get the empty case right
on its own -- which is the case that is not obvious, and the reason this is a library function.
Both copies are gone: the two packages import this one instead, and their two hand-rolled versions
had different bugs, which is the argument for a library function in one line.

**An empty slice answers `null`.** An empty slice is a real input -- C's convention is a pointer
beside a length, and a length of zero is a loop that does not run -- but `&xs[0]` on an empty slice
is an out-of-bounds index, so it traps rather than yielding the pointer C would have accepted.

The two answers this was chosen over are both worse. A pointer to a **function-local** scratch,
which is what the hand-rolled copies return, points into a dead stack frame: safe exactly as long
as nobody reads it, and silently wrong if anything ever does. A module-level scratch fixes the
lifetime but cannot be generic, so there would have to be one per element type and nowhere to put
them.

**The cost, said here so a caller can see it:** ISO C leaves passing a null pointer to `memcpy`
undefined even at a length of zero, and a small number of libraries assert non-null on entry. Every
real interface takes the pair `(null, 0)`, and the length is what says not to look -- but a binding
whose C asserts otherwise must pass storage it owns rather than an empty slice.

### `binary_search`

```sysl
const binary_search[T: Ord](xs: []const T, x: T) -> (bool, usize)
```

Where a value is in a sorted slice, and where it would go if it is not there.

**Answers a pair rather than an `Option`, because the index is wanted either way.** A caller that
found the value wants its position; a caller that did not wants the place to insert it, which is
the expensive half of the answer and is already computed. `Option[usize]` throws that away and
`Result[usize, usize]` -- Rust's spelling -- calls a miss a failure, which it is not.

**The index of the FIRST equal element**, where the slice holds several. That makes the answer
depend on the values rather than on how the search happened to land, which is what lets two
searches of the same slice be compared.

The slice must be sorted by the same order being searched with. Nothing checks it -- that would
cost a linear scan on every search, defeating the point -- and the answer for an unsorted slice is
unspecified rather than wrong in some particular way.

### `binary_search_by`

```sysl
const binary_search_by[T](xs: []const T, x: T, lt: (T, T) -> bool) -> (bool, usize)
```

`binary_search` under the order `lt`, which must be the order the slice is sorted by: whether
an element neither below nor above `x` is present, and the index of the first such element or of
where `x` would be inserted.

### `binary_search_by_key`

```sysl
const binary_search_by_key[T, K: Ord](xs: []const T, k: K, key: T -> K) -> (bool, usize)
```

`binary_search` of a slice sorted by each element's `key`, for the key `k`: whether an element
has that key, and the index of the first that does or of where one would go.

### `contains`

```sysl
const contains[T: Eq](xs: []const T, x: T) -> bool
```

Whether the value appears at all -- `index_of` where the position is not wanted.

### `copy`

```sysl
copy[T](dst: []T, src: []const T) -> usize
```

As much of `src` as fits in `dst`, copied element by element, answering how much moved.

**This exists because every caller was writing the loop**, `Buf.extend` included -- and a loop at
a call site is both noise and slower than the platform's own move. C has `memcpy`, Rust has
`copy_from_slice` and Go has `copy` for the same reason.

**The two slices may be views of one array, and the direction is chosen from their addresses** so
that an overlap does not overwrite what has not been read yet. `usize(p)` reads an address as a
number, which is an ordinary conversion (`reference/memory.md`), so this needs nothing raw.
Overlapping is `memmove`'s guarantee rather than `memcpy`'s, and it is the right one to make: two
views into one array is an ordinary thing to have, and a silently wrong answer is not worth the
nanoseconds.

**The short answer is the point rather than a failure.** A streaming caller writes what fits and
asks again; `copy_exact` is for a caller who has already sized the destination and for whom a
mismatch is a mistake.

The declaration beside this one takes byte slices and is what a call over `[]u8` reaches, since
`reference/declarations.md § Overloading` prefers a declaration that named its parameters. That
one hands the move to `memmove`; this one cannot, because an element carrying a reference count
needs the retain and the release an assignment does, and a bitwise move would leak what the
destination held and hand the source's boxes out twice.

### `copy`

```sysl
copy(dst: []u8, src: []const u8) -> usize
```

The same over bytes, which libc moves a word at a time where a sysl loop moves one byte.

**Measured rather than assumed**: the loop above compiles to a `ldrb`/`strb` pair per element at
the default optimization, because the destination's bounds check survives inside the body and
stops the optimizer recognising the idiom. `sysl.io.find_byte` reaches `memchr` for exactly this
reason and says so.

A byte carries no count, so the bitwise move the generic form must not make is the right one
here. `memmove` rather than `memcpy`, for the overlap the other declaration promises.

**A FREESTANDING TARGET WALKS THE ELEMENTS INSTEAD, because there is nothing to call.** A bare
board is linked `-nostdlib`, so a `memmove` reached from here is an undefined symbol at the link
-- and this module is one a board reaches, `sysl.harness` being written for exactly that. The
declaration stays either way, so a caller writes one thing and a program's own targets decide what
it costs.

The gate is `freestanding` rather than anything finer, and that is deliberately conservative: a
board with an SDK usually *does* have a libc -- the Pico's newlib defines `__aeabi_memmove` -- but
whether one is on the link line is the application's to decide and not something the library can
read. Being wrong in this direction costs a loop; being wrong in the other costs a build.

### `copy_exact`

```sysl
copy_exact[T](dst: []T, src: []const T) -> bool
```

The whole of `src` copied, or nothing at all -- `true` when it fitted.

**The question `copy` does not answer.** A caller who sized the destination once and is filling it
has a bug rather than a state when the source is too long, and reading a returned count back
against `src.len` at every call is the check this is instead.

**A destination LARGER than the source is a fit**, where Rust's `copy_from_slice` asks for equal
lengths. A buffer sized once and written into in runs is the ordinary caller, and refusing that
would send them back to `copy` for a question they were not asking.

### `copy_exact`

```sysl
copy_exact(dst: []u8, src: []const u8) -> bool
```

The same over bytes, reaching `memmove` through the byte `copy` beside it.

### `dedup`

```sysl
const dedup[T: Eq](xs: []T) -> usize
```

Each run of equal adjacent elements cut to its first, in place, answering the new length: the
elements kept are `xs[..<n]`, in the order they had. On a sorted slice that leaves each value
once. **The slots from `n` on hold the elements taken out**, in no particular order -- a caller
that owns the storage drops them (`Buf.dedup()` truncates to `n`).

### `dedup_by`

```sysl
const dedup_by[T](xs: []T, same: (T, T) -> bool) -> usize
```

`dedup` with `same` saying whether two elements are repeats. It is asked of the last element
kept and the next one along, in that order, so a run is measured against its first element.

### `dedup_by_key`

```sysl
const dedup_by_key[T, K: Eq](xs: []T, key: T -> K) -> usize
```

`dedup` of the runs whose elements have equal keys.

### `dot`

```sysl
const dot[T: Add + Mul + Zero](a: []const T, b: []const T) -> T
```

The sum of the products of the elements the two slices have at the same index -- over the pairs
they have in common, as a zip is, so the longer slice's tail is not read.

Over floats it is `@reassociate` as `sum` is, and each product meets its sum as one fused
multiply-add where the machine has one: the result may differ from the left-to-right
`a[0] * b[0] + a[1] * b[1] + …` in the last bits.

### `ends_with`

```sysl
const ends_with[T: Eq](xs: []const T, suffix: []const T) -> bool
```

Whether the slice ends with the given elements.

### `equal`

```sysl
const equal[T: Eq](a: []const T, b: []const T) -> bool
```

Whether two slices have the same length and the same elements in the same order.

The length test comes first and is what makes the common refusal cost nothing.

### `fill`

```sysl
const fill[T](xs: []T, v: T)
```

Every element set to one value.

### `index_of`

```sysl
const index_of[T: Eq](xs: []const T, x: T) -> Option[usize]
```

Where a value first appears, or `None`.

**`Option[usize]` rather than a sentinel index.** A library answering `-1` for absence hands back a
number that indexes when it should not, and `usize` has no negative to spare in any case. The
absence is in the type, where a caller has to look at it.

### `index_of_from`

```sysl
const index_of_from[T: Eq](xs: []const T, x: T, from: usize) -> Option[usize]
```

The same search begun part-way along, which is what walks every occurrence without cutting the
slice up: `index_of_from(xs, x, k + 1)` is the next one after `k`.

**`from` names a place to START, and the answer is an index into the WHOLE slice** -- so it is
`index_of(xs[from..], x)` with `from` added back on. `sysl.text`'s `Search` reads its own `_from`
members the same way, and this is the pair that made the rule worth stating in both places.

**A `from` past the end answers `None` rather than trapping**, which is what makes the `k + 1`
above safe to write at the last element without a bound test of its own.

### `is_aligned`

```sysl
is_aligned[T](p: *const T, alignment: usize) -> bool
```

Whether an address is already a multiple of `alignment`.

The question `align_up` answers by construction, asked on its own -- for an assertion in a binding's
raw layer, or to find out whether over-sizing the storage was needed at all. **A power of two is
assumed here too**, though this one is a remainder rather than a mask, so a value that is not one
answers a real question about divisibility rather than nonsense.

**It takes a `*const T`, which a `*T` converts to**, so a pointer to read-only data (`as_ptr`) and a
mutable one are both asked the same way.

### `is_aligned`

```sysl
is_aligned[T: Integer](x: T, alignment: T) -> bool
```

Whether `x` is already a multiple of `alignment` -- the integer form's question, asked on its own.

A remainder like the pointer form, so it answers a real divisibility question at any non-zero
`alignment`; a zero one traps, as `%` does.

### `is_partitioned`

```sysl
const is_partitioned[T](xs: []const T, p: T -> bool) -> bool
```

Whether every element for which `p` answers `true` comes before every element for which it
answers `false` -- what `partition` leaves, and what `partition_point` asks of its slice. An empty
slice is partitioned, and so is one whose elements all answer alike.

### `is_sorted`

```sysl
const is_sorted[T: Ord](xs: []const T) -> bool
```

Whether the slice is already in order. Worth having on its own, and it is also the sorts' own
postcondition, which is what the tests assert against.

### `is_sorted_by`

```sysl
const is_sorted_by[T](xs: []const T, lt: (T, T) -> bool) -> bool
```

`is_sorted` under the order `lt`: true when no element is `lt` the one before it, so a run of
equal elements counts as in order. An empty slice and a slice of one are sorted.

### `is_sorted_by_key`

```sysl
const is_sorted_by_key[T, K: Ord](xs: []const T, key: T -> K) -> bool
```

Whether the elements' keys are in order: no key less than the one before it.

### `last_index_of`

```sysl
const last_index_of[T: Eq](xs: []const T, x: T) -> Option[usize]
```

Where a value last appears, or `None`. Walks down from the end, so it stops at the first match
rather than scanning the whole slice to keep the latest one.

### `last_index_of_from`

```sysl
const last_index_of_from[T: Eq](xs: []const T, x: T, from: usize) -> Option[usize]
```

The last occurrence at or after `from` -- the backward search over the same suffix
`index_of_from` takes, rather than a search running downwards from `from`. So the two agree on
which elements are being looked at and disagree only on which end they answer from, and a `from`
past the end answers `None` from either.

### `max`

```sysl
const max[T: Ord](xs: []const T) -> Option[T]
```

The greatest element, or `None`; **the last** of several equal ones, as `Iterate.max` answers, so
the `min` and `max` of a slice sorted stably are its first and last elements. (`max_index` answers
the first, which is a place rather than a value.)

### `max_by`

```sysl
const max_by[T](xs: []const T, lt: (T, T) -> bool) -> Option[T]
```

The greatest element under `lt`; the last of several equal ones.

### `max_by_key`

```sysl
const max_by_key[T, K: Ord](xs: []const T, key: T -> K) -> Option[T]
```

The element whose `key` is greatest; the last of several equal ones.

### `max_index`

```sysl
const max_index[T: Ord](xs: []const T) -> Option[usize]
```

Where the largest element is, or `None`. Ties go to the first, as above -- written `xs[best] <
xs[i]` rather than `xs[i] > xs[best]` so that an equal element does not displace the one already
held.

### `median_sorted`

```sysl
const median_sorted[T](xs: []const T) -> Option[T]
```

The middle element of a slice that is already in order, or `None` for an empty one.

**For an even count it is the LOWER middle element**: of `[1, 2, 3, 4]` it is `2`. The answer is
always an element of the slice and never an average of two, which is what lets this work for any
element type, and for an integer without a rounding question.

One subscript and no allocation. The slice must be in order already -- nothing checks it, and the
answer for an unsorted slice is merely whichever element is in the middle. A slice in any order
has `sysl.buf.median`, which sorts a copy.

### `merge`

```sysl
const merge[T: Ord](a: []const T, b: []const T, out: []T) -> bool
```

Two sorted slices merged into `out`, which the caller supplies: every element of both, in order,
written to `out[0..<a.len + b.len]`. **Where an element of `a` and one of `b` tie, `a`'s comes
first**, so merging two runs of a stable sort keeps it stable.

Answers `false` and writes nothing when `out` is shorter than `a.len + b.len`; slots past that
length are left as they were. `out` must not overlap `a` or `b`.

### `merge_by`

```sysl
const merge_by[T](a: []const T, b: []const T, out: []T, lt: (T, T) -> bool) -> bool
```

`merge` under the order `lt`.

### `min`

```sysl
const min[T: Ord](xs: []const T) -> Option[T]
```

The least element, or `None` for an empty slice; **the first** of several equal ones. The value
where `min_index` answers its place, and the answer `xs.iter().min()` gives.

### `min_by`

```sysl
const min_by[T](xs: []const T, lt: (T, T) -> bool) -> Option[T]
```

The least element under `lt`; the first of several equal ones.

### `min_by_key`

```sysl
const min_by_key[T, K: Ord](xs: []const T, key: T -> K) -> Option[T]
```

The element whose `key` is least; the first of several equal ones.

### `min_index`

```sysl
const min_index[T: Ord](xs: []const T) -> Option[usize]
```

Where the smallest element is, or `None` for an empty slice.

**The index rather than the value**, because the index answers both questions: an element is one
subscript away, and a caller that wanted to *modify* the extreme element could not have got there
from a copy. Ties go to the **first**, which is the same choice `min` makes and for the same
reason: for a type whose equality does not mean identity, which of two indistinguishable values
comes back is something a caller can observe.

### `partition`

```sysl
const partition[T](xs: []T, p: T -> bool) -> usize
```

The elements for which `p` answers `true` moved before those for which it answers `false`, in
place, answering how many answered `true` -- the index of the split. **Unstable**: neither side
keeps the order it had. `p` is asked once per element.

### `partition_point`

```sysl
const partition_point[T](xs: []const T, p: T -> bool) -> usize
```

The index of the first element for which `p` is false, in a slice **partitioned** by `p`: every
element answering `true` before every element answering `false`. That is the index of the split,
`xs.len` when every element answers `true`, and 0 when none does. It asks `p` O(log n) times.

`binary_search` is this with `p` asking "less than the value". Nothing checks that the slice is
partitioned; the answer for one that is not is some index in `0..=xs.len`.

### `percentile_sorted`

```sysl
const percentile_sorted[T](xs: []const T, p: real) -> Option[T]
```

The `p`th percentile of a slice that is already in order, by the **nearest-rank** rule, or `None`
for an empty one.

The answer is the element at rank `ceil(p / 100 · n)`, counting from 1 and held within `1..n`:
the least element at or below which at least `p` percent of the slice lies. So `p` of `0` is the
first element, `100` the last, and `50` exactly what `median_sorted` answers. Of four elements,
`25` is the first and `26` the second. It is always an element, never a value between two.

**`p` must be within `0..100`, and a debug build traps on one that is not** -- a NaN included. A
release build holds the rank within the slice instead, so a `p` below the range answers the first
element and one above it the last.

One subscript and no allocation; the slice must be in order already, and nothing checks it. A
slice in any order has `sysl.buf.percentile`, which sorts a copy.

### `reverse`

```sysl
const reverse[T](xs: []T)
```

The elements in the opposite order, in place.

Walks from both ends toward the middle, so each element is written once and an odd middle element
is left alone rather than swapped with itself.

**A slice of 8-, 16-, 32- or 64-bit integers moves a vector register's worth from each end at a
time**, turning each block's lanes around on the way, and finishes the middle one element at a
time. LLVM leaves a two-ended swap scalar at every element type -- clang does the same with the C
loop -- so the blocks are written out rather than left to the optimiser. They start at 64 bytes,
where the block loop runs at least twice; a shorter slice costs less by elements than the blocks'
setup saves. Every other element type takes the element loop, a counted one included, so what is
written and in what order is the same as before for it. The answer is the same either way, and
both paths fold where a constant asks for one.

### `rotate_left`

```sysl
const rotate_left[T](xs: []T, k: usize)
```

The elements turned `k` places toward the front, in place: what was at `k` is at 0, and the first
`k` elements are at the end in the order they had. `k` may be 0 or `xs.len`, which change nothing;
a `k` past the length traps, as a subscript past the end does.

**Three reversals**: each half turned around, then the whole. Every element is written twice and
nothing needs storage of its own.

### `rotate_right`

```sysl
const rotate_right[T](xs: []T, k: usize)
```

The elements turned `k` places toward the back: what was at `xs.len - k` is at 0, and the last
`k` elements are at the front in the order they had. `k` past the length traps, as in
`rotate_left`. The same three reversals, the whole first.

### `sort`

```sysl
const sort[T: Ord](xs: []T)
```

The slice in order, in place, using no extra storage.

**Introsort**: quicksort for the general case, insertion sort for the small one, and heapsort once
the recursion has gone deeper than a well-behaved input ever would. The last of those is what holds
the worst case at O(n log n) -- a plain quicksort degrades to O(n²) on input chosen to defeat its
pivot, and a library sort must not have an input that makes it quadratic.

**Equal elements may come back in any order.** That is what "unstable" means and it is only
observable for a type whose equality does not mean identity -- a record ordered on one field. A
caller who cares wants `sort_stable`, which says so in its name.

### `sort_by`

```sysl
const sort_by[T](xs: []T, lt: (T, T) -> bool)
```

`sort` under the order `lt`, which must be a strict weak order (`lt(a, a)` false): in place, using
no extra storage, with the same O(n log n) worst case and the same freedom over equal elements.

### `sort_by_key`

```sysl
const sort_by_key[T, K: Ord](xs: []T, key: T -> K)
```

The slice in order of each element's `key`, in place and unstable, as `sort` is. The key is
worked out at every comparison rather than once per element: nothing here may allocate the room a
table of keys would take, so a key that is costly to compute wants `sort_by` over stored keys.

### `sort_stable`

```sysl
const sort_stable[T: Ord](xs: []T, scratch: []T) -> bool
```

The slice in order, with equal elements left in the order they were given, merged through storage
the caller supplies.

Answers `false` and changes nothing when the scratch is shorter than the slice, which is the one
way it can refuse. `scratch` needs `xs.len` elements; anything beyond that is ignored.

**Bottom-up rather than recursive.** The passes double in width -- 1, 2, 4, 8 -- merging adjacent
runs, so there is no recursion and the stack does not grow at all. A top-down merge sort would add
O(log n) frames for the same result.

### `sort_stable_by`

```sysl
const sort_stable_by[T](xs: []T, scratch: []T, lt: (T, T) -> bool) -> bool
```

`sort_stable` under the order `lt`: elements neither of which is `lt` the other keep the order
they were given. Answers false, leaving `xs` untouched, when `scratch` is shorter than `xs`.

### `sort_stable_by_key`

```sysl
const sort_stable_by_key[T, K: Ord](xs: []T, scratch: []T, key: T -> K) -> bool
```

`sort_stable` in order of each element's `key`: elements whose keys tie keep the order they were
given in. `false`, with nothing changed, when `scratch` is shorter than `xs`.

### `split_at`

```sysl
split_at[T](xs: []T, n: usize) -> ([]T, []T)
```

The slice cut in two at `n`: its first `n` elements, and the rest. A cut past the end traps, as
any other slice bound does.

**The two pieces never share an element, and the signature says so** --
`@disjoint(result.0, result.1)`, which the compiler checks against the body rather than taking on
trust. A caller may write through each piece independently, hand them to a function `@disjoint`
over two parameters, or cut each again, which is how a recursive halving reaches every element
exactly once.

### `starts_with`

```sysl
const starts_with[T: Eq](xs: []const T, prefix: []const T) -> bool
```

Whether the slice begins with the given elements. An empty prefix is a prefix of everything, which
falls out of the loop rather than being decided here.

### `sum`

```sysl
const sum[T: Add + Zero](xs: []const T) -> T
```

Every element added together, starting from `T.zero()` -- which is what an empty slice answers.

**Over floats the order is the back end's: the result may differ from a left-to-right sum in the
last bits.** The function is `@reassociate`, so the optimizer may split the sum over several
accumulators, held in vector registers, and add them together at the end -- which is what lets the
additions overlap instead of each waiting for the one before. A sum that must be the written one
is a loop written out.
Integers are associative already, so over them nothing changes.

### `swap`

```sysl
const swap[T](xs: []T, i: usize, j: usize)
```

Two elements exchanged, in place.

Out-of-range indices trap, as any other subscript does: this is an operation on storage the caller
named, and inventing an answer for an index that is not there would hide the caller's own mistake.

### `zeroize`

```sysl
zeroize[T: Integer](xs: []volatile T)
```

Every element set to zero, in a way the optimizer may not remove.

**This is for secrets** -- a key, a password, a session token, a cipher's key schedule -- whose
buffer is about to be dropped or reused. A `fill(buf, 0)` of a buffer nothing reads afterwards is a
dead store, and at `-O2` it is deleted, leaving the secret in memory for the next owner of the
page. Here every store is through a `[]volatile T`, and a volatile store is an effect: it is
emitted, once, in order, whether or not anything reads the element again.

**Any integer element**: a `[]u8` of key bytes and a `[]u32` of round keys are both cleared at
their own width, `T` read off the argument. A view is passed as it stands, since it widens to a
view of the same elements as `volatile`, never the other way round; an array is passed as its
whole view. A read-only view (`[]const u8`, a `val` array, a string's bytes) is refused, since
this writes.

It costs one store per element, which is what makes it unremovable; it is not a fast way to clear
memory that holds nothing secret -- that is `fill`. It says nothing about copies the program made
elsewhere, a register that still holds a value, or a page the system swapped out.

## Traits

### `Elements`

```sysl
trait Elements[T]
    contains(self, x: T) -> bool
    index_of(self, x: T) -> Option[usize]
    last_index_of(self, x: T) -> Option[usize]
    starts_with(self, prefix: []const T) -> bool
    ends_with(self, suffix: []const T) -> bool
```

The questions a slice or an array answers about the values it holds, for an element type with
`==` -- the functions above, asked as members: `xs.contains(x)` is `contains(xs, x)`. A `Buf` answers
the same five under the same names, so a buffer and the view it holds read alike.

**On a `[]const u8` these join `sysl.text`'s `Search`**, which searches for a run of bytes: a
type's members are one set whoever wrote them (`reference/traits.md § A shape and a type of that
shape`), so `bytes.contains(u8('b'))` reaches the element and `bytes.contains("bc".bytes)` the run.
`starts_with` and `ends_with` take the same `[]const u8` from both, and there the byte search's own
members answer, the written-out type hiding the shape at the same parameters.

| Member | Signature | Description |
|---|---|---|
| `contains` | `contains(self, x: T) -> bool` | Whether `x` is one of the elements. |
| `index_of` | `index_of(self, x: T) -> Option[usize]` | The index of the first element equal to `x`, or `None` when there is none. |
| `last_index_of` | `last_index_of(self, x: T) -> Option[usize]` | The index of the last element equal to `x`, or `None` when there is none. |
| `starts_with` | `starts_with(self, prefix: []const T) -> bool` | Whether the elements begin with `prefix`. |
| `ends_with` | `ends_with(self, suffix: []const T) -> bool` | Whether the elements end with `suffix`. |

## Implementations

### Elements for \[\]const E

```sysl
impl[E: Eq] Elements[E] for []const E
```

Written for `[]const E`, so a `[]E` reaches it too: a writable view is accepted wherever a
read-only one is wanted, and nothing here writes.

### Elements for \[N\]E

```sysl
impl[const N: usize, E: Eq] Elements[E] for [N]E
```

An array answers through the view of its whole length, as `Sequence` does.
