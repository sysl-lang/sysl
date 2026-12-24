---
title: sysl.buf
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.buf
summary: "The growable sequence and the sink built on it."
---

A module of its own because nothing in the language reaches either: an array literal makes a `[]T`
and a `for` walks whatever implements `Iterate`, so a program that wants a sequence that grows is
asking for one, and asks with an `import`. What renders into a buffer without a program naming a
sink is `x.to_string()`, and that goes through storage the compiler lays out rather than through
`ByteSink` -- which is why the sink can sit here beside the buffer it wraps.

## Index

[`aligned`](#aligned) [`buf`](#buf) [`buf_filled`](#buf_filled) [`buf_with_capacity`](#buf_with_capacity) [`buffer`](#buffer) [`byte_sink`](#byte_sink) [`median`](#median) [`median_by`](#median_by) [`percentile`](#percentile) [`percentile_by`](#percentile_by) [`sorted`](#sorted) [`try_buf`](#try_buf) [`try_buf_filled`](#try_buf_filled) [`try_buf_with_capacity`](#try_buf_with_capacity) [`Buf`](#buf-1) [`ByteSink`](#bytesink) [`Frozen`](#frozen) [`FrozenWalk`](#frozenwalk) [`Buffer`](#buffer-1) [Buf\[T\]](#buft) [Buf\[T\]](#buft-1) [Buf\[T\]](#buft-2) [Buf\[T\]](#buft-3) [Debug for Buf\[T\]](#debug-for-buft) [Debug for Frozen\[T\]](#debug-for-frozent) [Display for Buf\[T\]](#display-for-buft) [Display for ByteSink](#display-for-bytesink) [Display for Frozen\[T\]](#display-for-frozent) [Display for FrozenWalk\[T\]](#display-for-frozenwalkt) [Drop for Frozen\[T\]](#drop-for-frozent) [Eq for Buf\[T\]](#eq-for-buft) [Eq for Frozen\[T\]](#eq-for-frozent) [Fallible for ByteSink](#fallible-for-bytesink) [FromIter for Buf\[T\]](#fromiter-for-buft) [Hash for Buf\[T\]](#hash-for-buft) [Hash for Frozen\[T\]](#hash-for-frozent) [Index for Buf\[T\]](#index-for-buft) [Index for Frozen\[T\]](#index-for-frozent) [IndexPlace for Buf\[T\]](#indexplace-for-buft) [IndexSet for Buf\[T\]](#indexset-for-buft) [Iterable for Buf\[T\]](#iterable-for-buft) [Iterate for FrozenWalk\[T\]](#iterate-for-frozenwalkt) [Walk for Buf\[T\]](#walk-for-buft) [Walk for Frozen\[T\]](#walk-for-frozent) [Writer for ByteSink](#writer-for-bytesink)

## Functions

### `aligned`

```sysl
aligned[T: AnyBits](n: usize, alignment: usize) -> []T
```

Storage for `n` elements whose first element is on an `alignment`-byte boundary, every byte zero --
what a SIMD loop or a cache-line-sized block wants of a buffer whose length is known only while
running. A `[0; n]` slice promises the allocator's boundary and no more (sixteen bytes on a 64-bit
host), and a type's `@align` fixes the boundary at compile time; this is the runtime-sized form.

**It is an ordinary `[]T`**: the slice is a view into storage `alignment` elements longer than
asked for, and it keeps that storage alive, so the whole block goes back when the last view of it
is gone -- nothing is freed by hand. Elements are `AnyBits` because zero bytes must be a value.
`n` of zero answers an empty slice.

**`alignment` must be a power of two**, and the element size must be able to reach it: a type of 12
bytes has no element boundary at 64 from an address that is only 4-aligned, so the call traps
rather than answering a slice off its boundary. Sizes that are a power of two always reach it.

### `buf`

```sysl
const buf[T]() -> Buf[T]
```

An empty buffer with no element storage until the first push. `buffer()` is the same under a longer
name, and `buf_with_capacity` reserves room up front.

