---
title: The container module
summary: "`sysl.container` — `Map` and `Set` over one flat probe table, `Deque` for a queue at both ends, `Heap` for a priority queue, an immutable `List` that shares its tail, a persistent `PVec`; and `sysl.container.ring`'s `Inline`, a fixed-capacity sequence held inside its owner."
weight: 32
---

**Every declaration in `sysl.container`, with its signature:** [the generated API page](/api/sysl-container/#index). This page is the argument — what the module is for, and how its pieces fit; that one is the list.

One module, `sysl.container`, holding six types. A program names the ones it wants and gets nothing
else — what a program does not import, it does not link.

| type | is |
|---|---|
| [`Map[K: Hash + Eq, V]`](#the-map) | keys to values |
| [`Set[K: Hash + Eq]`](#the-set) | membership, and the algebra over it |
| [`Deque[T]`](#the-queue-at-both-ends) | a sequence cheap to take from at either end |
| [`Heap[T: Ord]`](#the-priority-queue) | smallest out first |
| [`List[T]`](#the-immutable-list) | never modified, shares its tail |
| [`PVec[T, count K = plain]`](#the-persistent-vector) | indexed, never modified where another version sees it, shares every node an update did not touch |

None of them is a type the compiler knows. Each is ordinary sysl over a `[]T` or a
[`Buf[T]`](/library/buf/), in files a program could have written — which is the same thing worth
saying about `Buf` itself, and it stays true as the containers get more interesting.

**There is one more thing in this namespace and it is a module rather than a type**:
[`sysl.container.ring`](/library/ring/), holding the containers of a **fixed** capacity: `Ring[T]`, a
queue laid over storage the caller supplies, `InlineRing[T, N]`, the same queue carrying its own, and
[`Inline[T, const N: usize]`](#the-sequence-held-inline), up to `N` values inside its owner. It sits
below this module rather than inside it because it declares `@no_alloc` and [a capability is a
property of the whole module](/reference/modules/#capabilities-are-a-module-property), which this
module cannot claim: all six of its types grow. `Inline` is described on this page, beside the
sequences it is chosen against, and imported from `sysl.container.ring`.

## One flat table, and why that is the whole design

`Map` and `Set` are **open-addressed**: entries live in the table, and a key is found by probing
forward from where it hashes until it turns up or an empty slot proves it is not there.

The alternative is chaining — a bucket per hash, holding its entries through references. In a
reference-counted language that costs more than it looks: a heap cell per entry, an allocation on
every insert, a release on every removal, and a walk that touches every count when the table doubles.
A flat table allocates **once**.

What makes it expressible is a variant that carries no payload. A generic container cannot make
`[K; n]` storage, because a bound may promise no value to repeat — but `Slot.Empty` needs nothing of
`K` or `V`, so `[Slot.Empty; n]` fills a table of *any* key and *any* value:

```sysl
enum Slot[K, V]
    Empty
    Dead
    Live(hash: u64, key: K, value: V)
```

Three variants rather than two, and the third is what deletion needs. A removed key becomes `Dead`
rather than `Empty`, because emptying it would end every probe that had run past it on the way to
something else. Tombstones then count against the table's load exactly as live entries do, and
`rehash` sizes from the **live** count — so a map inserted into and removed from in equal measure
settles at the size its contents deserve instead of doubling forever.

The `u64` beside each key is the hash it mixed down to. It earns its eight bytes twice: a probe
rejects a wrong slot on an integer comparison without touching either key, and a rehash re-places
every entry without hashing anything.

**A map of eight entries or fewer is not a table yet: it is a list.** Its entries sit packed at the
front of the same eight slots, in the order they were put, and a key is found by comparing it with
each in turn — nothing is hashed. Hashing a key and then comparing it anyway costs more than
comparing it with a handful of others: building a small map and looking keys up in it is faster as a
list below eight entries for integer, struct and string keys alike, and no slower at eight — most so
for long strings, whose hash reads every byte while an unequal comparison mostly stops at the
length, where a map of eight is twice as fast as a list. The
ninth distinct key builds the table, once, sized so that it does not grow again until it is three
times as full. A table never turns back into a list however much is removed from it; `clear` starts
over with a list. Nothing about this shows in what a map answers — `capacity()` says which form it
is in (eight for a list), and a walk of a list happens to follow the order the keys were put, which
is no more promised than the table's order is.

## The map

`K: Hash + Eq` is the whole requirement, and both are [core traits](/library/core/) — so every
built-in key type already qualifies, and a program's own type joins by writing the two `impl` blocks
it would write anyway.

```sysl
import sysl.container.{Map, map}

main()
    var ages: Map[string, int] = map()

    ages.put("ada", 36)
    ages.put("alan", 41)
    ages.put("ada", 37)

    println(ages.len())
    println(ages.get("ada"))
    println(ages.get("grace"))
    println(ages.get_or("grace", 0))
    println(ages.remove("alan"), ages.remove("alan"))
```

```output
2
Some(37)
None
0
true false
```

`get` answers an `Option` because a missing key is an ordinary question rather than a mistake, and
`remove` answers whether the key was there — so the second call reports `false` without failing.

**`upsert(key, init, f)` changes a value in place**: the key is given `f` of the value it had, or
`f(init)` where it had none. It is `put(key, f(get_or(key, init)))` in one probe of the table rather
than two, which is what a counter or an accumulator wants:

```sysl
import sysl.container.{Map, map}

main()
    val counts: Map[string, int] = map()
    val totals: Map[string, int] = map()

    for (word, n) in [("ada", 3), ("alan", 5), ("ada", 4)]
        counts.upsert(word, 0, _ + 1)
        totals.upsert(word, 0, _ + n)

    println(counts.get("ada"), counts.get("alan"))
    println(totals.get("ada"), totals.get("alan"))
```

```output
Some(2) Some(1)
Some(7) Some(5)
```

`f` is asked exactly once, and must not change the map itself: the slot the probe found is written
after `f` answers. Where the value is a reference type, the old value is let go as a `put` over it
would let it go.

**The annotation on `var ages` is required.** `map()` is a nullary generic, so its type arguments come
from what receives it, and there is nothing else in that line to take them from.

**A `Map` is a reference to one map, like Scala's `mutable.HashMap`.** Assigning it, passing it to a
function, capturing it in a closure or reading it out of another container gives a second name for
the same map, so what is put through one name is there through every other:

```sysl
import sysl.container.{Map, map}

note(m: Map[string, int]) = m.put("seen", 1)

val counts: Map[string, int] = map()
val alias = counts

alias.put("a", 1)
note(counts)

println(counts.len(), counts.get("a"), counts.get("seen"))
```

```output
2 Some(1) Some(1)
```

Every member that changes a map — `put`, `remove`, `clear` — takes it by value, so a `val` map is put
into like any other: `val` says the name always refers to the same map. **`copy()` is the way to a
second map**, holding the same entries and sized to them; a `Deque` has one too, and the same rule
holds for `Deque`, `Set` and `Heap`.

So **a map has no zero value**: a declaration says where its map comes from, `= map()`, and a struct
holding one is built with one.

**A container in storage the program zeroed itself is empty until it is assigned.** A `calloc`ed
block or a collector's arena holds a handle naming nothing, and every container reads that as
empty — `len()` 0, `get` and `first` `None`, `has` false, `for` visiting nothing — while assigning
`map()`, `deque()` or `set()` into it gives it storage. Growing one in place (`put`, `push_back`,
`push_front`, `add`) panics, saying to assign it first. **To empty one in a finalizer without
allocating, call `release()`**: it gives back this name's share and leaves the handle naming nothing,
where assigning a fresh `map()` would make a table nobody will free.

```sysl
import sysl.container.{Map, map, Deque, deque}
import sysl.raw.ptr_cast

extern "calloc" c_calloc(n: usize, size: usize) -> *u8

struct Scope
    names: Map[string, int]
    pending: Deque[int]

val s: *Scope = ptr_cast(c_calloc(1, sizeof(Scope)))

println(s.names.len(), s.names.get("x"), s.pending.pop_front())

s.names = map()
s.names.put("x", 1)
println(s.names.get("x"))

s.names.release()
println(s.names.len())
```

```output
0 None None
Some(1)
0
```

**An empty map holds no table at all.** `map()` allocates only the small cell every name for the map
shares — three words, whatever the key and value — and the first `put` makes its eight slots. That matters
far more than it looks, because no caller can see that they are paying: a map built inside a loop,
held in a struct that is usually empty, or made on a branch that turns out not to be taken would
otherwise be a table of slots and the `free` behind it, every time. A profile of an
interpreter that gave every block its own scope — two maps per scope, one entry each — put **27% of
its running time** in constructing and destroying maps nothing was ever read out of.

`capacity()` is how that is visible from outside, and it is the one number here that might surprise:

```sysl
import sysl.container.{Map, map}

var m: Map[string, int] = map()

println(m.capacity(), m.len())

m.put("k", 1)

println(m.capacity(), m.get("k"))

m.clear()

println(m.capacity())
```

```output
0 0
8 Some(1)
0
```

`clear` lets the table go entirely for the same reason, so a map used as scratch across a loop keeps
nothing between passes and one that is cleared and never used again costs no table at all.

`map_with_capacity(n)` **still allocates up front**, which is the point of writing it: a caller who
names a size is saying entries are coming. Eight or fewer get the list's eight slots; past that it
starts as a table sized for `n` entries, and the table is grown at three quarters full, so the storage
is twice `n` rounded up to a power of two.

A `Set` is a `Map` and inherits all of this, including the empty table and being a reference.

A `for` walks a map directly, a pair per entry, in no particular order. Every container here except
the heap implements [`Walk`](/library/core/), so `for x in c` walks the cursor `c.walk()` answers —
asked once, before the first turn:

```sysl
for (name, age) in ages
    println(name, age)
```

Each cursor is an [`Iterate`](/library/iter/), so it starts a lazy chain — `m.walk().map(p -> p.1).sum()`
— and the `Deque`'s is a [`Back`](/library/iter/#back-a-walk-from-either-end) too, walked from either
end (`d.walk().rev()`). Every container here is also a
[`FromIter`](/library/iter/#collect-and-fromiter), so a chain's `collect()` builds one: a `Map` from
`(key, value)` pairs (the last value for a key wins), a `Set` keeping each key once, a `List` and a
`Deque` in the walk's order, and a `Heap` heaped at once.

**Nothing hands out a reference into the table**, and that is deliberate rather than an omission: a
`&V` pointing into storage that a rehash replaces would be a pointer at freed memory the moment the
map grew. The cost is that a value is updated by putting it back. The matching rule is that a map
must not be modified while a cursor over it is live — doing so is memory-safe and nothing more, since
what the cursor yields in that case is unspecified.

## The set

The same table with nothing in the value column. `add` answers whether the key was **new**, which is
what makes a set the "have I seen this before" test rather than something you ask twice:

```sysl
import sysl.container.{Set, set, set_of, intersection}

main()
    var seen: Set[int] = set()

    for n in [3, 1, 4, 1, 5, 9, 2, 6, 5, 3]
        if seen.add(n)
            println("first time:", n)

    println("distinct:", seen.len())
    println("shared:", intersection(seen, set_of([1, 2, 7])).len())
```

```output
first time: 3
first time: 1
first time: 4
first time: 5
first time: 9
first time: 2
first time: 6
distinct: 7
shared: 2
```

`set_of` collapses a slice's duplicates in one line. Beside it are `union`, `intersection`,
`difference` and `is_subset` — `intersection` walks the smaller side, since the answer cannot be
bigger than that and walking the larger would ask more questions to reach it.

## The queue at both ends

**This is the module with a performance argument rather than an expressiveness one.** A queue written
over a [`Buf`](/library/buf/) takes from the front with `remove(0)`, which shifts every remaining
element down one — so a loop that pushes n things and pops them all is quadratic while reading as
though it were linear.

A `Deque` holds its elements in a ring: a head index says where the first one is, and both ends wrap
rather than move. Taking from the front advances the head and touches nothing else.

```sysl
import sysl.container.{Deque, deque}

main()
    var work: Deque[int] = deque()

    work.push_back(1)
    work.push_back(2)
    work.push_front(0)

    loop
        work.pop_front() match
            None -> break
            Some(job) ->
                println("doing", job)

                if job < 2 then work.push_back(job + 10)
```

```output
doing 0
doing 1
doing 2
doing 10
doing 11
```

That is the shape of every work list and every breadth-first walk. `d[i]` counts from the **front**
whatever the ring is doing underneath, and `first`/`last` answer an `Option` at either end. An index
past the count — through `d[i]` or `d[i] = v` — traps as an array's index does, with an array's
report (`index 5 out of bounds for length 3`) and no location ([`Buf`](/library/buf/#bounds-a-trap-here-an-option-there)).

## The priority queue

A binary heap over a `Buf`, and a **min**-heap: the three things a priority queue is actually reached
for — a scheduler ordered by deadline, a shortest path ordered by distance, an event loop ordered by
time — all want the smallest first. The largest first is a heap of
[`sysl.cmp.Rev`](/library/cmp/#rev-turns-an-order-round): `Heap[Rev[int]]`.

A tuple is ordered when its parts are, so a `(priority, payload)` queue needs no wrapper type:

```sysl
import sysl.container.{Heap, heap_of}

main()
    var due = heap_of([(30, "sweep"), (10, "tick"), (20, "poll")])

    loop
        due.pop() match
            None -> break
            Some(job) -> println(job.0, job.1)
```

```output
10 tick
20 poll
30 sweep
```

`heap_of` is **linear** where pushing the same elements one at a time is `O(n log n)`: it lays them
down unordered and establishes the heap property afterwards, sifting from the last parent to the
root.

**A heap cannot be walked, on purpose.** Its storage order is not its priority order — only the first
element is guaranteed to be anything in particular — so a cursor would hand back elements in an order
that looks meaningful and is not. Draining with `pop` is the only reading that answers truthfully,
which is why `Heap` implements no `Walk` and `for x in h` is refused.

## The immutable list

Every operation answers a **new** list and the old one is still there. Putting an element on the front
makes one cell holding it and a reference to the list that was there, so two lists differing by one
element share every cell but one:

```sysl
import sysl.container.{List, list_of}

main()
    val outer = list_of(["x"])
    val f = outer.prepend("y")
    val g = outer.prepend("z")

    println(outer.len(), f.len(), g.len())

    for name in f
        println("f:", name)

    for name in g
        println("g:", name)
```

```output
1 2 2
f: y
f: x
g: z
g: x
```

**This is the container that earns its place from reference counting specifically.** `prepend` is one
allocation whatever the length, and the count is what makes the sharing safe without either list
knowing the other exists — a cell goes when the last list holding it does. A language without it
would need a collector, or an ownership rule saying which of `f` and `g` owns `outer`, and there is no
good answer to that.

It also cannot form a cycle, which is what makes counting *sufficient* here rather than merely
convenient: a cell's tail always existed before the cell did.

`uncons` is the member to write loops with — it answers the head and the rest together, so a walk asks
one question instead of two:

```sysl
at.uncons() match
    None -> break
    Some(pair) ->
        val head, rest = pair
```

`len` is constant time. Immutability is what makes that free: a cell's tail never changes, so a length
worked out when the list was built stays true forever.

**Do not reach for this to hold a sequence and walk it.** There is no index, getting to the `i`th
element walks `i` cells, and those cells are wherever the allocator put them. `Buf` is what a sequence
wants; this is what a *shared history* wants — a scope chain, an undo stack, a search path that is its
parent's path plus a step. All three share almost everything and would copy almost everything in a
`Buf`.

## The persistent vector

`PVec[T]` is a vector that is never changed where anything else can see it. Every update answers a
**new** vector, the old one reads exactly as it did, and the two share every node the update did not
touch:

```sysl
import sysl.container.{PVec, pvec_of}

main()
    val v = pvec_of([10, 20, 30])
    val w = v.set(1, 99).push(40)

    println(v, w)
    println(v.len(), w.len(), w[1], w.get(9))

    w.pop() match
        Some((shorter, last)) -> println(shorter, last)
        None -> println("empty")
```

```output
[10, 20, 30] [10, 99, 30, 40]
3 4 99 None
[10, 99, 30] 40
```

**The shape is a 32-way radix trie with a tail**, as Clojure's, Scala's and Rust's `im` vectors are.
The elements sit in leaves of 32, a branch holds up to 32 children, and the last run of up to 32 — the
tail — sits beside the trie, so a push writes the tail and only every 32nd one moves a full leaf in. A
million elements is four levels; `v[i]` is a shift and a mask a level. `set`, `update` and `pop` copy
the path to the element they change — at most `⌈log₃₂ n⌉ + 1` nodes of 32 words — and share the rest.
Assigning or passing a vector copies four words and no element.

**A `var` is the builder.** A `(self)` member copies its path, since the vector it was handed is lent
and may be read again. The `_mut` members — `push_mut`, `pop_mut`, `set_mut`, `update_mut`,
`truncate_mut` — take `*self` and ask each node on the way down whether this vector is its only holder
([`is_unique`](/reference/memory/#asking-whether-a-reference-is-the-only-one)): a node held once is
written where it lies, one another version holds too is copied first. So a builder copied from a kept
vector copies one path at its first push and writes in place after that, and the kept one is untouched:

```sysl
import sysl.container.{PVec, pvec}

main()
    var v = pvec[int]()

    for i in 0..<100 do v.push_mut(i)

    val kept = v
    var w = v

    for i in 0..<5 do w.push_mut(i)
    w.set_mut(0, -1)
    println(kept.len(), kept[0], w.len(), w[0], w[104])
```

```output
100 0 105 -1 4
```

**One declaration serves both kinds of count.** `PVec[T]` is `PVec[T, plain]`, counted ordinarily and
kept to one thread; `PVec[T, sync]` counts its nodes atomically and is `Send` and `Share` wherever `T`
is ([a count parameter](/reference/generics/#a-parameter-may-stand-for-a-kind-of-count)), so a version
can be handed to any number of threads with no lock and no copy while its owner goes on making new ones:

```sysl
import sysl.container.{PVec, pvec}
import sysl.threads.scope

main()
    var v: PVec[int, sync] = pvec()

    for i in 0..<1000 do v.push_mut(i)

    val snap = v

    val total = scope((s) ->
        val a = s.spawn(() -> snap.iter().fold(0, (t, x) -> t + x))
        val b = s.spawn(() -> snap[999] + snap[0])
        var mine = snap

        mine.set_mut(0, 5000)
        println(mine[0], snap[0])
        a.join() + b.join())

    println(total)
```

```output
5000 0
500499
```

The shared kind refuses an element whose own count is ordinary, as any `&sync` object does:

```sysl
import sysl.container.{PVec, pvec}

struct Cell
    n: int

main()
    val v: PVec[&Cell, sync] = pvec()

    println(v.len())
```

```error
every count inside it has to be atomic
```

A vector is a [`Walk`](/library/iter/) (`for x in v`), its `iter()` is the head of a lazy chain that
also runs from the back, and `collect` builds one. It is `Eq` and `Hash` where its element is — equal
vectors hash alike, and as the slice of the same elements does — and it renders as a `Buf` does.
Equality skips any pair of subtrees that are the same node, so comparing a vector with an updated copy
of itself reads one path:

```sysl
import sysl.container.{PVec, pvec_of}

main()
    val v: PVec[int] = (0..<6).map((x) -> x * x).collect()
    val back: PVec[int] = v.iter().rev().collect()

    println(v, back, v.slice(0, 3), v.slice(2, 4).concat(back.slice(0, 1)))
    println(v == v.set(0, 0), v == v.set(0, 1), v.hash() == [0, 1, 4, 9, 16, 25][..].hash())
```

```output
[0, 1, 4, 9, 16, 25] [25, 16, 9, 4, 1, 0] [0, 1, 4] [4, 9, 25]
true false true
```

**What it costs beside a `Buf`**: a read walks the levels where a `Buf` indexes once, and an in-place
push writes a leaf slot where a `Buf` writes its storage — but keeping an old version is free here and
a whole copy there. `slice` from the front is a path, the leaf at its end becoming the tail; `slice`
from anywhere else and `concat` copy the elements they keep, since a radix trie cannot shift its
contents. The empty vector allocates nothing.

`pvec()` and `pvec_of(xs)` take their kind from what is expected of them, and are the one-thread kind
where nothing is: `val v = pvec_of(xs)` is a `PVec[T]`, `val s: PVec[int, sync] = pvec_of(xs)` the
shared one.

## The sequence held inline

`Inline[T, const N: usize]` is up to `N` values **inside the value that holds it**: an `[N]T` and a
length, of which the first `len()` slots hold a value and the rest hold nothing. There is no storage
behind it to allocate, so a struct holding one is a single piece of memory — which is what a tree's
node wants, and what a board with no heap can afford. **It lives in `sysl.container.ring`, a module
that is `@no_alloc`**, so the compiler checks that no member of it allocates.

```sysl
import sysl.container.ring.{Inline, inline}

struct Leaf[K, const B: usize]
    keys: Inline[K, B]
    kids: Inline[usize, B + 1]

var leaf: Leaf[string, 2] = Leaf(inline(), inline())

leaf.keys.push("pear")
leaf.keys.insert(0, "apple")
leaf.kids.push(7)

println(leaf.keys.len(), leaf.keys.is_full(), leaf.kids.capacity())
println(leaf.keys.try_push("plum"))
println(leaf.keys.remove(0), leaf.keys[0], leaf.keys.pop(), leaf.keys.pop())
```

```output
2 true 3
Err(plum)
apple pear Some(pear) None
```

**Its members are `Buf`'s, by name**: `push`, `pop`, `insert`, `remove`, `swap_remove`, `truncate`,
`clear`, `get`, `first`, `last`, `b[i]` and `b[i] = v`, `view()` and `view_mut()` over the filled part,
`for x in b`, with `capacity()` and `is_full()` for the bound a `Buf` does not have. The capacity may be
a literal, a value parameter of the holder, or [a computation over
one](/reference/generics/#what-may-be-written-with-n), as `B + 1` is above.

- **A slot past the length holds no value.** A value is moved into its slot and moved out of it, so a
  removed element is let go of at the removal, and when the buffer goes it lets go of exactly the
  elements it still holds, lowest index first. An `Inline[&Handle, 8]` holding three handles keeps
  three alive, not eight.
- **A push onto a full buffer stops the program**, with `panic: push onto a full Inline, whose capacity
  is 2`, and so does an `insert` into one. A buffer that is full when something pushes is a bound the
  program got wrong, exactly as an index past the length is. Where being full is expected, ask
  `is_full()` first or use **`try_push` and `try_insert`**, which answer a `Result[unit, T]` and hand
  the value back in `Err`, the buffer left as it was. (`InlineRing.push_back` answers a `bool`
  instead, because [a full ring is a state, not a failure](/library/ring/#a-full-ring-is-a-state-not-a-failure).)
  An index past the length still traps in the `try_` forms: that is not a question of capacity.
- **A fresh one is `inline[T, N]()`**, or `inline()` where the type is known. A plain `var b: Inline[T,
  N]` is an empty buffer too wherever `T` has a zero value. Where it has none — a `&T`, an enum with no
  variant at zero — that declaration is refused with *"Inline[&Res, 3] has no zero value, so 'b' needs
  an initial value"*, and `inline()` is the initial value it means.
- **A copy is its own buffer.** The slots are part of the value, so assigning one, passing one and
  returning one copy all `N` of them, and `for x in b` walks a copy made when the walk began. `view()`
  and `view_mut()` do not copy: they are slices of the buffer they were taken from. A large capacity
  belongs in a box or a `static var`, not on a small stack.
- **It allocates nothing and builds for a bare machine**: its module is `@no_alloc`, a `@no_alloc`
  module may import it, and a struct holding one compiles for `thumb-freestanding-softfp` with no heap.

```sysl
import sysl.container.ring.{Inline, inline}

struct Res
    n: int

impl Drop for Res
    drop(self) = println("closed", self.n)

run()
    var open = inline[&Res, 4]()

    open.push(Res(1))
    open.push(Res(2))
    open.push(Res(3))
    println("removed", open.remove(1).n)
    println("leaving with", open.len())

run()
```

```output
removed 2
closed 2
leaving with 2
closed 1
closed 3
```
