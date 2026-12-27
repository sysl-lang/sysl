---
title: sysl.container.ring
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.container.ring
summary: "A queue of a **fixed** capacity, laid over storage the caller supplies, cheap to take from at either end and needing no allocator at all."
requires: "no alloc"
---

**The reason this exists beside `Deque` is the storage, not the shape.** A `Deque[T]` is the same
ring with a growth path under it, so it owns its elements and needs a heap to widen them. This one
cannot grow: its capacity is the length of the slice it was handed, a full ring answers rather than
doubles, and `@no_alloc` on this file is the whole of the claim. That is what makes it reachable
from a program that has given the heap up -- a board, an interrupt handler, a signal handler --
which is where a bounded queue is wanted most and where `Deque` cannot go.

```
var slots: [8]int = [0; 8]
var r = ring(slots[..])

r.push_back(1)
r.push_back(2)
r.pop_front()                      // Some(1)
```

**The storage is a `*T` and a count rather than a `[]T`, and that is the crossing rule rather than
a preference.** A view owns its elements through a count that is not atomic, so a struct holding
one may not reach another concurrency domain at all -- which would refuse every ring embedded in
something a thread is handed, one line before the first `push_back`. A raw pointer carries no
count, so it crosses; what it costs is the same trust `*p` already asks for, and `sysl.posix.
threads.Channel` is a ring of exactly this shape for exactly this reason. The caller writes a
slice at `ring(...)` and never sees the pointer.

**The storage has to outlive the ring**, which is the one thing this type asks of a caller that
`Deque` does not: a module-level `static var`, a local of a scope that outlives every holder, or a
region something else owns. It is the same contract `channel(slots[..])` already has.

**The length is not rounded to a power of two**, unlike `Deque`'s, because the capacity is the
caller's number rather than one this file chose -- a program that asked for six slots gets six.
So wrapping is a compare and a subtract instead of a mask, which is what `seat` below is.

**A value is moved in and out, never copied.** A push puts the value into an empty slot with
`slot_put` and a pop takes it back out with `slot_take`, so the share a counted value carries goes
in with it and comes out with it, and the slot it leaves is empty again. A value popped is the
caller's alone: its destructor runs when the caller lets it go, not when the slot is next reused,
and the next push into that slot gives nothing back -- which matters most in a channel, where that
push is on another thread. `ring(...)` empties every slot first, giving back whatever the storage
was filled with, so a slot outside the live run is always an empty one.

## Index