### `buf_filled`

```sysl
const buf_filled[T](n: usize, value: T) -> Buf[T]
```

A buffer of `n` elements, every one of them `value` -- what a RAM disk, a frame buffer or a table
of counters starts as. The storage is sized to `n` once and each slot is filled in place, so it
costs one allocation and `n` stores rather than the doublings of a `push` loop.

**Every element is a copy of `value`**, the way any assignment copies: a plain value is repeated,
and a counted one is shared -- `n` elements naming one object, holding `n` counts of it.

### `buf_with_capacity`

```sysl
const buf_with_capacity[T](n: usize, fill: T) -> Buf[T]
```

A buffer that has already been given room for `n` elements, for a caller that knows roughly how
many are coming. What it saves is the reallocation-and-copy at each doubling on the way up, which
is the one cost a growable sequence has that an exactly-sized array does not.

**`fill` is not stored anywhere.** The slots start out empty (`slot_storage`), so a counted `fill`
is not kept alive by the room it would once have been repeated into. The parameter stays because
callers write it, and because it is what lets a call say the element type without brackets.

### `buffer`

```sysl
const buffer[T]() -> Buf[T]
```

`buffer()` is `buf()` under its longer name.

### `byte_sink`

```sysl
byte_sink() -> ByteSink
```

A `ByteSink` over a fresh empty buffer; what is written to it is gathered and read back with
`text`.

### `median`

```sysl
median[T: Ord](xs: []const T) -> Option[T]
```

The middle element of a slice in any order, or `None` for an empty one. **For an even count it is
the LOWER middle element**, so the answer is always an element of the slice and never an average
of two: `median([4, 1, 3, 2])` is `Some(2)`. That is what lets it work for any ordered type, and
for an integer without a rounding question.

**`xs` is left as it was.** A copy is sorted, which is one allocation of the slice's size, given
back before this answers. The allocating form of `slices.median_sorted`, which reads a slice
already in order and allocates nothing.

**A float is not `Ord`**, so a float slice takes `median_by` with the order it means, or is a
`[]Total[real]`, which is `Ord`.

### `median_by`

```sysl
median_by[T](xs: []const T, lt: (T, T) -> bool) -> Option[T]
```

`median` under a comparison the caller gives, which is the form a float slice takes: a float is
not `Ord`, and `median_by(xs, (a, b) -> a.total_lt(b))` orders it by IEEE totalOrder, a NaN placed
where that order puts it (negative ones before everything, positive ones after).

**The copy is not sorted stably**: where `lt` holds several elements equal, which of them is
answered is not promised.

### `percentile`

```sysl
percentile[T: Ord](xs: []const T, p: real) -> Option[T]
```

The `p`th percentile of a slice in any order, by the **nearest-rank** rule, or `None` for an
empty one: the element at rank `ceil(p / 100 · n)`, counting from 1. So `0` is the least element,
`100` the greatest, and `percentile(xs, 50)` is `median(xs)`; of four elements, `25` is the first
and `26` the second. It is always an element, never a value between two.

**`p` must be within `0..100`, and a debug build traps on one that is not** -- a NaN included --
whether or not the slice is empty. A release build holds the rank within the slice instead.

**`xs` is left as it was.** A copy is sorted, which is one allocation of the slice's size, given
back before this answers. Several percentiles of one slice are cheaper as one sort and
`slices.percentile_sorted` for each.

### `percentile_by`

```sysl
percentile_by[T](xs: []const T, p: real, lt: (T, T) -> bool) -> Option[T]
```

`percentile` under a comparison the caller gives -- the form a float slice takes, as `median_by`
is, and with the same unstable sort of the copy.

### `sorted`

```sysl
const sorted[T: Ord](xs: []const T) -> []T
```

A sorted copy of `xs`, in storage of its own, with `xs` left as it was. **Stable**: equal
elements keep the order they had in `xs`. The allocating form of `slices.sort_stable`, which sorts
in place through scratch the caller gives.

