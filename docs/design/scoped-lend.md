# Lending a read-only counted graph to scoped threads — design

**Status: decided (§8); being built in stages (§7).** The gap is pf2's G1
(`docs/design/parallel-front-end.md` on `pf2-parallel-front-end-design`, § 4.2), and it is the open
question Q3 of `scope.md`: a scoped child may borrow a view today, but not a `&T`, a `string` inside a
struct, a `Buf` or a `Map`.

## The design — one choice (decided, §8)

**An implicit lend at a `@scoped` capture, read-only for the whole scope, keep-what-you-read, with
counts made atomic for the lend's duration** — by a process-wide flag (alternative D of §6) or, as
stage 0's measurement chose (Q1), by a per-object mark (C), which has D's surface exactly. It is chosen
on language grounds only — soundness, the clarity of the rule, what it lets people write, and fit with
sysl's ownership model; §6 gives each loser's reason on those grounds. It is **additive**, and it
ships in 0.14.8 (§7, Q7).

| question | the choice | why |
|---|---|---|
| the surface | **none new**: a `@scoped` closure (`Scope.spawn`'s `f`) may capture a `&T`, a `Buf`, a `Map`, a struct holding them, and the scope body may keep using them. Such a capture is **lent** | p2 — the program people write first — compiles as written. A program refused today becomes accepted; nothing accepted today changes |
| what a lend forbids | **every write to what the lent value reaches, anywhere in the scope** — the body, every child, every function they call — until the scope returns | the counts are made safe by the runtime (below); the writes are the race no runtime can fix |
| what a lend allows | **reading, and keeping what was read**: a `&Ty` read out of a lent `Map` may be pushed into the child's own `Buf`, returned as its answer, held after the scope | §2's probe: a count is taken inside `Map.get` and `Map.find` themselves, so a "never take a count" rule refuses the most basic read there is |
| how the counts stay sound | **while any lend is live, a count change on a type a lend can reach is atomic**, chosen at run time by one process-wide counter, `@arc.lending`; outside a lend the same code takes the plain path | the counts are taken in library generics compiled once for every caller; only a run-time choice reaches them all without a second copy of every function |
| where the cost lands | only in a program that lends, and only at count changes of the types a lend reaches | `arc_maybe` already sets the precedent: emitted only into a module that holds a view |
| additive? | yes: only programs refused today change; ships in 0.14.8 (Q7) | §7 (reported, not a criterion) |

The brief's starting direction — "inside, reads take no count; anything that would need a count is
refused" — is **not** what this note proposes, and §2 is the evidence. Count-free reads stay what
they are today: an optimisation the borrow inference makes where it can prove one, which makes a lent
read cheaper, never a condition of its being allowed.

## 1. The gap, as the probes found it (installed 0.14.6)

| probe | what it writes | answer |
|---|---|---|
| p2 | a `&Tables` (a `Map[string, int]`) captured by two scoped closures | `a closure shared between two domains may be called from either, so every count it captures has to be atomic — but the 't' it captures reaches a '&Tables', whose count is not. Hold it as a '&sync Tables'` |
| p7 | p2 with `val t: &sync Tables` | `'&sync Tables' may be reached from two domains at once, so every count inside it has to be atomic — but its 'names' is a 'Map[string, int]', which is shared through a count that is not atomic, so it crosses into a '&sync' only guarded by a 'Mutex'` |
| p3 | `&sync Frozen[&Decl]` | `… but it holds a '&Decl', whose count is not. Hold it as a '&sync Decl'` |
| p6 | an `@unchecked(Share)` gate around `&Tables` | compiles, prints `8`, and races: `look` copies a string out of the map with a plain count change on an object two threads reach |
| p1 | each child builds its own `Buf[&Node]`, the join moves it back | works |

The consumer is pf2's stage D: `untouched_summary`'s, `check_keeps`'s and `fpa_analyze`'s per-function
walks on P workers, reading `TFunc` bodies, `tables`, `dropping` and the rest of the 76-field
`Analysis`, each worker writing only its own summary buffer.

## 2. Where a read-only walk takes counts today

`<scratchpad>/g1/walk.sysl`, a graph shaped like the compiler's — a `Map[string, &Ty]`, each `Ty` a tree
of `&Ty` children in a `Buf` — walked read-only 1000 times, then three lookups kept into a `Buf`:

```sysl
struct Ty
    name: string
    kids: Buf[&Ty]

struct Tables
    types: Map[string, &Ty]

size(t: &Ty) -> int
    var n = 1
    for k in t.kids do n += size(k)
    n

depth_of(tb: &Tables, name: string) -> int = tb.types.get(name) match
    Some(t) -> size(t)
    None -> 0

collect(tb: &Tables, names: []string, out: Buf[&Ty])
    for nm in names
        if tb.types.get(nm) is Some(t) then out.push(t)
```

`SYSL_COUNT_RETAINS=1 sysl run --explain-borrows walk.sysl`:

```
walk.sysl:19:49: argument 'tb.types' of 'get' needs no count: 'get' writes no field on its way
sysl: 2020 retains, 2182 releases (atomic 0/0, views 3/59)
```

What that shows, read with `sysl emit-llvm`:

- **The tree walk is already count-free.** `size` iterates 51 nodes per call, 51 000 in all, and none
  of them is counted: `for k in t.kids` and the recursive call borrow (`size$$sysl` has no
  `arc.retain`). The held-argument rule (`plus0_locals.sysl`'s `held_backed`, BI3) lent `tb.types` to
  `get` with no count.
- **About two counts per lookup remain, and both are inside the library**, not in the program's code:
  `MapCore.find` takes a share of the stored key string it compares (`arc.retain_maybe`, a key the
  *map* owns), and `Map.get` answers an owned `Option[&Ty]` (`arc.copy.sysl$Option.ref.Ty`), which
  `depth_of` gives back after `size`.
- **The three kept lookups take three counts** (`out.push(t)`), which is the program's intent.

So a rule that refuses whatever would take a count refuses `tb.types.get(name)` — the read every
consumer starts with — because the count is taken in `MapCore.find`, a generic body compiled once
for every caller. Making that writable without a run-time choice needs **a second, count-free copy of
every library function a lent value may reach** (a "lent mode" through every monomorphised body), and
a borrowed-answer form of `get` (`borrowed-return.md`) before even the first probe passes. And it
would still refuse the stage-D shape: a worker that records "this call reaches that `&TFunc`" in its
summary keeps a lent reference, which is exactly what that rule forbids.

## 3. The rule, as the reference page would state it

To be added to `reference/memory.md` after § "A scoped thread borrows a view", and to
`library/threads.md` § Scoped threads.

> **A scoped thread may be lent a reference.** A closure handed to a `@scoped` parameter — the one
> `Scope.spawn` takes — may capture a `&T`, a `Buf`, a `Map`, a `string`, and a struct or tuple of them,
> beside what it could capture before. It is not given a share: it is **lent** what the reference
> reaches, for as long as the `scope` call lasts.
>
> **Everything a lent reference reaches is read-only until the scope returns** — in every child, in
> the scope's own body, and in every function either calls. A field assigned, an element stored, a
> `push`, a `put`, a `*self` member called on something it reaches: each is refused. Writing what a
> child made itself is not affected, nor writing through an `Atomic`, a `Mutex` or a `@guards` field
> the graph holds, which are written through their members as through a `&sync T`.
>
> **What is read may be kept.** A reference read out of a lent graph is an ordinary `&T`: a child may
> push it into a `Buf` of its own, answer it from `join`, or hand it to anything. While the scope runs,
> every count taken on what a lent reference reaches is taken atomically, which the compiler arranges
> without being asked; once the scope returns those counts are plain again.
>
> **The scope's own frame holds the lent value still.** A lent `var` may not be assigned inside the
> scope, and a scope body that lends may not `await`.

Compiles (p2, unchanged):

```sysl
import sysl.container.{Map, map}
import sysl.threads.scope

struct Tables
    names: Map[string, int]

lookup(t: &Tables, name: string) -> int = t.names.get(name).unwrap_or(-1)

val t: &Tables = Tables(map())
t.names.put("f", 1)
t.names.put("g", 2)

val r: int = scope((s) ->
    val a = s.spawn(() -> lookup(t, "f"))
    val b = s.spawn(() -> lookup(t, "g"))
    a.join() + b.join())

println(r)
```

```output
3
```

Compiles — a child keeps what it read, in a buffer of its own, and hands it back:

```sysl
val picked: Buf[&Ty] = scope((s) ->
    val a = s.spawn(() ->
        val out: Buf[&Ty] = buf()
        if tb.types.get("a") is Some(t) then out.push(t)
        out)
    a.join())
```

Compiles — writing what the child made, and writing after the scope:

```sysl
val n = scope((s) -> s.spawn(() ->
    val mine = Ty("copy", buf())
    for k in tb.types.get("a").unwrap().kids do mine.kids.push(k)
    mine.name = "renamed"
    mine.kids.len()).join())

tb.types.put("c", Ty("c", buf()))
```

Refused — a child writes what the lent graph reaches:

```sysl
scope((s) -> s.spawn(() -> tb.types.get("a").unwrap().name = "x").join())
```

```error
this '=' writes a field of a 'Ty' that 'tb' reaches, and 'tb' is lent to the threads of this scope, which may be reading it at the same moment. Make the change after the scope returns, or build a 'Ty' of the child's own and write that
```

Refused — the body writes while a child reads:

```sysl
scope((s) ->
    val a = s.spawn(() -> lookup(t, "f"))
    t.names.put("h", 3)
    a.join())
```

```error
this 'put' writes through 't', which this scope lends to the thread spawned at <line>:<column>, and that thread may be reading it at the same moment. Make the change before the scope or after it returns
```

Refused — a call the compiler cannot see into:

```error
'visit' is called through a closure the compiler cannot see into, so it may write what 'tb' reaches, and 'tb' is lent to the threads of this scope. Call a function by name, or make sure no closure of this type writes what 'tb' reaches
```

(The span is the call; the note names the function in whose body the opaque call sits, from
`EdgeWrites.opaque_in`.)

Refused — reassigning the lent local:

```error
'tb' is lent to the threads of this scope, so it may not be assigned until the scope returns
```

Refused — suspending:

```error
this 'await' suspends a scope that lends 'tb', and another task on this thread could write what it reaches while the scope's threads read it. Finish the scope before awaiting
```

## 4. What the compiler must prove, and what it has already

### 4.1 The capture is lent, not shared

`sharing.sysl`'s `lent_walk` (line 204) already asks a `@scoped` closure's captures "as what they are:
lent, not shared" — for views, whose owner word it nulls. The change: a `&T`, `Buf`, `Map`, `string`
or a struct of them at a `@scoped` site is classified `Lent(origin)` instead of being sent to
`share_walk`. A `&sync`, an `Atomic`, a scalar and a view keep their present answers. A `&Fn` reached
through a lent graph may be called; the call is checked like any other (Q4).

### 4.2 Nothing the lent value reaches is written in the scope

`scope.md` § 2 "Shared and written" already makes a **per-origin check over the whole scope — the
body, every child, every function the lent scope is passed to** — for views. A lent reference is an
origin of the same kind, always in its "only read" case. What is new is what "written" means:
for a view it is an element store; for a reference it is **a write to anything the reference
reaches**, which only an interprocedural summary can answer.

That summary exists: `borrowing.sysl`'s `EdgeWrites` (line 2708), solved over the whole program by
`untouched_summary`'s fixed point, answers for every function which edges (`EdgeKey`: a type's
field), which by-value containers (`within`) and which counts (`counts`) it may write, or `opaque`
with the function whose body hides the code (`opaque_in`). The probe's
`'get' writes no field on its way` is that summary answering about a precompiled `Map.get`.

**The check**: a write in the scope's call tree is refused when it may land in an object the lent
value reaches. "May reach" is answered in two layers:

1. **By type**: an edge `Ty.name` is reachable when `Ty` is in the type closure of a lent capture's
   type (the closure `type_reaches` already computes for held arguments). A write to an edge of a
   type no lend reaches is never refused.
2. **By freshness**, for the edges layer 1 cannot clear: a write whose base is an object made inside
   the scope's call tree since the scope began, and never read out of a lent graph, is allowed. This is
   what lets a child build `Ty`s and push into its own `Buf[&Ty]` — whose `BufCore.ref.Ty` edges are
   the same keys the lent `kids` buffers have. The +0 locals analysis already tracks `fresh` values
   (`plus0_locals.sysl`, `Plus0.fresh`); the lend check needs that answer for a callee's parameters
   too ("writes through `p` only where `p` is fresh"), which `EdgeWrites` does not yet carry.

**The main implementation risk is `opaque`.** `EdgeWrites` widens a summary to opaque past
`EdgeLimit`, and its own comment names the reason: "a call through a closure of a type the whole
program makes many closures at (the compiler's own walks) reaches most of the program". Stage D's walks
are exactly those. Opaque is the top, so the check refuses it. Stage 0 below measures, before anything
is built, how many of the three walks' call trees are opaque today; if most are, the closure-typed
walk (`walk_texpr` and its visitors) needs a sharper summary first, and that is the critical path.

### 4.3 The counts

**A count change during a lend.** Every count on what a lent value reaches is changed by more than
one thread, by code compiled once for every caller (§2). The runtime makes those changes atomic for
the length of a lend:

- **`@arc.lending`**, one process-wide word, is incremented (relaxed) by `scope` before its first
  child starts and decremented after its last join. Thread start and join are the happens-before
  edges; the flag itself needs no ordering.
- **`arc.retain_lent` / `arc.release_lent`**: load the flag; zero → the plain body of `arc.retain` /
  `arc.release`; non-zero → the body of `arc.retain_sync` / `arc.release_sync` (`atomicrmw add
  monotonic`; `sub release`, `fence acquire` before the reap). Both already exist in
  `arc_runtime.sysl`; this is their composition.
- **`arc.retain_maybe` / `release_maybe`** (strings' owners and views'): the present test
  `count < 0` becomes `count < 0 || lending != 0`.
- **Where they are emitted**: at every count change whose static type is in the **lent closure** —
  every type reachable from a type some `@scoped` site lends — and nowhere else. A program that never
  lends has no lent closure and its IR does not change at all. In the compiler, `Type`, `TFunc` and
  `Analysis` reach most of the program's types, so most of its count changes would take the test.
- **Compact boxes** (`compact_box.sysl`) of a lent type are not compact: the existing exclusion
  "nothing weakens / `&sync`s / erases it" gains "nothing lends it". Their `arc.release.<T>` drain
  has no flag test to add.
- **Weak references** (`arc.weak_retain`, `weak_release`, `arc.upgrade`, `arc.unshare`) of a lent
  type take the same choice: `upgrade` becomes a compare-and-swap loop when the flag is set.
- **Static boxes** (`emit_static.sysl`'s `box_const`, count 1, never given back) are lent like any
  other; their count is changed atomically during the lend like any other.

**Why this is sound.** Before the scope, every count change is the lender's. `scope` raises the flag
before starting a thread, so every child sees it raised. During the scope, every thread that can
reach a lent object — the children, which reach it only through the lend, and the body — changes its
count atomically. Threads outside the scope cannot reach it: a non-`&sync` reference never crossed to
them. After the last join the flag falls, and the join orders every child's changes before the
lender's next plain one.

**Why nothing is freed during the lend.** The lender's frame holds the lent capture's share for the
whole `scope` call (it may not be reassigned, §3), and nothing it reaches is written, so every
interior object keeps the shares its holders give it. A count may rise and fall, never to zero. So no
`Drop` of a lent object runs in a child, and the reaper's per-thread worklist (`arc_runtime.sysl`
line 32) only ever sees a child's own objects.

**Counts that still happen, and are cheaper than today.** The borrow inference keeps working
unchanged: the 51 000 child-loop reads of §2 still take no count; the two per lookup take an atomic
one instead of a plain one. The hot-line contention pf2 worries about (every worker changing the same
`Type`'s count) is bounded by those leftover counts, not by every read.

### 4.4 What is NOT needed

- **No new type, sigil or qualifier.** There is no `&lent T`; the reference read out of a lent graph
  is an ordinary `&T`, and the static check is about the scope's call tree, not about types.
- **No graph walk.** A per-object mark (the sign bit `share.copy` already sets on strings) would also
  work, but needs a walk of the whole lent graph at the start of the scope and again at the end;
  `Analysis` at stage D is most of a 3.7 GB heap (pf2 § 4.4). See §6.

## 5. Interactions

| meets | answer |
|---|---|
| **`&sync T`** | unchanged. A `&sync` inside a lent graph is counted atomically always; a write through it follows the `&sync` field rule, not the lend's |
| **`Frozen[T]`** | `&sync Frozen[&Decl]` is still refused (it promises sharing outside any scope). A plain `Frozen[&Decl]` may be lent; its elements are read-only already |
| **`Share` / `@unchecked(Share)`** | unchanged. A lend does not make a type `Share`; it is a property of one scope. p6's gate becomes unnecessary — the docs say so, and say the gate still races |
| **scoped closures that write views** | `scope.md`'s per-origin rule is unchanged; a lent reference is one more origin, always read-only |
| **`join` moving answers back** (p1) | unchanged. An answer holding a lent reference is moved, and its count was taken atomically |
| **a child spawning on the scope** (nested scope, `scope_nested`) | the flag is a counter, so nested and concurrent lends compose; a grandchild is in the same scope's call tree and under the same read-only check |
| **a scoped child starting a `threads.spawn` thread** | the lent value cannot be handed to it: `spawn(&f, &st)` is `@crossing(arg)` and still refuses a non-`&sync` reference |
| **async / Task domains** | a lending scope body may not suspend (§3). A child is a thread, not a task, and cannot `await` a task of another domain any more than today |
| **generics** | the read-only check and the lent closure are per monomorphised instance, as `EdgeWrites` already is. A generic called on a lent value is checked as its instance |
| **closures inside the scope** | a closure called directly is in the call tree. One called through a value the summary cannot follow is `opaque` → refused (§4.2) |
| **trait objects** | a call through `&Trait` is answered by `table_targets` (closed world: every implementation's summary). Open world — a `.syslib`, `build-c`, `emit-header` — has no tables, so the call is opaque and refused. Lent types that are erased into a trait object put every implementation's concrete types in the lent closure |
| **`Drop` types** | lent like any other; none is dropped during the lend (§4.3). A child's own `Drop` values drop as today |
| **`@unique` types** | a lend of a `@unique` value takes no share at all; nothing changes. A `@unique` reached through a lent graph is read in place |
| **module storage** | a module `var` read in a child that reaches a lent graph is in the same check; a write to it is refused. A module-level `val` lent is lent like a local |
| **bare-metal targets** (`marks_shared` false, Armv6-M) | no indivisible word change: a lend is refused there with the board refusal's wording, as `share.copy` is today |
| **the C boundary** | a lent value handed to an `extern` is refused unless the parameter is a const pointer or a view (Q5) |

## 6. The alternatives, judged as language

Judged only on soundness, the clarity of the rule, what it lets people write, and fit with sysl's
ownership model. Implementation size, compiler cost and how much code would change are not weighed.

| alternative | sound? | the rule a reader learns | what it lets people write | fit with sysl's model | verdict |
|---|---|---|---|---|---|
| **D. Implicit lend, read-only scope, keep-what-you-read, atomic-while-lent** | yes (§4.3) | one sentence: *what a scoped child borrows is read-only until the scope returns; anything read may be kept* | p2 as written; `Map.get`; keeping a `&TFunc` in a summary; answering it from `join` | the view lend of `scope.md` extended to references: same capture site, same per-origin whole-scope check, `&T` stays one counted reference, borrow inference stays an optimisation | **chosen** |
| **A. Count-free borrow, keeping refused** (the brief's starting direction) | yes | "a lent reference may be read through but never copied" — but whether a read copies is decided inside library code the reader never sees (§2: `Map.get` copies) | not `t.types.get(name)`, not keeping anything read | makes an optimisation (+0) into a rule of the language, so a program's legality changes as the borrow inference gets better or worse | loses: refuses the basic read, and its rule is not visible in the source |
| **A′. A `&const T` reference kind** (deep read-only, `[]const T`'s counterpart; reads through it answer `&const U`) | yes | local and type-checked — the clearest rule of all at a single site | p2 only after every library member is marked reading or writing and every generic answer is adapted (`Map[K, &V].get` on a `&const Map` answering `Option[&const V]`) | a second reference kind with const-polymorphism through every generic: the C++ `const`/overload burden. sysl's `&T` methods do not distinguish reading from writing today, and its ownership model is inferred, not annotated | loses: the price of the local rule is a permanent second spelling of every reference, for a guarantee that is only needed for the length of one scope |
| **B. `&sync` everywhere** | yes | a type says "shared for ever" about data shared for one scope | p2 only with a `Mutex` around every `Buf`/`Map`, so reads go through locks | misstates the data: `&sync` means "reached from many domains at any time", and the read-only `&sync` field rule forbids building the graph | loses: wrong meaning for the data, and every count atomic for the program's life |
| **C. Per-object mark (the string sign bit set by a walk)** | yes | identical to D's | identical to D's | identical surface; but a `scope` call costs a walk of everything lent, at entry and exit — a hidden cost proportional to the heap, at a call that reads as constant-time | loses to D on the cost model the language presents: D's cost is per count change, where the reader sees one |
| **E. Rust: `thread::scope` + `&T: Sync`** | yes | `&T` is uncounted; `Rc` is `!Sync` | — | sysl's `&T` is counted, so a borrow here is A; Rust's own `Rc` is refused across threads for exactly p2's reason | not available to sysl's model; the comparison explains why a run-time half is needed |
| **F. Swift: `Sendable` classes** | yes | a class crossing a task must be `Sendable` (immutable, `final`), retained atomically always | — | B with an immutability check | loses for B's reason |
| **G. Copy into each worker** | yes | "a child gets a deep copy" | everything, but identity is lost — a `&TFunc` kept by a child is not the parent's `&TFunc` | contradicts sharing by reference | loses: changes what the program means (identity) |
| **H. Fork** | yes | processes, not threads | nothing comes back without serialising it | outside the language's thread model | loses for this case; stays pf2's answer for lowering |

### The two closest calls

- **D against A′.** A′'s rule is checked where it is written; D's is checked over the scope's call tree,
  so a refusal can name a write two calls deep. D is still the better language for sysl: the same
  whole-scope check already governs views in `scope.md`, the same kind of inferred summary already
  decides `keeps` and borrowing, and every refusal names the write, the lent value and the spawn.
  A′ would add a reference kind every library type must learn to answer, to protect data that is
  read-only only while one scope runs.
- **Implicit against an explicit `s.lend(t)`.** Implicit: the capture already names the value, as it
  does for a view lent today, and the first refusal names the lend. An explicit call would be a second
  way to say what the capture already says.

### Not weighed, reported

The flag test costs the serial path of a lending program one global load and branch at count changes
of lent types; the per-object mark would not. That is a performance fact, not a language one, and
stage 0 measures it (§7). It does not change the choice: C has D's surface, so a switch later would
change no program (Q1).

## 7. Implementation plan

Each stage is a branch with its own tests and reference text, landed by the train.

**Stage 0 — measure before building (no compiler change; one agent, ~1 day).**
- The opacity census: a debug print in a stage-1 build of `edge_writes` for the call trees of the three
  stage-D walk functions — how many are `opaque`, and which `opaque_in` makes them so. **This decides
  whether stage 2 is a check or a summary rewrite.**
- The serial tax: hand-patch the IR of the compiler (`emit-llvm` of `compiler/`) so `arc.retain`/
  `arc.release` load a global and branch, build, and time a self-build against the unpatched IR.
  Accept under 1 %; above it, alternative C.
- The leftover counts: `SYSL_COUNT_RETAINS=1` on the compiler's own build, with the checks phase
  bracketed (`force_retain_counting`), to size the atomic traffic stage D would add.

**Stage 0 — measured (2026-12-02, installed 0.14.6 building this branch; marshal jobs 13287, 13305,
13318, 13304).**

- **The opacity census.** A stage 1 printing every `EdgeWrites` answer after the fixed point, built
  over `compiler/` (24 224 functions, closed world; plus two 3 240-function solves of the library).
  The three walks' call trees are one tree in practice — through the `TWalk` closures each reaches
  ~12 450 functions — and **15 of the 16 walk roots are opaque** (`walk_block_stmts`, `walk_texpr`,
  `touch_node`, `keeps_of`, `summary`, `walk_func`, `fpa_callees`, …; only `touch_statement` is
  precise). 3 664 of the tree's functions are opaque. The causes, as they reach the tree's functions:
  1. **the size cap, `EdgeLimit` = 64** — 1 952 functions, 1 668 of them widened inside an SCC with
     no origin named. A cap, not a write: these answers would be precise with a larger or structured
     summary;
  2. **a store through a pointer a cast made** — 859 (16 origin bodies in the tree);
  3. **every foreign call distrusted** — 798 (24 origins: `sysl_stdout_write`, `getenv`, …). The
     whole program is solved in the distrusting mode because some C-entered function is not quiet,
     so even a print is opaque;
  4. **a release that may run a destructor** — 55 (43 origins).

  So **stage 2 is a summary rewrite before it is a check**: the cap must become a structured answer
  (per-type edge sets rather than a 64-item list), the distrust must be narrowed to the foreign calls
  that can reach a C-entered writer, cast stores must be attributed to the types they cast to, and a
  destructor's writes must be the destructor's summary (BI5). The check itself stays as §4.2 says.
- **The serial cost of the flag** (emit-llvm of `compiler/` — the compiler's own work, no clang — by
  two stage 2s from one source, one whose plain `arc.retain`/`arc.release` load a global and branch;
  three interleaved runs each, medians): **+3.96 % instructions retired** (4 598.4 G against
  4 423.2 G), **+2.3 % to +6.2 % cycles** per pair. Above 1 %: **Q1 selects the per-object mark.**
  The same patch testing the count's own sign bit instead (the mark's test): **+1.5 % instructions,
  +1.06 % cycles, +0.9 % wall** (medians). These are upper bounds — every count change tested, where
  a lending program tests only the lent closure's — and in the compiler the lent closure is most types.
- **Residual counts in the probe walk** (`walk.sysl`, 23 000 node visits over 1 000 lookups, three
  kept): `2630 retains, 2817 releases (atomic 0/0, views 102/180)`; the node walk itself takes no
  count (`--explain-borrows`: `get` needs no count). About two count changes per lookup and one per
  kept reference, which is the traffic a lend makes atomic.

**Stage 1 — the runtime half (~400 lines + tests).**
`arc_runtime.sysl`: `@arc.lending`, `arc.retain_lent`/`release_lent`, the `retain_maybe` and weak
changes. `emit_arc.sysl`: the lent closure (a `Set` of type keys computed in `codegen_into` from the
`@scoped` lent captures), and the choice of the `_lent` pair at emission. `compact_box.sysl`: the
exclusion. `scope.sysl`: raise and lower the flag (an `extern`-free intrinsic, as `Atomic` is).
Inert until stage 2 lets a capture be lent; testable with an internal-only attribute.

**Stage 1 with the mark (what stage 0 selected).** The `_lent` pair is the existing
`arc.retain_maybe`/`release_maybe`, emitted at count changes of lent-closure types. The new parts: a
mark walk at the lend (set the top bit on each counted object the lent captures reach that is not
already marked, recording each in a list) and an unmark walk of that list after the last join — only
what this lend marked, so a string owner `share.copy` marked for ever, and a nested lend of an
already-lent object, are left alone; the walk reaches erased objects (trait objects, closure
environments) through a per-type mark hook beside the drop hook, which the header does not carry
today. Weak `upgrade` and compact boxes as above.

**Stage 1 — built (the runtime and the lowering; `emit_lend.sysl`, `arc_runtime.sysl`'s `arc_lend`).**

- **The capture.** A closure written at a `@scoped` argument whose captures a `&sync Fn` would be
  refused is filed `$closureNlends` (`closure.sysl`'s `lent_closure_base`) and crosses as it is
  (`sharing.sysl`); a closure every capture of which crosses already is unchanged, so no program
  accepted before changes. Its views are borrowed as a `borrows` closure's are. Its last field,
  `$lend`, holds the lend's record. The only check of §5 built now is Q5: a lent capture handed to an
  `extern` through anything but a `*const T` or a `[]const T` is refused (`refuse_lent_to_c`).
- **The mark.** A lend's mark is the count's top two bits (`lend_mark`): the top one selects the
  atomic path of the existing `arc.retain_maybe`/`release_maybe`; the second says the mark is a lend's,
  so `share.copy` still copies such an owner (in a lending program only, `share_wanted` tests it), and
  a marked count never equals the last share's, so nothing marked is torn down.
- **The walk.** Where the closure's box is made (`emit_box.sysl`, heap or frame), `arc.lend.open`
  makes a record, each capture is walked through its type (`lend_walk_at`) handing every counted
  object to `arc.lend.visit` — which marks a live, unmarked one and records it with the walk of its
  payload (`arc.lbox.<T>`) — and `arc.lend.drain` runs the recorded walks in order: the record is the
  worklist, so depth costs record length, not stack, and a cycle stops at a marked object. An object
  already marked (an outer lend's, or `share.copy`'s for ever) is not recorded. A `&sync`, a task and a
  guarded field are not walked. A `Buf`'s core is walked over its live prefix only.
- **The unmark.** The closure box's hook (and its frame form) calls `arc.lend.close` before letting go
  of the captures: the scope has joined the child by the time the last share of the closure goes.
- **Erased objects.** The box header is **unchanged** (`{ count, hook, weak }`): a trait object or a
  closure in the lent graph is walked through the identity word its table begins with
  (`arc.lend.erased`, one test per counted table of the program); an identity the program laid no
  table for stops it. A mark hook beside the drop hook would have changed every program's boxes and
  the precompiled code that makes them, which the byte-identical requirement rules out.
- **The counts.** The lent closure (`note_lends`) is every box payload the lent captures reach, every
  erased type where a trait object is reached; a count change on one is the `_maybe` pair, its weak
  pair and `upgrade` the `_lent` forms (`upgrade` a compare-and-swap when marked). A lent type is never
  compact.
- **Precompiled bodies.** A program that lends links no precompiled half — the standard module's or a
  root's — and lowers every body it reaches itself (`set_lend_from_source`): the artifact's bodies
  change counts with the plain pair. A program that lends nothing links the artifact as before, and
  its `emit-llvm` is byte-identical to 0.14.8's.
- **Built in stage 2** (`lend_check.sysl`, `tests_lrw_lend_read_only.sysl`): the read-only check of
  §4.2 by type and by freshness, over each scope's body and every child it starts, and the
  reassignment and Armv6-M refusals of §3 and §5. What a lend reaches is the object types its captures
  reach (stopping at a `&sync`, a task, a guarded field); a view captured as it is stays `scope.md`'s
  borrowed origin. A write is allowed into an object the writing call made after any lend it started
  (`early_locals`), and the answer crosses calls as what each function writes through each parameter
  and what its answer may point at, and crosses fields where every store into the field stores a
  made value. Module storage is a provenance of its own, lent only where a capture may come from it.
  A call that never returns is not followed. The `await` refusal is written but cannot be reached: a
  scope's body is a closure, which cannot be `async`.
- **The edge summary the check rests on** (stage 0's findings) no longer widens an answer for its
  size, for a callback, for a cast store or for a destructor (`borrowing.sysl`). The check keeps its
  own answers (`LendSum`) because it needs what `EdgeWrites` does not carry: every store, counted or
  not, and the freshness of what a parameter and an answer point at.

**Stage 2 — the static half (~800–1200 lines + tests, plus the summary rewrite stage 0 found).**
`sharing.sysl`'s `lent_walk`: the `Lent` classification. `scope.md`'s per-origin check extended with
reference origins, using `EdgeWrites` with the type layer and the freshness layer (§4.2); the
freshness answer for parameters added to the summary. The diagnostics of §3, each pinned. The
`reference/memory.md` and `library/threads.md` sections with executable `output`/`error` blocks.

**Tests — the axes.** Capture shape (`&T`, `Buf`, `Map`, `string` in a struct, struct of a view and a
`&T`, `[]&T` view, `Frozen`) × where the write is (child, body, grandchild, callee two deep, generic
instance, trait object closed/open, closure value, `extern`) × what is written (field, element,
`push`, `put`, `*self` member, `Atomic`/`Mutex` member — allowed, a fresh object — allowed, a
fresh `Buf` of the lent element type — allowed) × count (kept into a `Buf`, answered from `join`,
dropped, weak upgraded) × target (host, a `thumb` target that refuses) × build mode (program, test
build, `.syslib`, `build-c`). Run under TSan (`tests_tsn_tsan_fence.sysl` shows the harness) with
two children hammering lookups — the test that fails before stage 1. `SYSL_COUNT_RETAINS` pins
`atomic N/M` non-zero inside a lend and zero outside. Every probe of this note lands in the suite.

**Tests that change meaning** (found by grepping for today's refusal at a scoped site): `tests_sce_scoped_emission.sysl`
(358, 388, 410, 419), `tests_lsw_lent_struct_views.sysl` (350, 363, 376), `tests_tsp_thread_scope.sysl`
(200), `tests_shs_shareable_strings.sysl` (307). Each pins a scoped capture of a `&T` / `string` /
`[]&T` being refused; each becomes an accepted read, and a write cell beside it pins the new refusal.

**Can it be 0.14.x?** Yes, as an addition:
- every program refused today that becomes accepted is one with a `@scoped` capture of a counted
  reference — nothing accepted today changes meaning;
- a program that never lends gets no new IR (the lent closure is empty), so `tests_self`'s stage
  comparison and every IR-pinning test are unaffected;
- the one visible difference for an existing refused program is the text of its diagnostic, which
  changes from "Hold it as a '&sync …'" to either acceptance or one of §3's refusals.

`compiler/` can use it from the patch after the one that ships it (the gate builds `compiler/` with
the installed N−1).

## 8. The questions — DECIDED (chosen on language quality)

- **Q1. Run-time flag (D) or per-object mark (C)? DECIDED: the per-object mark** — the count's sign
  bit tested at each count change of a lent-closure type. Either is an implementation of the same
  rule; the language a program sees is identical. The director's ruling after stage 0: the flag
  measured **+3.96 % instructions** (4 598.4 G against 4 423.2 G) and +2.3 % to +6.2 % cycles on the
  compiler's own `emit-llvm`; the mark's test measured **+1.5 % instructions, +1.06 % cycles, +0.9 %
  wall** — upper bounds, every count change tested. The mark is the cheaper choice, and a program that
  never lends gets byte-identical IR. Stage 1 built it (§7).
- **Q2. Keep what was read? DECIDED: children keep what they read.** The count is taken inside
  `Map.get` before the program keeps anything (§2), and stage D's summaries keep `&TFunc`s by design.
- **Q3. Implicit lend or an explicit `s.lend(t)`? DECIDED: implicit; p2 compiles as written.** The
  capture already names the value, and an explicit form adds a name to learn without adding a check.
- **Q4. May a lent graph hold a `&Fn` the children call? DECIDED: yes.** The call is checked like any
  other call: the closure's captures and body must be read-only over lent origins, through the same
  summary. A capture that could not be called would add nothing.
- **Q5. A lent value passed to an `extern`? DECIDED: refused unless the parameter is a const pointer
  or a view**, which C cannot write through; anything else may write what the value reaches.
- **Q6. One writer, no readers** (an exclusive lend of a disjoint part)? **Out of scope: not part of
  this feature.** It needs the single-reacher proof for a whole graph and is a separate design.
- **Q7. Which release? DECIDED: 0.14.8, as an addition** — only programs refused today change.
- **Q8. A coarse summary? DECIDED: no false refusals from one.** Where `EdgeWrites` /
  `untouched_summary` widens to `opaque` for a read-only walk (closure-heavy walks included), the
  summary is made precise as part of this feature. Stage 0 sizes that work; it does not decide whether
  it is done.