[`inline`](#inline) [`inline_ring`](#inline_ring) [`ring`](#ring) [`Inline`](#inline-1) [`InlineCursor`](#inlinecursor) [`InlineRing`](#inlinering) [`InlineRingCursor`](#inlineringcursor) [`Ring`](#ring-1) [`RingCursor`](#ringcursor) [Back for RingCursor\[T\]](#back-for-ringcursort) [Display for Inline\[T, N\]](#display-for-inlinet-n) [Display for InlineCursor\[T, N\]](#display-for-inlinecursort-n) [Display for InlineRing\[T, N\]](#display-for-inlineringt-n) [Display for InlineRingCursor\[T, N\]](#display-for-inlineringcursort-n) [Display for Ring\[T\]](#display-for-ringt) [Display for RingCursor\[T\]](#display-for-ringcursort) [Index for Inline\[T, N\]](#index-for-inlinet-n) [Index for InlineRing\[T, N\]](#index-for-inlineringt-n) [Index for Ring\[T\]](#index-for-ringt) [IndexSet for Inline\[T, N\]](#indexset-for-inlinet-n) [IndexSet for InlineRing\[T, N\]](#indexset-for-inlineringt-n) [IndexSet for Ring\[T\]](#indexset-for-ringt) [Iterate for InlineCursor\[T, N\]](#iterate-for-inlinecursort-n) [Iterate for InlineRingCursor\[T, N\]](#iterate-for-inlineringcursort-n) [Iterate for RingCursor\[T\]](#iterate-for-ringcursort) [Walk for Inline\[T, N\]](#walk-for-inlinet-n) [Walk for InlineRing\[T, N\]](#walk-for-inlineringt-n) [Walk for Ring\[T\]](#walk-for-ringt)

## Functions

### `inline`

```sysl
inline[T, const N: usize]() -> Inline[T, N]
```

An empty buffer of capacity `N`: `inline[int, 8]()`, or `inline()` where the type is known. It
is what makes one for a `T` with no zero value, which a plain declaration cannot.

### `inline_ring`

```sysl
inline_ring[T, const N: usize]() -> InlineRing[T, N]
```

An empty ring of capacity `N`: `inline_ring[int, 8]()`. Its slots start as empty slots rather
than as values, so `T` needs no zero value.

### `ring`

```sysl
ring[T](slots: []T) -> Ring[T]
```

Builds an empty ring over storage the caller supplies.

A function rather than an associated `new`, because the element type is inferred from the slots and
there is no receiver for it to be read off: `ring(slots[..])` says everything, where
`Ring[int].new(...)` would say the element type twice.

**The slice is read here and not kept**, for the reason the `slots` field gives: what is stored is
its address and its length, so the storage has to outlive the ring. A slice of a local array, or an array
literal, that the ring would outlive is refused where the ring leaves; storage reached through a `Buf` or
a `[]T` parameter is the caller's to keep.

**Every slot is emptied here**, giving back whatever the storage was filled with, so that every push
after it moves a value into a slot that holds nothing. Over storage of plain values that is no work
at all.

## Types

### `Inline`

```sysl
struct Inline[T, const N: usize]
    private slots: [N]T
    private live: usize
```

A sequence of **up to `N` values held inside its owner**: the `N` slots are an `[N]T` in the
value itself, the first `len()` of them hold a value and the rest hold nothing. There is no heap
behind it, so a struct that holds one is one piece of storage, wherever that struct lives.

```
struct Leaf[K, const B: usize]
    keys: Inline[K, B]
    kids: Inline[usize, B + 1]

val leaf: Leaf[string, 4] = Leaf(inline(), inline())
```

**It is `Buf` with the storage moved inside and the growth taken away**, and its members have
`Buf`'s names: `push`, `pop`, `insert`, `remove`, `swap_remove`, `truncate`, `clear`, `get`,
`view`, `view_mut`, `b[i]`, and `for x in b`.

**A slot past the length holds no value.** A value is moved into its slot and moved out again, so
a removed element is let go of at the removal, an `Inline[&Handle, 8]` holding three handles keeps
three alive, and when the buffer goes exactly the elements it still holds are let go of, in order.

**A push onto a full buffer stops the program**, as an index past the length does, with a report
naming the capacity; `try_push` and `try_insert` answer instead, handing the value back in `Err`.
This is where it differs from `InlineRing`, whose `push_back` answers a `bool`: a ring is made to
be full, and a full ring is a state its caller meets on every lap, while a buffer that is full
when something pushes is a bound the program got wrong. Ask `is_full()` first, or use the `try_`
form, where being full is expected.

**A fresh one is `inline[T, N]()`.** A plain `var b: Inline[T, N]` is an empty buffer too wherever
`T` has a zero value (an integer, a `string`, a struct of them). Where it has none -- a `&T`, an
enum with no variant at zero -- that declaration is refused (*"has no zero value, so 'b' needs an
initial value"*), and `inline()` is the initial value it needs.

**A copy is its own buffer**, since the storage is part of the value: passing one, returning one
and assigning one copy the `N` slots. `view()` and `view_mut()` are views of the buffer they were
taken from, not copies, and may not outlive it.

| Member | Signature | Description |
|---|---|---|
| `capacity` | `capacity(self) -> usize` | How many values it can hold, which is `N`. |
| `len` | `len(self) -> usize` | How many values are in it. |
| `is_empty` | `is_empty(self) -> bool` | Whether it holds no values. |
| `is_full` | `is_full(self) -> bool` | Whether the next `push` would stop the program. |
| `get` | `get[I: Integer](self, i: I) -> Option[T]` | The `i`th value, or nothing where there is no such value -- `i` at or past the length, or negative. |
| `first` | `first(self) -> Option[T]` | The first value, or `None` where there are none. |
| `last` | `last(self) -> Option[T]` | The last value, or `None` where there are none. |
| `push` | `push(*self, v: T)` | Adds at the end. |
| `try_push` | `try_push(*self, v: T) -> Result[unit, T]` | Adds at the end, or hands the value back in `Err` where the buffer is full, which is then left as it was. |
| `pop` | `pop(*self) -> Option[T]` | The last value, moved out, its slot left holding nothing. |
| `insert` | `insert(*self, i: usize, v: T)` | Puts `v` at `i`, moving every value from `i` on up one; `i` may be the length, which is a push. |
| `try_insert` | `try_insert(*self, i: usize, v: T) -> Result[unit, T]` | `insert`, except that a full buffer hands the value back in `Err` and is left as it was. |
| `remove` | `remove(*self, i: usize) -> T` | The value at `i`, moved out, every value after it moved down one. |
| `swap_remove` | `swap_remove(*self, i: usize) -> T` | The value at `i`, moved out in constant time by moving the last value into its place. |
| `truncate` | `truncate(*self, n: usize)` | The values from `n` on, let go of now, lowest index first. |
| `clear` | `clear(*self)` | Every value let go of, there and then, lowest index first. |
| `view` | `view(*const self) -> []const T` | The values as a read-only slice of the buffer's own storage: the filled part and no more. |
| `view_mut` | `view_mut(*self) -> []T` | The same slice, writable: a write through it is a write to the buffer. |

### `InlineCursor`

```sysl
struct InlineCursor[T, const N: usize]
    buffer: Inline[T, N]
    at: usize
```

A walk in order over a copy of the buffer it started from.

### `InlineRing`

```sysl
struct InlineRing[T, const N: usize]
    private slots: [N]T
    private head: usize
    private live: usize
```

A ring of a **fixed capacity that carries its own storage**: the `N` slots are an `[N]T` inside
the value, so a struct can simply hold one, and a copy of the struct holds a copy of the ring.

```
struct Uart
    rx: InlineRing[u8, 16]

var u: Uart
u.rx.push_back(1)
```

**It is `Ring` with the storage moved inside**, and its members have `Ring`'s names and answers:
`push_back` and `push_front` answer whether there was room, `pop_front` and `pop_back` answer an
`Option`, `overwrite` drops the oldest value of a full ring, `r[i]` counts from the front and traps
past the end as an array's index does, and `for x in r` walks front to back. Code can move between the two by changing the
type and the line that makes it.

**A fresh one is `inline_ring[T, N]()`**, which needs no value to make its slots from, so a type
with no zero value -- a `&T`, an enum with no variant at zero -- can be held. A plain `var r:
InlineRing[T, N]` is an empty ring too wherever `T` has a zero value, a zeroed slot being an empty
slot; where `T` has none that declaration is refused, and `inline_ring()` is its initial value.
`N` need not be a power of two; wrapping is a compare and a subtract, as in `Ring`.

A value is moved in and out of its slot with `slot_put` and `slot_take`, exactly as `Ring` does it.

| Member | Signature | Description |
|---|---|---|
| `capacity` | `capacity(self) -> usize` | How many values it can hold at once, which is `N`. |
| `len` | `len(self) -> usize` | How many values are in it. |
| `is_empty` | `is_empty(self) -> bool` | Whether it holds no values. |
| `is_full` | `is_full(self) -> bool` | Whether the next `push_back` will be refused. |
| `get` | `get[I: Integer](self, i: I) -> Option[T]` | The `i`th value from the front, or nothing where there is no such value -- `i` at or past the length, or negative. |
| `first` | `first(self) -> Option[T]` | The first value, or `None` where there are none. |
| `last` | `last(self) -> Option[T]` | The last value, or `None` where there are none. |
| `push_back` | `push_back(*self, v: T) -> bool` | Adds to the back and answers whether there was room; a full ring is left unchanged. |
| `push_front` | `push_front(*self, v: T) -> bool` | Adds to the front and answers whether there was room. |
| `pop_front` | `pop_front(*self) -> Option[T]` | Takes from the front, moving the value out and leaving its slot empty. |
| `pop_back` | `pop_back(*self) -> Option[T]` | Takes from the back, moving the value out and leaving its slot empty. |
| `overwrite` | `overwrite(*self, v: T) -> Option[T]` | Adds to the back, **dropping the oldest value to make room** where the ring is full, and answers whatever was dropped. |
| `clear` | `clear(*self)` | Lets go of every value, there and then, leaving every slot empty. |

### `InlineRingCursor`

```sysl
struct InlineRingCursor[T, const N: usize]
    ring: InlineRing[T, N]
    at: usize
```

A walk from the front to the back over a copy of the ring it started from.

### `Ring`

```sysl
struct Ring[T]
    private slots: *T
    private room: usize
    private head: usize
    private live: usize
```

The ring itself: where the caller's storage is, how much of it there is, and the live run inside
it.

| Member | Signature | Description |
|---|---|---|
| `capacity` | `capacity(self) -> usize` | How many values the ring can hold at once, which is the storage it was given. |
| `len` | `len(self) -> usize` | How many values are in it. |
| `is_empty` | `is_empty(self) -> bool` | Whether it holds no values. |
| `is_full` | `is_full(self) -> bool` | Whether the next `push_back` will be refused, which is the question a bounded queue is asked that a growing one never is. |
| `get` | `get[I: Integer](self, i: I) -> Option[T]` | The `i`th value from the front, or nothing where there is no such value -- `i` at or past the length, or negative. |
| `first` | `first(self) -> Option[T]` | The first value, or `None` where there are none. |
| `last` | `last(self) -> Option[T]` | The last value, or `None` where there are none. |
| `push_back` | `push_back(*self, v: T) -> bool` | Adds to the back, and answers whether there was room. |
| `push_front` | `push_front(*self, v: T) -> bool` | Adds to the front, stepping `head` backwards into the space behind it. |
| `pop_front` | `pop_front(*self) -> Option[T]` | Takes from the front, moving the value out and leaving its slot empty. |
| `pop_back` | `pop_back(*self) -> Option[T]` | Takes from the back, moving the value out and leaving its slot empty. |
| `overwrite` | `overwrite(*self, v: T) -> Option[T]` | Adds to the back, **dropping the oldest value to make room** where the ring is full, and answers whatever was dropped. |
| `clear` | `clear(*self)` | Lets go of every value, there and then, leaving every slot empty. |

### `RingCursor`

```sysl
struct RingCursor[T]
    slots: *T
    room: usize
    head: usize
    stop: usize
    at: usize
```

A walk from the front to the back. It holds the storage rather than the ring, so pushing onto the
ring while a cursor is live leaves the cursor reading the run it started on.

What is left is the positions `at..<stop` counted from the head: `next` takes from `at` and
`next_back` from just below `stop`. (`stop` was once `count`, a name `Iterate.count` now has.)

## Implementations

### Back for RingCursor\[T\]

```sysl
impl[T] Back for RingCursor[T]
```

### Display for Inline\[T, N\]

```sysl
impl[T: Display, const N: usize] Display for Inline[T, N]
```

A buffer shows as the elements it holds, `[1, 2, 3]`, as a `Buf` does; the unused slots of its
storage are not shown.

### Display for InlineCursor\[T, N\]

```sysl
impl[T, const N: usize] Display for InlineCursor[T, N]
```

A cursor shows as how many elements it has yet to yield, `InlineCursor(left: 2)`.

### Display for InlineRing\[T, N\]

```sysl
impl[T: Display, const N: usize] Display for InlineRing[T, N]
```

A ring shows as the elements it holds, oldest first, `[1, 2, 3]`, as a `Buf` does; the empty
seats of its storage are not shown.

### Display for InlineRingCursor\[T, N\]

```sysl
impl[T, const N: usize] Display for InlineRingCursor[T, N]
```

A cursor shows as how many elements it has yet to yield, `InlineRingCursor(left: 2)`.

### Display for Ring\[T\]

```sysl
impl[T: Display] Display for Ring[T]
```

A ring shows as the elements it holds, oldest first, `[1, 2, 3]`, as a `Buf` does.

### Display for RingCursor\[T\]

```sysl
impl[T] Display for RingCursor[T]
```

A cursor shows as how many elements it has yet to yield, `RingCursor(left: 2)`.

### Index for Inline\[T, N\]

```sysl
impl[T, const N: usize] Index[usize, T] for Inline[T, N]
```

`b[i]` is the `i`th value, and traps at or past the length as an array's index does -- a slot
past the length holds nothing to read.

### Index for InlineRing\[T, N\]

```sysl
impl[T, const N: usize] Index[usize, T] for InlineRing[T, N]
```

### Index for Ring\[T\]

```sysl
impl[T] Index[usize, T] for Ring[T]
```

Subscripting reaches the bounds-checked members rather than the storage, so `r[i]` counts from the
**front** of the ring and cannot read a slot the ring is not currently using.

### IndexSet for Inline\[T, N\]

```sysl
impl[T, const N: usize] IndexSet[usize, T] for Inline[T, N]
```

`b[i] = v` replaces the `i`th value, letting go of the one it held; it does not grow the buffer,
and traps at or past the length.

### IndexSet for InlineRing\[T, N\]

```sysl
impl[T, const N: usize] IndexSet[usize, T] for InlineRing[T, N]
```

### IndexSet for Ring\[T\]

```sysl
impl[T] IndexSet[usize, T] for Ring[T]
```

### Iterate for InlineCursor\[T, N\]

```sysl
impl[T, const N: usize] Iterate for InlineCursor[T, N]
```

### Iterate for InlineRingCursor\[T, N\]

```sysl
impl[T, const N: usize] Iterate for InlineRingCursor[T, N]
```

### Iterate for RingCursor\[T\]

```sysl
impl[T] Iterate for RingCursor[T]
```

### Walk for Inline\[T, N\]

```sysl
impl[T, const N: usize] Walk for Inline[T, N]
```

`for x in b` walks the values in order. The cursor holds a copy of the buffer as it was when the
walk began, so changing the buffer inside the loop does not change what the loop reads.

### Walk for InlineRing\[T, N\]

```sysl
impl[T, const N: usize] Walk for InlineRing[T, N]
```

`for x in r` walks the ring from the front to the back. The cursor holds a copy of the run it
started on, so pushing onto the ring while a cursor is live does not change what it reads.

### Walk for Ring\[T\]

```sysl
impl[T] Walk for Ring[T]
```

`for x in r` walks a ring from the front to the back, through the cursor `walk` answers.