### `try_buf`

```sysl
try_buf[T]() -> Result[Buf[T], AllocError]
```

`buf()`, answering `AllocError` where the heap refused the box every handle shares.

### `try_buf_filled`

```sysl
try_buf_filled[T](n: usize, value: T) -> Result[Buf[T], AllocError]
```

`buf_filled(n, value)`, answering `AllocError` as `try_buf_with_capacity` does.

### `try_buf_with_capacity`

```sysl
try_buf_with_capacity[T](n: usize, fill: T) -> Result[Buf[T], AllocError]
```

`buf_with_capacity(n, fill)`, answering `AllocError` where the heap refused the storage or the
box -- with neither left allocated -- and `CapacityOverflow` where `n` elements do not fit in a
`usize` of bytes.

## Types

### `Buf`

```sysl
struct Buf[T]
    private core: &BufCore[T]
```

A sequence that grows, and the name every holder of it shares.

**A `Buf` is a reference, the way a collection is in most languages a program will have met.**
Assigning one, passing it, capturing it in a closure, keeping it in a struct and reading it back
out of another container all hand over a second name for the *same* buffer, so a push through any
of them is seen through every other -- `Buf[Buf[int]]` included, where `outer[0].push(x)`
grows the inner buffer the outer one holds. A program that wants a second buffer asks for one with
`buf()` and fills it.

What it holds is one counted reference to a `BufCore`, which carries the storage, the count and
the clause tying them together; every member here delegates to it. So the price of sharing is one
load per access and one allocation per buffer made, and `push` keeps the shape that lets a caller
absorb it -- marked `@inline` here as on the core, so a push through the handle is still a store.
The elements are let go of when the *last* name for the buffer dies, or earlier, by `pop`,
`truncate`, `clear` and `remove`, exactly as before.

**It has no zero value.** A buffer is a box, and a box is made by somebody, so `var b: Buf[int]`
with nothing after it is refused -- write `= buf()`.

**A `Buf` in storage the program zeroed itself is EMPTY until it is assigned.** A `calloc`ed block,
a collector's arena or any other memory the language did not initialise holds a handle naming no
buffer at all. Every reader answers as an empty buffer does -- `len()` is 0, `view()` is empty,
`at` reports the index past the end, `for` visits nothing, `copy()` makes a fresh empty buffer --
and assigning `buf()` into it gives it storage. What cannot work is growing it in place: a member
that adds an element (`push`, `extend`, `insert`) is handed the handle by value and has nowhere to
put a buffer it made, so it panics, saying so, rather than adding to nothing.

**`release()` is the way back to that state without allocating**: it lets go of this name's share
of the buffer -- the elements go when the last name does -- and leaves the handle naming nothing,
as zeroed storage does. It is what a finalizer for raw storage calls, where assigning `buf()` would
make a fresh buffer that is lost when the storage is freed.

The bounds-checked members trap rather than returning an `Option`, as an array's subscript does --
an index past the end is a mistake in the program, not a value it meant to handle -- while `pop`
returns one, because taking from an empty sequence is a question a caller asks on purpose. The
report is an array's (`index 5 out of bounds for length 3`, through `sysl_bounds_fail`), without
the caller's line.

