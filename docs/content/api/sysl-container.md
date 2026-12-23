---
title: sysl.container
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.container
summary: "Six containers, each with a shape a slice and a `Buf` cannot give you."
---

`Map` and `Set` over one flat probe table, `Deque` for a queue cheap at both ends, `Heap` for a
priority queue, `List` — an immutable singly linked list that shares its tail — and `PVec`, a
persistent vector whose versions share every node an update did not touch.

**All six own their elements and grow, so all six need an allocator.** The containers of a
fixed capacity, which need none, are `sysl.container.ring`'s: `Ring`, `InlineRing` and `Inline`,
in a module that says `@no_alloc`.

**A module rather than six**, because what a program wants from here is a data structure and the
choice between them is the interesting part. Each file's own header says what its structure costs
and when to reach for it instead of its neighbour.

## Index

[`deque`](#deque) [`deque_with_capacity`](#deque_with_capacity) [`difference`](#difference) [`heap`](#heap) [`heap_of`](#heap_of) [`heap_with_capacity`](#heap_with_capacity) [`intersection`](#intersection) [`is_subset`](#is_subset) [`list`](#list) [`list_of`](#list_of) [`map`](#map) [`map_with_capacity`](#map_with_capacity) [`pvec`](#pvec) [`pvec_of`](#pvec_of) [`set`](#set) [`set_of`](#set_of) [`set_with_capacity`](#set_with_capacity) [`union`](#union) [`Cursor`](#cursor) [`Deque`](#deque-1) [`DequeCursor`](#dequecursor) [`Heap`](#heap-1) [`List`](#list-1) [`ListCursor`](#listcursor) [`Map`](#map-1) [`PVec`](#pvec-1) [`PVecCursor`](#pveccursor) [`Set`](#set-1) [`SetCursor`](#setcursor) [`Slot`](#slot) [Back for DequeCursor\[T\]](#back-for-dequecursort) [Back for PVecCursor\[T, K\]](#back-for-pveccursort-k) [Debug for PVec\[T, K\]](#debug-for-pvect-k) [Display for Cursor\[K, V\]](#display-for-cursork-v) [Display for Deque\[T\]](#display-for-dequet) [Display for DequeCursor\[T\]](#display-for-dequecursort) [Display for Heap\[T\]](#display-for-heapt) [Display for List\[T\]](#display-for-listt) [Display for ListCursor\[T\]](#display-for-listcursort) [Display for Map\[K, V\]](#display-for-mapk-v) [Display for PVec\[T, K\]](#display-for-pvect-k) [Display for PVecCursor\[T, K\]](#display-for-pveccursort-k) [Display for Set\[K\]](#display-for-setk) [Display for SetCursor\[K\]](#display-for-setcursork) [Eq for PVec\[T, K\]](#eq-for-pvect-k) [FromIter for Deque\[T\]](#fromiter-for-dequet) [FromIter for Heap\[T\]](#fromiter-for-heapt) [FromIter for List\[T\]](#fromiter-for-listt) [FromIter for Map\[K, V\]](#fromiter-for-mapk-v) [FromIter for PVec\[T, K\]](#fromiter-for-pvect-k) [FromIter for Set\[K\]](#fromiter-for-setk) [Hash for PVec\[T, K\]](#hash-for-pvect-k) [Index for Deque\[T\]](#index-for-dequet) [Index for PVec\[T, K\]](#index-for-pvect-k) [IndexSet for Deque\[T\]](#indexset-for-dequet) [Iterate for Cursor\[K, V\]](#iterate-for-cursork-v) [Iterate for DequeCursor\[T\]](#iterate-for-dequecursort) [Iterate for ListCursor\[T\]](#iterate-for-listcursort) [Iterate for PVecCursor\[T, K\]](#iterate-for-pveccursort-k) [Iterate for SetCursor\[K\]](#iterate-for-setcursork) [Walk for Deque\[T\]](#walk-for-dequet) [Walk for List\[T\]](#walk-for-listt) [Walk for Map\[K, V\]](#walk-for-mapk-v) [Walk for PVec\[T, K\]](#walk-for-pvect-k) [Walk for Set\[K\]](#walk-for-setk)

## Functions

### `deque`

```sysl
deque[T]() -> Deque[T]
```

An empty deque, with no element storage until the first push.

### `deque_with_capacity`

```sysl
deque_with_capacity[T](n: usize, fill: T) -> Deque[T]
```

A deque with room for `n` elements already under it. Every slot starts as `None`, so `fill` is
not stored anywhere; the parameter stays because callers write it, and because it is what lets a
call say the element type without brackets.

The storage is rounded **up** to a power of two, because the mask every index goes through is only
correct for those lengths.

### `difference`

```sysl
const difference[K: Hash + Eq](a: Set[K], b: Set[K]) -> Set[K]
```

The keys in the first set and not the second. Not symmetric, so it walks `a` whatever the sizes.

### `heap`

```sysl
heap[T: Ord]() -> Heap[T]
```

An empty heap, ordered by `T`'s `Ord` with the smallest element first.

### `heap_of`

```sysl
heap_of[T: Ord](xs: []const T) -> Heap[T]
```

Every element of a slice heaped at once.

**This is linear where pushing them one at a time is not**, and the difference is the reason it is
worth having rather than a convenience: sifting down from the last parent to the root touches each
element once at a depth that halves as it rises, which comes to O(n), while n pushes come to
O(n log n). The elements go in unordered and the heap property is established afterwards.

### `heap_with_capacity`

```sysl
heap_with_capacity[T: Ord](n: usize, fill: T) -> Heap[T]
```

A heap whose storage is already big enough for `n` elements. The fill is written for the reason
`buf_with_capacity`'s is: a generic `T` has no zero, and none of these slots is read.

### `intersection`

```sysl
const intersection[K: Hash + Eq](a: Set[K], b: Set[K]) -> Set[K]
```

The keys in both sets. **The smaller set is the one walked**, because every key walked costs a
lookup in the other and the result cannot be bigger than the smaller input -- so walking the
larger would ask more questions to reach the same answer.

### `is_subset`

```sysl
const is_subset[K: Hash + Eq](a: Set[K], b: Set[K]) -> bool
```

Whether every key of the first set is in the second. A set cannot be a subset of a smaller one, so
the count settles most calls before a single lookup is made.

### `list`

```sysl
list[T]() -> List[T]
```

The empty list.

### `list_of`

```sysl
list_of[T](xs: []const T) -> List[T]
```

A list of a slice's elements, in the same order.

The slice is walked **backwards**, because a list is built by putting things on the front: walking
forwards would produce the reverse and need a second pass to correct.

### `map`

```sysl
const map[K: Hash + Eq, V]() -> Map[K, V]
```

An empty map, which holds **no table at all** until something is put in it.

**An empty map allocates one small cell and no table**, which matters far more than it looks: a
map built inside a loop, held in a struct that is usually empty, or made and dropped on a branch
that turns out not to be taken would otherwise pay for a table of slots every time, and no caller
can see that it is paying. The cell is the `MapCore` every name for the map shares -- three words,
whatever the key and value. The first `put` makes the `list_room` slots a small map lives in, and
the ninth distinct key turns them into a table.

Reach for `map_with_capacity` where entries are known to be coming: a caller who names a size is
saying so, and gets its storage immediately.

**The annotation on `core` is required and is not noise.** `MapCore`'s parameters would have to
come from the constructor's arguments while the empty table waits to hear what it is a table of,
and neither can go first.

### `map_with_capacity`

```sysl
const map_with_capacity[K: Hash + Eq, V](n: usize) -> Map[K, V]
```

A map whose storage is already big enough for `n` entries without rehashing, for a caller that
knows roughly how many are coming. Up to `list_room` entries that is the list's slots, since so few
would be a list anyway. Past it the map starts as a table, sized to twice `n` because it rehashes
at three quarters full, so a table of exactly `n` slots would grow before the `n`th entry arrived.

### `pvec`

```sysl
pvec[T, count K = plain]() -> PVec[T, K]
```

The empty vector. Nothing is allocated until the first element arrives. Its kind is what is
expected of it, and the one-thread kind where nothing is.

### `pvec_of`

```sysl
pvec_of[T, count K = plain](xs: []const T) -> PVec[T, K]
```

A vector of a slice's elements, in order: one pass, each leaf filled where it lies. Its kind is
what is expected of it, and the one-thread kind where nothing is.

### `set`

```sysl
const set[K: Hash + Eq]() -> Set[K]
```

An empty set, with no table until the first key is added.

### `set_of`

```sysl
const set_of[K: Hash + Eq](xs: []const K) -> Set[K]
```

Every key of a slice, with duplicates collapsed. The shape that makes a set worth reaching for in
one line rather than three.

### `set_with_capacity`

```sysl
const set_with_capacity[K: Hash + Eq](n: usize) -> Set[K]
```

An empty set whose storage is already big enough for `n` keys without rehashing, sized as
`map_with_capacity` sizes a map.

### `union`

```sysl
const union[K: Hash + Eq](a: Set[K], b: Set[K]) -> Set[K]
```

The keys in either set. Sized for the larger of the two, since that is the least it can come to.

## Types

### `Cursor`

```sysl
struct Cursor[K, V]
    cell: []Slot[K, V]
    at: usize
```

A position in a table: which slot to look at next.

It takes **no bounds**, which is the point of writing them on the declarations that need them:
walking a table hashes nothing and compares nothing, so a cursor asks nothing of a key.

### `Deque`

```sysl
struct Deque[T]
    private core: &DequeCore[T]
```

A sequence that grows and that is cheap to take from at **either** end.

**The reason this exists beside `Buf` is one line of cost.** A queue written over a growable
sequence takes from the front with `remove(0)`, which shifts every remaining element down one --
so a loop that pushes n things and pops them all is quadratic, and reads as though it were linear.
That is the shape of every breadth-first walk, every work list and every scheduler run queue, and
it is the one place the library was quietly teaching an accident.

**The elements live in a ring**: `head` says where the first one is, `count` says how many follow,
and both ends wrap around the end of the storage rather than moving anything. Taking from the
front advances `head` and touches nothing else; adding to the front steps it backwards into the
space that leaves. Neither end shifts, which is the whole point.

**A slot the ring is not using holds `None`**, which holds nothing. That is what lets the storage
be made before there is anything to put in it, and what makes taking an element out let go of it
there and then: the slot it leaves is written `None`, so a destructor behind the element runs when
the deque gives it up rather than when the storage goes. `Buf` keeps its spare slots empty a
different way -- a buffer's live slots are a *prefix*, which `slot_storage` and `slot_vacate`
describe -- and a ring's are not, since `push_front` writes the far end of the storage first.

**The storage length is always a power of two**, because it starts at eight and only ever doubles,
so wrapping is a mask rather than a division. That invariant is worth stating because it is what
every index calculation here assumes -- there is no `%` anywhere below, and a growth path that
produced a non-power-of-two length would break all of them at once rather than visibly.

**A `Deque` is a reference to its ring, not the ring.** Assigning one, passing it, capturing it in a
closure or reading it out of another container gives a second name for the same deque: a
`push_front` through either is seen by both, a growth included. A destructor behind an element runs
when the element is taken out, or when the last name for the deque goes.

The bounds-checked members trap rather than answering an `Option`, as `Buf`'s and an array's do,
for the same reason: an index past the end is a mistake in the program. `pop_front` and
`pop_back` answer an `Option`, because taking from an empty sequence is a question a caller asks
on purpose.

| Member | Signature | Description |
|---|---|---|
| `head` | `head -> usize` | Where the first element sits in the storage. |
| `count` | `count -> usize` | How many elements there are -- `len()` under the name the field had. |
| `len` | `len(self) -> usize` | How many elements there are; zero for a deque nothing has been put into. |
| `cap` | `cap(self) -> usize` | How many elements the current storage holds before it must grow: a power of two, or zero for a deque that has no storage yet. |
| `is_empty` | `is_empty(self) -> bool` | Whether there are no elements. |
| `get` | `get[I: Integer](self, i: I) -> Option[T]` | The element `i` places from the front, or `None` where there is none -- `i` at or past the length, or negative. |
| `first` | `first(self) -> Option[T]` | The element at the front, or `None` where there are none. |
| `last` | `last(self) -> Option[T]` | The element at the back, or `None` where there are none. |
| `push_back` | `push_back(self, v: T)` | An element added at the back. |
| `push_front` | `push_front(self, v: T)` | The end `Buf` has no answer for at all. |
| `pop_front` | `pop_front(self) -> Option[T]` | The element at the front removed and returned, or `None` where there are none. |
| `pop_back` | `pop_back(self) -> Option[T]` | The element at the back removed and returned, or `None` where there are none. |
| `clear` | `clear(self)` | The elements dropped and the head put back at the start. |
| `copy` | `copy(self) -> Deque[T]` | A second deque holding the same elements in the same order, the front put back at the start of its storage -- the one way to get a deque that is not this one, every other way of handing a `Deque` on handing on this one. |
| `release` | `release(*self)` | This name's share of the ring given back, and the handle left naming nothing -- the state zeroed storage starts in, where every reader answers as an empty deque does. |

### `DequeCursor`

```sysl
struct DequeCursor[T]
    private elems: []Option[T]
    head: usize
    stop: usize
    at: usize
```

A walk from the front to the back. It holds the storage rather than the deque, so pushing onto the
deque while a cursor is live leaves the cursor reading the ring it started on; an element the deque
gives up meanwhile is a slot that reads `None`, and the walk ends there.

What is left is the positions `at..<stop` counted from the head: `next` takes from `at` and
`next_back` from just below `stop`, so the two meet in the middle. (`stop` was once `count`, a name
`Iterate.count` now has.)

### `Heap`

```sysl
struct Heap[T: Ord]
    elems: Buf[T]
```

A priority queue: the smallest element is always the next one out.

**It is a MIN-heap, and that is a decision rather than a coin toss.** The three things a priority
queue is actually reached for -- a scheduler ordered by deadline, a shortest-path search ordered
by distance, an event loop ordered by time -- all want the *smallest* first, and all three would
otherwise have to negate their keys to get it. A max-heap is a min-heap over a reversed
comparison: `Heap[sysl.cmp.Rev[T]]` pops the largest first, with nothing to declare.

**The shape is a binary heap laid out in a `Buf`**, with no tree and no pointers: the children of
the element at `i` are at `2i + 1` and `2i + 2`, and its parent is at `(i - 1) / 2`. So the whole
structure is arithmetic over a growable sequence the library already has, which is why this module
is short -- `Buf` does the growing and this does the ordering.

The heap property is that no element is smaller than its parent. That is weaker than sorted, which
is exactly why `push` and `pop` are logarithmic rather than linear: only one path from a leaf to
the root is ever touched.

**Walking a heap is deliberately not offered.** The storage order is not the priority order --
only the *first* element is guaranteed to be anything in particular -- so a cursor over it would
hand back elements in an order that looks meaningful and is not. Draining with `pop` is how a heap
is read in order, and it is the only way that answers truthfully.

| Member | Signature | Description |
|---|---|---|
| `len` | `len(self) -> usize` | How many elements the heap holds. |
| `is_empty` | `is_empty(self) -> bool` | Whether the heap holds nothing; `peek` and `pop` then answer `None`. |
| `peek` | `peek(self) -> Option[T]` | The smallest element, left where it is. |
| `push` | `push(self, v: T)` | An element added, then carried up past every parent it is smaller than. |
| `pop` | `pop(self) -> Option[T]` | The smallest element removed and returned. |
| `clear` | `clear(self)` | Every element dropped, in no particular order. |
| `release` | `release(*self)` | The buffer underneath given back without allocating, as `Buf.release` does -- for a heap in storage the program zeroed itself, which answers as empty until it is assigned. |

### `List`

```sysl
struct List[T]
    private cell: Option[&Cell[T]]
    private count: usize
```

A list, which is a first cell or nothing, and the number of cells after it.

**The length is carried rather than counted, and immutability is what makes that free.** A cell's
tail never changes, so a length worked out when the list was built stays true forever -- there is
no operation that could invalidate it. A mutable list would have to walk to answer `len`, or
maintain the count against every mutation; this pays one addition at `prepend` and answers in
constant time for the rest of the list's life.

| Member | Signature | Description |
|---|---|---|
| `len` | `len(self) -> usize` | How many elements the list holds; constant time, the count being kept alongside. |
| `is_empty` | `is_empty(self) -> bool` | Whether the list holds nothing. |
| `first` | `first(self) -> Option[T]` | The first element, or `None`. |
| `rest` | `rest(self) -> Option[List[T]]` | Everything after the first element, or `None` where there is no first element. |
| `uncons` | `uncons(self) -> Option[(T, List[T])]` | The first element and the rest, in one question. |
| `prepend` | `prepend(self, v: T) -> List[T]` | A new list with `v` on the front, sharing the whole of this one. |
| `reverse` | `reverse(self) -> List[T]` | The same elements in the opposite order, which costs a cell each because nothing of the original can be shared: a reversed list's tails are not tails of the original. |

### `ListCursor`

```sysl
struct ListCursor[T]
    private at: Option[&Cell[T]]
```

A position in a list, which is just the cell to look at next -- there is nothing else to remember,
since a cell knows the whole of the rest of the list.

It holds the cell rather than the list, and holding it is what keeps it alive: a cursor part-way
through a list that nothing else refers to still owns the cells it has not reached.

### `Map`

```sysl
struct Map[K: Hash + Eq, V]
    private core: &MapCore[K, V]
```

A mapping from keys to values, with a key found in constant time on average.

**A `Map` is a reference to one table, like Scala's `mutable.HashMap`.** Assigning it, passing it,
capturing it in a closure or reading it out of another container gives a second name for the same
map, so a `put` through either name is seen through both:

```sysl
var m: Map[int, int] = map()
var n = m

n.put(1, 10)
println(m.len(), m.get(1).unwrap_or(0))      // 1 10
```

**It has no zero value**, the table it names having to exist, so a declaration says where its map
comes from: `var m: Map[string, int] = map()`.

What a `Map` holds is one counted reference to a `MapCore`, which carries the table and its two
counts. Holding the counts beside the table is what makes the sharing whole: a map whose copies
each carried their own counts over one shared table would let a `put` through one copy write an
entry the other's count never learned of.

| Member | Signature | Description |
|---|---|---|
| `cell` | `cell -> []Slot[K, V]` | The table itself, every slot of it, for a reader that wants to look rather than ask. |
| `count` | `count -> usize` | How many entries are live. |
| `dead` | `dead -> usize` | How many tombstones the table is carrying. |
| `len` | `const len(self) -> usize` | How many entries are live; zero for a map nothing has been put into. |
| `is_empty` | `const is_empty(self) -> bool` | Whether the map holds no entries. |
| `capacity` | `const capacity(self) -> usize` | How many slots the map's storage has. |
| `get` | `const get(self, k: K) -> Option[V]` | The value `k` names, or `None` where it names none -- including on a map nothing has been put into. |
| `get_or` | `const get_or(self, k: K, default: V) -> V` | The value a key names, or the one the caller supplies where it names none. |
| `has` | `const has(self, k: K) -> bool` | Whether `k` names an entry. |
| `put` | `const put(self, k: K, v: V)` | A key given a value: the entry it already had takes the new one, or a fresh entry is placed. |
| `upsert` | `const upsert(self, k: K, init: V, f: V -> V)` | A key given `f` of the value it had, or `f(init)` where it had none -- a counter's `m.upsert(k, 0, _ + 1)`, an accumulator's `m.upsert(k, 0, _ + x)`. |
| `remove` | `const remove(self, k: K) -> bool` | A key taken out, answering whether it was there. |
| `clear` | `const clear(self)` | Every entry dropped and the table let go entirely; see `MapCore.clear`. |
| `copy` | `const copy(self) -> Map[K, V]` | A second map holding the same entries, its table sized to them -- the one way to get a map that is not this one, every other way of handing a `Map` on handing on this one. |
| `release` | `release(*self)` | This name's share of the table given back, and the handle left naming nothing -- the state zeroed storage starts in, where every reader answers as an empty map does. |

### `PVec`

```sysl
struct PVec[T, count K = plain]
    private n: usize
    private shift: usize
    private root: Option[&K PBranch[T, K]]
    private tail: Option[&K PLeaf[T, K]]
```

A vector that is never changed in place where anything else can see it: every update answers a
**new** vector, the old one still reads exactly as it did, and the two share every node the update
did not touch.

**The shape is a 32-way radix trie with a tail**, as Clojure's, Scala's and `im`'s vectors are. The
elements sit in leaves of 32; a branch holds up to 32 children; the last run of up to 32 elements --
the **tail** -- sits beside the trie rather than in it, so a `push` writes the tail and only every
32nd one moves a full leaf into the trie. A million elements is four levels, and reading `v[i]` is
a shift and a mask a level.

**Updating answers a new vector, and costs one path.** `set` copies the leaf holding the element
and every branch above it -- at most `⌈log₃₂ n⌉ + 1` nodes of at most 32 words -- and shares the
rest with the vector it started from. Assigning, passing or storing a vector copies four words and
no element.

**A `var` is a builder.** Each `(self)` update copies its path, since what it was handed is lent
and may be read again. The `_mut` members (`push_mut`, `pop_mut`, `set_mut`, `update_mut`) take
`*self` and ask each node on their way down whether this vector is its only holder
(`reference/memory.md § Asking whether a reference is the only one`): a node held once is written
where it lies, one held by another vector too is copied first. So

```
var w = v

for x in xs do w.push_mut(x)
```

copies one path at the first push and writes in place after that, and `v` is untouched.

**One declaration, both kinds of count.** `PVec[T]` is `PVec[T, plain]`, whose nodes are counted
ordinarily and stay on one thread; `PVec[T, sync]` counts them atomically, and is `Send` and `Share`
wherever `T` is, so a version can be handed to any number of threads with no lock and no copy while
its owner goes on making new ones (`reference/generics.md § A parameter may stand for a kind of
count`).

**What it costs** beside a `Buf`: a read walks the levels where a `Buf` indexes once, and an
in-place push writes a leaf slot where a `Buf` writes its storage -- but keeping an old version is
free here and a whole copy there. `slice` from the front (`take`) is a path; `slice` anywhere else
and `concat` copy the elements they keep, since a plain radix trie cannot shift its contents.

| Member | Signature | Description |
|---|---|---|
| `len` | `len(self) -> usize` | How many elements it holds. |
| `is_empty` | `is_empty(self) -> bool` | Whether it holds no elements. |
| `get` | `get[I: Integer](self, i: I) -> Option[T]` | The `i`th element, or `None` where there is none -- `i` at or past the length, or negative. |
| `first` | `first(self) -> Option[T]` | The first element, or `None` where there are none. |
| `last` | `last(self) -> Option[T]` | The last element, or `None` where there are none. |
| `push` | `push(self, x: T) -> PVec[T, K]` | A new vector with `x` at the end. |
| `pop` | `pop(self) -> Option[(PVec[T, K], T)]` | The vector without its last element, and that element; `None` where it is empty. |
| `set` | `set[I: Integer](self, i: I, x: T) -> PVec[T, K]` | A new vector with `x` at `i`. |
| `update` | `update[I: Integer](self, i: I, f: T -> T) -> PVec[T, K]` | A new vector with the element at `i` replaced by `f` of it; traps as `set` does. |
| `slice` | `slice(self, from: usize, to: usize) -> PVec[T, K]` | The elements from `from` up to `to`, as a vector of their own. |
| `concat` | `concat(self, other: PVec[T, K]) -> PVec[T, K]` | This vector followed by `other`. |
| `to_buf` | `to_buf(self) -> Buf[T]` | The elements in a `Buf` of their own, in order. |
| `iter` | `iter(self) -> PVecCursor[T, K]` | The cursor a lazy chain starts from (`v.iter().map(f)`); the same walk `for x in v` takes. |
| `push_mut` | `push_mut(*self, x: T)` | Adds `x` at the end of this vector itself: the tail is written where it lies when this vector is its only holder, and copied first when it is not. |
| `pop_mut` | `pop_mut(*self) -> Option[T]` | Takes the last element off this vector itself, or answers `None` where it is empty. |
| `set_mut` | `set_mut[I: Integer](*self, i: I, x: T)` | Writes `x` at `i` in this vector itself, copying the path first where it is shared. |
| `update_mut` | `update_mut[I: Integer](*self, i: I, f: T -> T)` | Replaces the element at `i` in this vector itself by `f` of it. |
| `truncate_mut` | `truncate_mut(*self, m: usize)` | Cuts this vector itself to its first `m` elements; a vector that short already is left alone. |

### `PVecCursor`

```sysl
struct PVecCursor[T, count K]
    private v: PVec[T, K]
    private at: usize
    private stop: usize
    private front: Option[&K PLeaf[T, K]]
    private front_end: usize
    private back: Option[&K PLeaf[T, K]]
    private back_base: usize
```

A walk over a vector, from either end. It holds the vector it started from, so what it yields is
that version's elements whatever is made from the vector meanwhile. It keeps the leaf each end is
reading, so a step is an index into it and the trie is descended once a leaf.

### `Set`

```sysl
struct Set[K: Hash + Eq]
    entries: Map[K, bool]
```

A set of keys, with membership answered in constant time on average.

**It is a `Map` with nothing in the value column**, and that is a deliberate choice about where the
duplication goes rather than laziness. A bespoke table would save the value slot -- for a
`Set[int]` that is eight bytes of padding per slot against twenty-four -- and would cost a second
copy of the probing, the tombstone rule and the rehash sizing, which is the part of a hash table
that is actually hard to get right. Two copies of that is two places for it to be wrong, and only
one of them would have the tests.

**The representation is behind the API**, which is what makes the choice reversible: `add`, `has`
and `remove` say nothing about how the table is laid out, so a bespoke table can replace this one
later without moving anything a program can name.

The value stored is `true` throughout and is never read. What carries the information is whether
the key is in the map at all.

| Member | Signature | Description |
|---|---|---|
| `len` | `const len(self) -> usize` | How many keys the set holds. |
| `is_empty` | `const is_empty(self) -> bool` | Whether the set holds no keys. |
| `capacity` | `const capacity(self) -> usize` | How many slots the storage underneath has, as `Map.capacity` counts them: not a promise about how many keys fit, and zero for a set nothing has been added to. |
| `has` | `const has(self, k: K) -> bool` | Whether `k` is in the set. |
| `add` | `const add(self, k: K) -> bool` | A key put in, answering whether it was **new**. |
| `remove` | `const remove(self, k: K) -> bool` | A key taken out, answering whether it was there. |
| `clear` | `const clear(self)` | Every key taken out, and the storage let go, as `Map.clear` does. |
| `release` | `release(*self)` | The map underneath given back without allocating, as `Map.release` does -- for a set in storage the program zeroed itself, which answers as empty until it is assigned. |

### `SetCursor`

```sysl
struct SetCursor[K]
    inner: Cursor[K, bool]
```

A position in a set, which is a position in the map underneath it with the unread value dropped
on the way out.

### `Slot`

```sysl
enum Slot[K, V]
    Empty
    Dead
    Live(hash: u64, key: K, value: V)
```

One slot of the table, which is one of three things: never used, used and vacated, or holding an
entry.

**`Empty` and `Dead` are different and the difference is the whole probing scheme.** A probe stops
at `Empty`, because a key that hashed here would have been placed at the first free slot it found
and so cannot be further along. It does **not** stop at `Dead`: something was here when the key it
is looking for was inserted, so the chain it belongs to may continue past it.

`Live` carries the hash beside the key so that a probe can reject a slot on an integer comparison
and `rehash` can re-place an entry without asking the key to mix itself down again. While the map
is still a list nothing has been hashed, and the field holds zero.

| Member | Signature | Description |
|---|---|---|
| `value` | `value(self) -> Option[V]` | What a slot holds, for a caller that has an index and wants the value at it. |
| `is_live` | `is_live(self) -> bool` | Whether the slot holds an entry, as opposed to being empty or a tombstone. |

## Implementations

### Back for DequeCursor\[T\]

```sysl
impl[T] Back for DequeCursor[T]
```

### Back for PVecCursor\[T, K\]

```sysl
impl[T, count K] Back for PVecCursor[T, K]
```

### Debug for PVec\[T, K\]

```sysl
impl[T: Debug, count K] Debug for PVec[T, K]
```

A vector shows its elements through their own `Debug`, as a `Buf`'s are.

### Display for Cursor\[K, V\]

```sysl
impl[K, V] Display for Cursor[K, V]
```

A cursor shows as its name: what it has yet to visit is the table's, not text of its own.

### Display for Deque\[T\]

```sysl
impl[T: Display] Display for Deque[T]
```

A deque shows as the elements it holds, front to back, `[1, 2, 3]`, as a `Buf` does.

### Display for DequeCursor\[T\]

```sysl
impl[T] Display for DequeCursor[T]
```

A cursor shows as how many elements it has yet to yield, `DequeCursor(left: 2)`.

### Display for Heap\[T\]

```sysl
impl[T: Ord] Display for Heap[T]
```

A heap shows as its length, `Heap(len: 3)`: the order its array keeps is the heap's, not one a
reader can use.

### Display for List\[T\]

```sysl
impl[T: Display] Display for List[T]
```

A list shows as the elements it holds, `[1, 2, 3]` in order, as a `Buf` does.

### Display for ListCursor\[T\]

```sysl
impl[T] Display for ListCursor[T]
```

A cursor shows as its name: the cells it has yet to reach are the list's, not text of its own.

### Display for Map\[K, V\]

```sysl
impl[K: Hash + Eq, V] Display for Map[K, V]
```

A map shows as how many entries it holds, `Map(len: 12)`, rather than as its table of slots.

### Display for PVec\[T, K\]

```sysl
impl[T: Display, count K] Display for PVec[T, K]
```

A vector shows as the elements it holds, `[1, 2, 3]`, as a `Buf` does.

### Display for PVecCursor\[T, K\]

```sysl
impl[T, count K] Display for PVecCursor[T, K]
```

A cursor shows as how many elements it has yet to yield, `PVecCursor(left: 2)`.

### Display for Set\[K\]

```sysl
impl[K: Hash + Eq] Display for Set[K]
```

A set shows as how many keys it holds, `Set(len: 4)`, rather than as the map underneath it.

### Display for SetCursor\[K\]

```sysl
impl[K] Display for SetCursor[K]
```

A cursor shows as its name: what it has yet to visit is the set's, not text of its own.

### Eq for PVec\[T, K\]

```sysl
impl[T: Eq, count K] Eq for PVec[T, K]
```

Two vectors are equal when they hold equal elements in the same order. The shape of a vector is
fixed by its length, so the two tries are walked side by side, and **a pair of subtrees that are
the same node is equal without a look inside**: comparing a vector with an updated copy of itself
reads one path, not every element.

### FromIter for Deque\[T\]

```sysl
impl[T] FromIter[T] for Deque[T]
```

`collect` into a deque, front to back in the walk's order.

### FromIter for Heap\[T\]

```sysl
impl[T: Ord] FromIter[T] for Heap[T]
```

`collect` into a heap: every element gathered first and heaped at once, as `heap_of` does, so it
is linear rather than a push an element.

### FromIter for List\[T\]

```sysl
impl[T] FromIter[T] for List[T]
```

`collect` into a list: built on the front as the walk goes, so reversed, then reversed back -- a
cursor cannot be walked from its end the way `list_of` walks a slice.

### FromIter for Map\[K, V\]

```sysl
impl[K: Hash + Eq, V] FromIter[(K, V)] for Map[K, V]
```

`collect` into a map from a walk of `(key, value)` pairs. A key met twice keeps its **last**
value, as a `put` of each pair in turn would; the room is the walk's lower size hint.

### FromIter for PVec\[T, K\]

```sysl
impl[T, count K] FromIter[T] for PVec[T, K]
```

`collect` into a vector: each element pushed where it lies.

### FromIter for Set\[K\]

```sysl
impl[K: Hash + Eq] FromIter[K] for Set[K]
```

`collect` into a set: each key once, however often the walk meets it.

### Hash for PVec\[T, K\]

```sysl
impl[T: Hash, count K] Hash for PVec[T, K]
```

A vector hashes as the sequence it holds, so `pvec_of(xs).hash() == xs.hash()`.

### Index for Deque\[T\]

```sysl
impl[T] Index[usize, T] for Deque[T]
```

Subscripting reaches the bounds-checked members rather than the storage, so `d[i]` counts from the
**front** of the deque and cannot read a slot the ring is not currently using.

### Index for PVec\[T, K\]

```sysl
impl[T, count K] Index[usize, T] for PVec[T, K]
```

`v[i]` reads the `i`th element, and an `i` past the end stops the program.

### IndexSet for Deque\[T\]

```sysl
impl[T] IndexSet[usize, T] for Deque[T]
```

### Iterate for Cursor\[K, V\]

```sysl
impl[K, V] Iterate for Cursor[K, V]
```

A pair per entry rather than a reference to one, because there is no entry to refer to -- an entry
lives inside the table, and a reference into storage that `rehash` replaces is the one thing this
design exists to make impossible.

### Iterate for DequeCursor\[T\]

```sysl
impl[T] Iterate for DequeCursor[T]
```

### Iterate for ListCursor\[T\]

```sysl
impl[T] Iterate for ListCursor[T]
```

### Iterate for PVecCursor\[T, K\]

```sysl
impl[T, count K] Iterate for PVecCursor[T, K]
```

### Iterate for SetCursor\[K\]

```sysl
impl[K] Iterate for SetCursor[K]
```

### Walk for Deque\[T\]

```sysl
impl[T] Walk for Deque[T]
```

`for x in d` walks a deque from the front to the back, through the cursor `walk` answers.

### Walk for List\[T\]

```sysl
impl[T] Walk for List[T]
```

`for x in l` walks a list from its head, through the cursor `walk` answers.

### Walk for Map\[K, V\]

```sysl
impl[K: Hash + Eq, V] Walk for Map[K, V]
```

`for (k, v) in m` walks the entries, a pair apiece, through the cursor `walk` answers.

### Walk for PVec\[T, K\]

```sysl
impl[T, count K] Walk for PVec[T, K]
```

`for x in v` walks a vector from the front, a leaf at a time, through the cursor `walk` answers.

### Walk for Set\[K\]

```sysl
impl[K: Hash + Eq] Walk for Set[K]
```

`for k in s` walks the keys, in the map's order, through the cursor `walk` answers.