| Member | Signature | Description |
|---|---|---|
| `elems` | `elems -> []T` | The storage, spare capacity included -- for a reader that wants the address of an element, as `&b.elems[i]` is. |
| `count` | `count -> usize` | How many elements there are -- `len()` under the name the field had. |
| `len` | `const len(self) -> usize` | How many elements there are; zero for a buffer that has never been given storage. |
| `cap` | `const cap(self) -> usize` | How many elements the storage holds before a push must grow it; zero for a buffer with none. |
| `is_empty` | `const is_empty(self) -> bool` | Whether there are no elements. |
| `get` | `const get[I: Integer](self, i: I) -> Option[T]` | The element at `i`, or `None` where there is none -- `i` at or past the length, or negative. |
| `get_unchecked` | `const get_unchecked(self, i: usize) -> T` | `b[i]` and `b[i] = v` with no bounds check: the element at `i`, read or written where it lives, with nothing comparing `i` to the count. |
| `set_unchecked` | `const set_unchecked(self, i: usize, v: T)` |  |
| `push` | `const push(self, v: T)` | An element added at the end, growing the storage when it is full -- constant time amortized. |
| `extend` | `const extend(self, xs: []const T)` | Every element of `xs` added at the end, in order, growing the storage once as needed. |
| `pop` | `const pop(self) -> Option[T]` | The last element removed and returned, or `None` where there are none. |
| `truncate` | `const truncate(self, n: usize)` | The elements from `n` on given up; a no-op where `n` is at or past `len()`. |
| `clear` | `const clear(self)` | Every element given up. |
| `insert` | `const insert(self, i: usize, v: T)` | `v` put at `i`, everything from there on moved up one. |
| `reserve` | `const reserve(self, more: usize)` | Room for at least `more` elements past `len()`, so that many pushes -- or that many slots written through `spare()` -- need no growth. |
| `resize` | `const resize(self, n: usize, value: T)` | The buffer made `n` long: grown with copies of `value`, or cut to its first `n` with the rest given up, exactly as `truncate` gives them up, so a `Drop` element's destructor runs for each one cut. |
| `try_resize` | `try_resize(self, n: usize, value: T) -> Result[unit, AllocError]` | `resize`, answering `AllocError` where growing needed storage the heap refused -- the buffer then holds what it held and `value` is not kept. |
| `try_push` | `try_push(self, v: T) -> Result[unit, AllocError]` | `push`, answering `AllocError` where the storage had to grow and the heap refused it -- the buffer then holds what it held, and `v` is not kept. |
| `try_extend` | `try_extend(self, xs: []const T) -> Result[unit, AllocError]` | `extend`, answering `AllocError` -- `CapacityOverflow` where the count plus the run passes the largest size -- with nothing appended where it does. |
| `try_insert` | `try_insert(self, i: usize, v: T) -> Result[unit, AllocError]` | `insert`, answering `AllocError` where the storage had to grow; an index past `len()` still traps, as it does in `insert`. |
| `try_reserve` | `try_reserve(self, more: usize) -> Result[unit, AllocError]` | `reserve`, answering `AllocError`: `CapacityOverflow` where `len() + more` passes the largest size, `OutOfMemory` where the heap refused the storage. |
| `remove` | `const remove(self, i: usize) -> T` | The element at `i` taken out and returned, everything after it moved down one so the order of the rest is kept. |
| `swap_remove` | `const swap_remove(self, i: usize) -> T` | The element at `i`, taken out by moving the last element into its place: constant time where `remove` shifts everything after `i`, and the order of the rest is not kept. |
| `copy` | `const copy(self) -> Buf[T]` | A second buffer holding the same elements, sized to them -- the one way to get a buffer that is not this one, every other way of handing a `Buf` on handing on this one. |
| `try_copy` | `try_copy(self) -> Result[Buf[T], AllocError]` | `copy`, answering `AllocError` where the heap refused the second buffer or its storage, with nothing of either left allocated. |
| `freeze` | `const freeze(self) -> &Frozen[T]` | The elements, frozen: a `&Frozen[T]` nothing writes, and this buffer -- through this name and every other -- left empty (`Frozen`). |
| `view` | `const view(self) -> []const T` | The elements as a read-only slice, which is what everything reading a `Buf` in bulk goes through. |
| `view_mut` | `view_mut(*self) -> []T` | The elements as a slice that may be written, the same storage `view()` gives -- so a write through it is seen through the buffer. |
| `into_view` | `const into_view(self) -> []T` | The buffer given up and its elements handed over as an owned slice: for a function that builds a local buffer and returns what it holds. |
| `release` | `release(*self)` | This name's share of the buffer given back, and the handle left naming nothing -- the state zeroed storage starts in, where every reader answers as an empty buffer does. |

### `ByteSink`

```sysl
struct ByteSink
    bytes: &Buf[u8]
```

A writer that gathers, and the reason it is supplied rather than left to each program is the rule
that a specifier describes the field the *whole* value occupies (`library/core.md § A specifier
is the whole value's field`): an implementation rendering more than one part has to gather them
before it can pad what they came to, and gathering needs somewhere to put them.

It is one of the library's two writers; the other is `Stdout`, in the standard module, which
stands for standard output and holds no state at all.

| Member | Signature | Description |
|---|---|---|
| `text` | `text(self) -> []u8` | What was written so far, a view of the sink's storage. |

### `Frozen`

```sysl
struct Frozen[T]
    private owner: usize
    private data: *T
    private n: usize
```

A buffer that will never change again.

`Buf.freeze()` makes one: it takes the buffer's elements and answers a `&Frozen[T]`, one count on
the whole buffer, of any element type. **Where the position expects a `&sync Frozen[T]`** -- an
annotation, a parameter or a field -- the box is allocated with an atomic count instead, as a
construction's is. A `&sync` object may hold that one, and a `&sync Fn` may capture it, so
read-only heap data -- decoded pixels, a list of shapes -- is read by every thread at once with no
lock and no count per element (`reference/memory.md § A frozen buffer crosses`). The two are
distinct types, and neither converts to the other.

**Nothing writes it.** There is no `push`, no `set`, no subscript assignment and no writable view;
what it has is `len`, `f[i]`, `for x in f` and `view()`, a `[]const T`.

**A shared frozen buffer shares exactly what its elements share**, so a `&sync Frozen[T]` is
formed only where a `&sync T` could hold a `T`: scalars, `&sync U`, raw pointers, other shared
frozen buffers, and the structs and arrays built of them. The compiler asks that of the type
argument where the reference is formed, as it asks a struct's fields.

**Its fields carry no count**, and that is what makes the shared form safe to read from every
thread: the storage is owned through a count that is not atomic, held here as the bare words of the
slice that owns it, so copying the struct -- as a `(self)` member does -- takes no share of
anything. In the shared form only the destructor touches that count, once, run by whichever thread
lets go of the box's last share.

| Member | Signature | Description |
|---|---|---|
| `len` | `const len(self) -> usize` | How many elements it holds. |
| `is_empty` | `const is_empty(self) -> bool` | Whether it holds none. |
| `get` | `const get[I: Integer](self, i: I) -> Option[T]` | The element at `i`, or `None` where there is none -- `i` at or past the length, or negative. |
| `view` | `const view(&self) -> []const T` | The elements as a read-only slice, which keeps them alive however long it is kept. |

### `FrozenWalk`

```sysl
struct FrozenWalk[T]
    private data: *T
    private n: usize
    private i: usize
```

The cursor a `for` over a frozen buffer walks: the storage's address and length, read while the
frozen buffer the `for` was handed keeps it alive.

## Aliases

### `Buffer`

```sysl
type Buffer[T] = Buf[T]
```

`Buffer[T]` is `Buf[T]` under its longer name: the same type, so the two are written
interchangeably in parameters, fields, impls and generic arguments.

## Implementations

### Buf\[T\]

```sysl
impl[T: AnyBits] Buf[T]
```

The storage past a buffer's elements, filled by something other than `push` -- a C function
handed its address, or a writer handed it as a `[]T` -- and then taken into the count without a
second copy:

```
b.reserve(n)
val got = fill(b.spare())       // writes into the first `got` slots
b.set_len(b.len() + got)
```

**Only a buffer whose element type is `AnyBits` has these.** A slot `set_len` takes in holds
whatever was in its storage: the bytes written there, or, for a slot nobody wrote, whatever the
allocator left -- an unspecified value, which for an `AnyBits` type is still a value of it. A
`bool`, an enum, a `string` or a `&T` read out of bytes nobody wrote would not be one, so those
buffers are refused the call at compile time.

| Member | Signature | Description |
|---|---|---|
| `spare` | `spare(self) -> []T` | The slots past `len()`, as a slice of `cap() - len()` -- the room a writer may fill. |
| `set_len` | `set_len(self, n: usize)` | The length set to `n`, taking the slots between the old length and `n` as the elements they already hold. |

### Buf\[T\]

```sysl
impl[T: Eq] Buf[T]
```

The questions a buffer answers about the values it holds, for an element type with `==`. Each is
the `sysl.slices` function of the same name asked of `view()`, so a `Buf` and
the slice it holds answer alike, and only the live elements are searched -- never the slots past
`len()` the storage still has.

| Member | Signature | Description |
|---|---|---|
| `contains` | `const contains(self, x: T) -> bool` | Whether `x` is one of the elements. |
| `index_of` | `const index_of(self, x: T) -> Option[usize]` | The index of the first element equal to `x`, or `None` when there is none. |
| `last_index_of` | `const last_index_of(self, x: T) -> Option[usize]` | The index of the last element equal to `x`, or `None` when there is none. |
| `starts_with` | `const starts_with(self, prefix: []const T) -> bool` | Whether the elements begin with `prefix`. |
| `ends_with` | `const ends_with(self, suffix: []const T) -> bool` | Whether the elements end with `suffix`. |
| `dedup` | `const dedup(self)` | Each run of equal adjacent elements cut to its first, and the buffer truncated to what is left: `slices.dedup` over `view_mut()`, the elements it took out given up. |

### Buf\[T\]

```sysl
impl[T: Ord] Buf[T]
```

The orderings a buffer has for an element type with `<`, which bring their own storage where
`sysl.slices` asks the caller for it.

| Member | Signature | Description |
|---|---|---|
| `sort_stable` | `const sort_stable(self)` | The elements in order, stably -- equal elements keep the order they had -- merging through a copy of the buffer made for the purpose and given up afterwards: `slices.sort_stable` with its scratch supplied. |

### Buf\[T\]

```sysl
impl[T] Buf[T]
```

The stable orderings that bring their own order, so they ask nothing of the element type.

| Member | Signature | Description |
|---|---|---|
| `sort_stable_by` | `const sort_stable_by(self, lt: (T, T) -> bool)` | The elements in the order `lt` says, stably -- elements neither of which is `lt` the other keep the order they had: `slices.sort_stable_by` with its scratch supplied, as `sort_stable` does. |
| `sort_stable_by_key` | `const sort_stable_by_key[K: Ord](self, key: T -> K)` | The elements in order of each one's `key`, stably -- elements whose keys tie keep the order they had: `slices.sort_stable_by_key` with its scratch supplied. |

### Debug for Buf\[T\]

```sysl
impl[T: Debug] Debug for Buf[T]
```

A `Buf` shows as the sequence it holds, `[1, 2, 3]`, rather than as the storage it is built from.

### Debug for Frozen\[T\]

```sysl
impl[T: Debug] Debug for Frozen[T]
```

A frozen buffer shows as the sequence it holds, as a `Buf` does.

### Display for Buf\[T\]

```sysl
impl[T: Display] Display for Buf[T]
```

A buffer renders as the sequence it holds, which is `view()` -- the same delegation its equality
goes through, and for the same reason.

What the delegation buys here beyond agreement is the padding: a specifier describes the field the
whole value occupies, and `[]T`'s own block already measures a rendering before it pads one, so a
width on a `Buf` pads the whole sequence rather than being worked out a second time.

### Display for ByteSink

```sysl
impl Display for ByteSink
```

A sink shows as how many bytes it holds, `ByteSink(len: 3)`, rather than as the bytes: they are
not known to be text.

### Display for Frozen\[T\]

```sysl
impl[T: Display] Display for Frozen[T]
```

A frozen buffer renders as the sequence it holds, as a `Buf` does.

### Display for FrozenWalk\[T\]

```sysl
impl[T] Display for FrozenWalk[T]
```

A cursor shows as how many elements it has yet to yield, `FrozenWalk(left: 2)`, rather than as the
storage's address.

### Drop for Frozen\[T\]

```sysl
impl[T] Drop for Frozen[T]
```

The storage given back: the slice the words describe is rebuilt in a local, without a share being
taken, and the local going out of scope is the one release the storage gets -- which lets go of every
element it holds.

### Eq for Buf\[T\]

```sysl
impl[T: Eq] Eq for Buf[T]
```

A buffer compares as the sequence it holds, which is `view()` -- the elements it actually has,
rather than the backing slice, whose slots past `count` were never written.

**The delegation is on purpose.** A `Buf[T]` is the growable form of a `[]T` and the two would be
hard to explain if either answered differently, so the loop is written once, over the slice, and
this is the growable sequence saying it is the same sequence.

### Eq for Frozen\[T\]

```sysl
impl[T: Eq] Eq for Frozen[T]
```

Frozen buffers are equal when their elements are, and hash as the elements do.

### Fallible for ByteSink

```sysl
impl Fallible for ByteSink
```

A buffer that grows has nothing to fail at, so the whole of implementing the latch is opting into
it: every member of `Fallible` has a default, and a trait like that needs no block
(`reference/traits.md § Conformance is explicit, always`).

### FromIter for Buf\[T\]

```sysl
impl[T] FromIter[T] for Buf[T]
```

`collect` into a buffer: room for the walk's lower size hint first, then a `push` an element.

### Hash for Buf\[T\]

```sysl
impl[T: Hash] Hash for Buf[T]
```

A buffer hashes as the sequence it holds, so a `Buf` and the view it compares equal to hash alike.

### Hash for Frozen\[T\]

```sysl
impl[T: Hash] Hash for Frozen[T]
```

### Index for Buf\[T\]

```sysl
impl[T] Index[usize, T] for Buf[T]
```

Subscripting reaches the bounds-checked members rather than the storage, so `b[i]` on a `Buf`
checks `i` against the count, and cannot read a slot past it that the backing slice still has.

### Index for Frozen\[T\]

```sysl
impl[T] Index[usize, T] for Frozen[T]
```

### IndexPlace for Buf\[T\]

```sysl
impl[T] IndexPlace[usize, T] for Buf[T]
```

`b[i]` is the element where it lives: the address, checked against the count, so `b[i].f` reads
one field without copying the element and `ref e = b[i]` names it. Good until a `@relocates`
member moves the storage.

### IndexSet for Buf\[T\]

```sysl
impl[T] IndexSet[usize, T] for Buf[T]
```

### Iterable for Buf\[T\]

```sysl
impl[T] Iterable[T] for Buf[T]
```

`b.iter()` is the cursor over the view a lazy chain starts from (`Iterable`), where `walk` stays
the view itself so a `for` over a buffer walks it by index.

### Iterate for FrozenWalk\[T\]

```sysl
impl[T] Iterate for FrozenWalk[T]
```

### Walk for Buf\[T\]

```sysl
impl[T] Walk for Buf[T]
```

`for x in b` walks `view()`: the elements the buffer held when the loop began, read by index as a
slice's are, rather than through a cursor that would cost a call apiece. An element pushed during
the walk is not visited, the view having been taken before the first turn.

**A walk only reads**, so it takes the view itself rather than through `into_view()`: that member
gives its receiver up and is `@relocates`, and a loop reaching it would make every function that
walks a buffer count as one that may move a buffer's storage -- refusing a `ref` into a `Buf[T]`
across any call that loops over one.

### Walk for Frozen\[T\]

```sysl
impl[T] Walk for Frozen[T]
```

`for x in f` walks the elements by index through a cursor holding one share of the buffer, so the
walk allocates nothing.

### Writer for ByteSink

```sysl
impl Writer for ByteSink
```
