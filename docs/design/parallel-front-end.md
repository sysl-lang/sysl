# A parallel compiler pipeline — measurements and a staged design

**Question (user):** "doesn't it make sense to do parsing, type checking, and codegen in parallel since
the source files are already separate?"

**Short answer:** parsing and type checking are not where the time goes. On the compiler's own build
they are 8 s of 290 s. The time is in two whole-program passes that run after type checking: the
**whole-program checks** (126 s, three ownership analyses) and **lowering to IR** (149 s). About 50 s of
that is one summary computed twice. Making parse and type checking parallel could save at most 8 s
(3%). The design below does the serial fix first, then parallelises lowering, then the checks. Parallel
parsing and body analysis come last.

Measured on `origin/dev` at `0386ef1c1`, Apple Silicon, 18 cores. Two other jobs were running, with a
load average of 4–6. The build was by the installed `sysl 0.14.6`; the test build was by the stage 1
it produced.

## 1. Measurements

### 1.1 Phase table (`SYSL_TIMINGS=1`)

| phase | stage-1 build of `compiler/` (ms) | stage-1 `test . --file tests_self` (ms) |
|---|---:|---:|
| parse std | 302 | 266 |
| parse program | 1 573 | 1 373 |
| declarations | 550 | 542 |
| bodies (body analysis itself) | 5 734 | 5 503 |
| **checks** | **126 374** | **117 196** |
| — of which `ref_calls` | 54 170 | 46 704 |
| — of which `keeps` | 40 057 | 39 143 |
| — of which `field_paths` | 29 797 | 28 315 |
| — every other check (40 of them) | 2 350 | 3 034 |
| prune | 470 | 571 |
| std | 122 | 423 |
| **codegen** (lowering to IR text) | **148 758** | **146 961** |
| print | — | 299 |
| link (clang, already one process per codegen unit) | 3 312 | 2 975 |
| **wall** | **290 s** | **283 s build + 18 s run** |

Resident memory peaks at 3.7 GB after the checks and 4.6–5.1 GB during lowering and link.

`bodies` is reported net of the checks. The checks run as the last step of body analysis
(`analyze_produced` → `whole_program_checks`), and `timings.sysl` moves their time into the `checks`
line. Counted from the end of `declarations`, the timeline is:

| from (s) | to (s) | what |
|---:|---:|---|
| 0 | 5 | parse std, parse program, declarations |
| 5 | 11 | body analysis (typing every reached body, draining the instantiation queue) |
| 11 | 137 | whole-program checks: `fpa_analyze` (field paths), `check_keeps`, `check_ref_calls` |
| 137 | 286 | `codegen_with_gaps` → `codegen_into` |
| 286 | 289 | clang, one per partition (`codegen_units.sysl`), then the link |

### 1.2 Where the time goes (`sample <pid> 30 1`)

The script took 30-second samples back to back for the whole run: ten covering the build and eleven
covering the test build. Every sample shows the same shape. The work runs on a single thread
(`run_cli_here`'s big-stack thread), and the main thread sits in `pthread_join`.

- **Checks, +31 s to +97 s:** `check_keeps` → `settled_keeps` / `settle_components` (a strongly-connected-component fixed
  point over per-function summaries). `fpa_analyze`. `check_ref_calls` → **`untouched_summary`** →
  `walk_block_stmts` → `touch_node` → `ReachSink.release` → `holds_dropping` / `holds_erased`, which
  recurse. Hottest at the top of the stack: `type_eq`, `walk_texpr`, `MapCore.find/get` on string keys,
  `has_type`, and `arc.copy`/`arc.dispose` of `Type`.
- **Codegen, +128 s to +281 s:** at +160 s, 20 431 of 24 080 samples are in
  **`untouched_summary`, called from `codegen_into`** (`codegen.sysl:118`). At +190 s it is 8 332 of 24 419,
  and the rest is `gen_function` → `gen_for_each` → `lent_element` → `untouched_by` → `frees_clear` /
  `freed_clear`. From +221 s on it is all `gen_function`, mainly `gen_stmts_with` / `gen_expr_kind`.
  Hottest at the top of the stack: `type_eq` (5 296), `MapCore.get<string, usize>`, `has_type`,
  `arc.copy Type`, `untouched_by`.

**Finding: the same summary is built twice.** `check_ref_calls` (`checks.sysl:153`) builds
`untouched_summary(p, dropping_reached(a), set(), a.closed)` over every reached function. Then
`codegen_into` (`codegen.sysl:118`) builds `untouched_summary(p, e.dropping, e.owning_funcs, true)`
over the pruned program. They are 54 s and roughly 45–55 s. Only the `owning` set differs, and it feeds
only `quiet_callees(call_summary(p, owning))`; the per-function walk at `borrowing.sysl:1311` is
identical. That is 15–19% of the build, and it can be saved with no parallelism at all.

### 1.3 What the sibling items take, and what is left

- **cg1** (`cg1-emit-hot-spots`) targets `by_value_parts`, `has_type`, `type_eq` and `frees_clear` in
  `codegen_into`. The samples show those same functions at the top of the stack in the checks too
  (`check_ref_calls` reaches `frees_clear`/`untouched_by` through the same summary code). So cg1's
  saving should show up in both phases. Its size is not known until it lands. This note treats it as a
  constant factor on both phases.
- **cg2** (`cg2-sharded-test-build`) splits a large `sysl test` into several binaries built at once. That is
  parallelism between processes, across shards. Each shard still runs the whole serial pipeline over
  the code it compiles. cg2 shortens the test build's wall time. It does not change the shape of one
  compilation, and it competes for the same cores as anything below. Every worker count in this design
  is therefore capped by the same budget that `codegen_units` uses (§4.5).
- **What remains serial after both**, inside one binary: parse (1.9 s), declarations (0.6 s), body
  analysis (5.7 s), the three heavy checks (124 s, less cg1's share), and lowering (149 s, less cg1's share
  and less the duplicate summary).

### 1.4 The Amdahl ceiling

Wall time is 290 s. The parts that cannot be parallelised in any design are the link (3.3 s, already
parallel) and the prune/std bookkeeping (0.6 s). Every other phase is serial today.

| what is made parallel (perfectly, on P workers) | best wall time | saving | speed-up |
|---|---:|---:|---:|
| parse only (the user's framing) | 288 s | ≤ 1.9 s | 1.01× |
| parse + declarations + body analysis (all of "type checking") | 282 s | ≤ 8.2 s | 1.03× |
| the three heavy checks, P = ∞ | 166 s | ≤ 124 s | 1.75× |
| lowering, P = ∞ | 141 s | ≤ 149 s | 2.06× |
| checks and lowering, P = 8 | 8 + 275/8 + 4 ≈ **46 s** | 244 s | 6.3× |
| everything, P = ∞ | ≈ 4 s | — | — |

The serial fix in §1.2 comes before any of this: it takes about 50 s off the 290 s with no parallelism.
The realistic target after stages A–C (§5) is a build of the compiler in **about 60–80 s**, down from 290 s.
In a merge train that does this build six times, that is about 20 minutes saved per train.

## 2. Each stage: what is independent, what is shared, how it becomes parallel

### 2.1 Module-level state in the compiler

Counted with `grep -E "^(private(\[..\])? )?var "` over the 376 non-test files (264 k lines): **199 module
`var`s in 54 files.** The classification is by reading each declaration and its writers' names:

| class | ≈ count | examples | under parallel work |
|---|---:|---|---|
| **set before compiling, read-only after** | 92 | `search_paths.sysl` (24: `sp_include`, `sp_link_mode`, `sp_explain*` …), `codegen_features` (10), `features` (7), `pipeline` (5), `short_strings`, `retain_count`, `build_mode.debug_on`, `emit_arc.heap_alloc/free`, `frame_limit.fl_build/fl_packages`, `timings` | safe to read from any worker; a write after setup becomes a bug, which a debug assertion can catch |
| **memo caches** (an answer keyed by its question; idempotent) | 67 | `clang_dialect` (3), `toolchain` answers (4), `data_layout`, `sysreg_answers`, `parse_kept` (5), `std.kept_std` (3), `retype_kept` (6), `c_object_cache` (13), `std_artifact` (9), `root_artifact` (8), `run_cache` (7), `config_header` (3) | mostly driver-level, around clang and the caches, so the hot phases do not reach them. The few that are reached (`clang_dialect`, `sysreg_answers`) become per-worker copies. Answering twice is harmless |
| **genuinely shared collectors written during analysis, checks or lowering** | 24 | `borrow_summary.bs_notes`, `plus0_locals.pzl_*` (4), `stack_box.sb_notes/sb_noted`, `explain_checks.xc_*` (4), `frame_limit.fl_marked/fl_entries/fl_rows/fl_instances/fl_funcs`, `build_mode.written/trap_names`, `emit_pattern.string_table_pinned`, `emit_box.unaligned`, `link_check.placed_storage`, `c_libraries.c_exporters`, `static_link.sl_notes`, `resolve.manifest_warned` | **per-worker buffers merged in body order** (§3) |
| **test runner / driver process state** | 17 | `test_child` (4), `test_progress` (8), `codegen_units.unit_jobs`, `dependency_tests` (2), `project.editor_texts` | outside a compilation; untouched |

**The real shared state is not in module `var`s.** It is in the two records every pass threads
through:

- **`Analysis`** (`decls.sysl:852`, 76 fields). Body analysis writes to all of these:
  - `tables` (types made real, instantiations, method tables);
  - `found`/`warned`/`kept`/`journal` (diagnostics);
  - `closure_count`, `env_count` and `uniques` (counters that name things);
  - `closure_funcs`, `producing` (the body queue) and `reached`/`externs_reached`/`extern_vars_reached`;
  - `settled`, `val_types`, `closures_written`, `closure_refs`, `by_ref_closures`, `closure_env_writes`,
    `closure_keeps`, `ref_watches`, `ptr_watches`, `task_crossings`, `switch_holds` and `view_refusals`;
  - the memo maps `place_answers`, `zero_answers` and `scalar_impl_ops`.

  An `Analyzer` (`analyzer.sysl:123`) is per body: its locals, scope, `used` names and loops. It
  reaches the shared state only through `an`.
- **`Emit`** (`emit.sysl:23`) is the lowering's record. It holds per-function state (registers, slots,
  defers, trace marks) together with module-level registries: helpers by name (`request_text`),
  declared externs, string constants, the `untouched` summary, `owning_funcs`, and notes.

### 2.2 Parse

- **Independent per file:** yes. Nothing in `lex*.sysl`, `parse*.sysl`, `literate.sysl` or
  `conditional.sysl` is a module `var`. The only shared thing is `parse_kept.sysl`'s cache, keyed by path,
  with a generation counter (used by watch and editor modes). A file's tree is a pure function of its
  bytes and the target's features, which are read-only.
- **Shared mutable state:** the `parse_kept` cache. The list of units is built in discovery order.
- **How it becomes parallel:** a scoped thread per file, or per chunk of files, returns its tree through
  `join`. The trees are pushed in the order the files were discovered, whatever order the threads finish
  in. Probe p1 (§4.1) shows this pattern compiles and runs today: a worker builds a `Buf[&Node]` of its
  own and `join` moves it back. The workers can read the source bytes and the target's scalars and
  strings. A worker cannot read a shared `Buf`/`Map` of settings (§4.2), so they are copied in.
  `parse_kept` stays on the starting thread: it is looked up before the fan-out and filled after it.
- **Worth:** ≤ 1.9 s. Last in the plan.

### 2.3 Declarations and hoisting

- **Independent:** not usefully. Registration order is part of the output. `structs:` and `enums:` are in
  the order types were made real: every enum, then every struct, then members, then `impl` blocks,
  with signatures read before members are hoisted (compiler-notes § Registration order). A trial
  reading of a generic member is rewound (§ The four rewinds).
- **Shared mutable state:** `Analysis.tables` throughout.
- **How:** it stays serial. At 0.55 s it is not worth the risk. The one parallel piece is resolving each
  file's import list, which is per file. It is folded into the parse fan-out if that stage ever lands.

### 2.4 Bodies (analysis)

- **Independent:** a body is mostly reads of settled tables. Its writes to shared state are:
  1. **generic instantiations**: a call at a new type argument makes types real in `tables` and queues
     the instance's body on `producing`;
  2. **method tables** made real by a first call through a trait;
  3. **closure names**: `closure.sysl:584` takes `an.closure_count` and increments it, so a closure's
     symbol (`…$closure730…`) depends on how many closures were analysed before it, in *any* body;
     `env_count` and `uniques` work the same way;
  4. **diagnostics**: `found`/`warned`/`kept` and the `journal`, in the order they were raised. The error
     limit cuts that order;
  5. **reachability** (`reached`, `externs_reached`), which drives pruning and the destructor fixed point;
  6. **per-closure facts** keyed by closure name (`closures_written`, `closure_refs`, `closure_keeps` …);
  7. **memo maps** (`place_answers`, `zero_answers`, `scalar_impl_ops`), which are idempotent;
  8. **the four rewinds**: a trial reading snapshots `tables`, the instantiation queue, the method tables
     and the closure counter, and restores them. A rewind is a snapshot of *shared* state, so it cannot be
     correct while another worker writes to that state.
- **How it becomes parallel: in waves, against a frozen base and a per-worker overlay.**
  - Wave *k* takes the bodies queued at its start. Each worker analyses its bodies against `tables` as
    frozen at the wave's start, plus an overlay of its own.
  - Every write in items 1–7 goes to the overlay.
  - A rewind becomes "drop the overlay's tail", which is local and needs no lock.
  - At the end of the wave, the overlays are merged **in body order** (the order the bodies were queued,
    never the order they finished):
    - instantiations are deduplicated by their mangled key, which is already content-derived (`Option[int]`);
    - diagnostics are concatenated in body order, and the error limit cuts after the merge;
    - reachability sets are unioned;
    - newly queued bodies become wave *k+1*.
  - **Closure, environment and unique names must become content-derived**, so a worker can name a
    closure without a global counter. Use the enclosing function's symbol plus the closure's index
    within that function: `f$closure3`, where `3` is that function's own `used`-style counter.
- **Worth:** ≤ 5.7 s. It needs the overlay design and the language feature in §4.3. It waits.

### 2.5 The whole-program checks

This is the 124 s that matters.

- **Independent:** each of the three heavy checks is **a per-function walk followed by an
  interprocedural fixed point**:
  - `untouched_summary` loops `for i in 0..<p.funcs.len()` and builds one function's sinks (`calls`,
    `exits`, `roots`, `gives`, `reach`) from that function's body alone (`borrowing.sysl:1311`), then
    combines;
  - `check_keeps` → `settled_keeps` settles strongly connected components over per-function summaries;
  - `fpa_analyze` has the same shape.

  The per-function walk is what the samples show as hot (`walk_texpr`, `touch_node`, `holds_dropping`,
  `type_eq`).
- **Shared mutable state:** the summary record each check builds (`Untouched`, the keeps tables), plus
  `Analysis` facts the check sets (`a.field_paths`, notes). During the walk everything else is read-only:
  `TFunc` bodies, `tables` and `dropping`.
- **How:**
  1. Run the per-function walks on P workers. Each worker produces the summaries of its functions into
     its own buffer.
  2. Concatenate the buffers in function-index order.
  3. Run the fixed point serially. It is small compared with the walks: `settle_components`
     barely shows in the samples, which are dominated by the walks.

  Diagnostics are raised in the serial fixed-point step, or carry their function index and are sorted.
  The bodies the workers read are shared read-only, so this needs §4.3 for threads. With processes
  (§4.4) the summaries would have to be serialised back to the parent, which is new code for every
  summary type.
- **Before parallelising, remove the duplicate.** Compute the `untouched_summary` walk once, in the
  checks. Lowering then reuses it, recomputing only the cheap `quiet_callees` over `owning_funcs`. The
  walk itself does not read `owning`. Two things are not yet checked, and stage A confirms both with an
  equality test before relying on them:
  - the two `dropping` lists (`dropping_reached(a)` and `e.dropping`) are the same set of types;
  - `a.closed` is true for every program build.

  The pruned program's functions are a subset of the checked ones, so lowering reads the subset.
  **~50 s, serial, low design risk.**

### 2.6 Lowering to IR (`codegen_into`)

- **Independent:** `gen_function` is per function. IR numbering (`%N`, labels) is per function already.
  Each function is lowered from its typed body, the read-only summaries, and module-level registries
  it *requests* from.
- **Shared mutable state** (in `Emit`):
  - helper texts requested by name (`request_text`, deduplicated by name, emitted in first-request order;
    `drain_helpers`);
  - extern declarations;
  - string constants and other module globals;
  - `string_table_pinned` and `unaligned` (module `var`s);
  - the notes collectors (`stack_box`, `plus0_locals`, `explain_checks`);
  - `Module.addressed`, which `codegen_units` reads later.
- **How it becomes parallel: K workers, each lowering a share of the functions.**
  - Each worker returns, for each of its functions:
    - the function's text;
    - the ordered list of module-level requests it made (helper names, extern declarations, string
      literals by content);
    - its notes.
  - The parent walks the functions **in the serial order**, appending each function's text and
    replaying its requests into the one registry. A string constant's name is assigned at replay, in
    function order. So the module is byte-identical to the serial lowering, whatever K is.
  - A function's text must refer to module globals by a key the replay can resolve: a content name, or a
    per-function placeholder that the replay rewrites. **This is the invariant stage B establishes before
    any parallelism**: a function's lowered text is a pure function of the state before lowering and of
    that function. It is tested by lowering in reverse order and comparing (§3).
  - `codegen_units` partitions the merged text exactly as today, so units 1 vs 4 keeps its guarantee.

## 3. Determinism — how each phase keeps it

The hard constraints are three:

- stage 2 must print byte-identical text to stage 1 (`tests_self`);
- the output at codegen units 1 vs 4 must be identical (compiler-notes § The method, item 7);
- a third is added here: **the output at worker count 1 vs N must be identical**, gated by a new
  `SYSL_FRONT_JOBS` (one knob for every phase in this note), tested at 1 and 4 in the same test family
  as the units test.

| phase | ordering rule | names | diagnostics |
|---|---|---|---|
| parse | trees pushed in file discovery order | — | per-file, returned with the tree, said in file order |
| bodies (waves) | overlays merged in queue order within a wave; the next wave is the merged queue in that order | instantiations by mangled content key; closures/envs/uniques by enclosing symbol + per-function index | per-body buffers concatenated in queue order; the error limit cuts after the merge |
| checks | per-function summaries concatenated in function-index order; fixed point serial | — | raised in the serial step, or tagged with function index and stably sorted |
| lowering | functions appended in serial order; requests replayed in that order | module globals named at replay; `%N` per function as today | notes per function, merged in order |

**The rule underneath all four:** no worker's output may depend on another worker's progress. Shared
state is read from a snapshot taken before the fan-out. Every write goes to the worker's own buffer.
Buffers are merged by an index fixed before the fan-out, never by completion order.

A cheap test catches every violation of this: run the same phase over its items in **reverse** order
on one thread (`SYSL_FRONT_ORDER=reverse`, a debug switch) and compare the output with the forward run.
It needs no threads, so it can land in 0.15 before any parallel code (stage B).

## 4. Threading in sysl today — probes

Probes were built and run with the installed `sysl 0.14.6` (`sysl run`). They are in the agent's
scratch directory, and the text of each is quoted below.

### 4.1 What works

- **Fan-out with results moved back** (p1): each scoped thread builds a `Buf[&Node]` of its own
  (`from_utf8_unchecked` on a view of shared bytes) and `join` returns it. It prints the nodes in file
  order. This is the parse pattern of §2.2, and it **works**.
- **A string built at run time, captured by a scoped closure** (p4): works (`19`).
- **A registry written under a lock** (p5): `Mutex[Map[string, int]]` and `Atomic[int]` in a
  `&sync Registry`, written by three threads with content keys. Prints `2 3`. It **works**, but every
  read goes through the lock.

### 4.2 What is refused — the gap

The workers of §2.4–2.6 must **read a large graph of `&T` objects (maps, buffers, `&TFunc`, `&Type`)
built before the fan-out and not written during it**. Nothing in sysl today expresses that.

- p2, a `&Tables` (holding a `Map[string, int]`) captured by two scoped closures:

  ```
  error: a closure shared between two domains may be called from either, so every count it captures has to be atomic — but the 't' it captures reaches a '&Tables', whose count is not. Hold it as a '&sync Tables' ('06')
  ```

- p7, the fix that diagnostic proposes (`val t: &sync Tables`):

  ```
  error: '&sync Tables' may be reached from two domains at once, so every count inside it has to be atomic — but its 'names' is a 'Map[string, int]', which is shared through a count that is not atomic, so it crosses into a '&sync' only guarded by a 'Mutex' ('06')
  ```

- p3, `buf.freeze()` into a `&sync Frozen[&Decl]` (the library's read-only sharing form):

  ```
  error: '&sync Frozen[&Decl]' may be reached from two domains at once, so every count inside it has to be atomic — but it holds a '&Decl', whose count is not. Hold it as a '&sync Decl' ('06')
  ```

- p6, the trusted hatch, compiles and prints `8`. But it is **not** a solution: an `@unchecked(Share)`
  gate around `&Tables`, whose `look` copies a `string` out of the map, takes a non-atomic share on an
  object two threads reach at once. The promise covers writes, not counts. A compiler built on it would
  race on every `arc.copy Type`, which is the operation the samples show as hottest.

The library page says what is allowed (`library/threads.md` § Scoped threads: a scoped closure may
capture "scalars, arrays, `&sync T`, raw pointers, the scope itself, views, and strings"). The memory
reference's crossing rule likewise allows only atomically counted data to cross. **So this is not a
bug. It is a missing feature (a gap)**, and under Rule 9 it goes to the user rather than being worked
around.

**Gap G1 — a read-only lend of a counted graph to scoped threads.**
- *What was being written:* a scoped worker reading the compiler's `Analysis`/`TFunc` graph, frozen for
  the duration of a `scope`.
- *Shortest probe:* p2 (above, 20 lines).
- *Exact diagnostic:* p2's and p7's, above.
- *The workaround it would have taken:* `@unchecked(Share)` (racy on counts), or `&sync` everywhere.
  The second makes every count in the compiler atomic. That costs the serial path on every `arc.copy`,
  and it puts the hot `Type` objects' cache lines into contention between workers.
- *What it would look like:* a `scope` form that lends a `&T` **frozen**. For the duration of the scope:
  - no write through any path reaches it, a static check, like `val`-only;
  - reads from it are **borrows that take no count** (+0), never retains, which is what the 0.14
    borrow inference already does for a parameter it can prove is not kept;
  - a value read out of it that must outlive the read (stored, returned out of the worker) is copied
    with an atomic retain, or refused.

  Rust's `&T` for `T: Sync` plus `std::thread::scope` is the comparison: an immutable borrow of a
  non-atomically-counted graph (`Rc` excepted) is `Sync` because nothing writes to it. The
  `Frozen[T]` of `sysl.buf` is the nearest existing piece. Today it requires its elements to be
  `&sync`.
- *Recommendation:* design it as its own item (0.16). It is the precondition for parallel checks and
  parallel body analysis in threads.

### 4.3 What threads would need from G1, per stage

| stage | reads shared | writes shared | needs G1? |
|---|---|---|---|
| parse | source bytes, target scalars | nothing | no (p1) |
| body analysis | `tables`, `TFunc` signatures | overlay (own) | **yes** |
| checks | `TFunc` bodies, `tables` | own summary buffer | **yes** |
| lowering | `TFunc` bodies, summaries, `tables` | own text + request list | **yes** |

### 4.4 Processes instead of threads, for lowering

Lowering's output is *text*. That makes processes a good fit, as Swift's frontend jobs and the
compiler's own `codegen_units` (one clang per partition, `sysl.process.start`) already show.

- After the checks, the compiler **forks** K children.
- Each child inherits the whole analysed heap copy-on-write. It lowers its share of functions and
  writes that share's texts and request lists to a file.
- The parent waits for every child, as `codegen_units` does: no child is abandoned mid-run. It then
  merges in function order (§2.6).
- Nothing crosses between threads, so G1 is not needed. The language's crossing rules hold trivially.

The cost is copy-on-write: a retain in a child writes the object's count and copies its page. With 3.7 GB
resident, K children could together touch a large part of it. The 0.14 borrow inference (reads at +0)
limits this, but only a measurement settles it. Stage C's first deliverable is that measurement: the
peak resident memory of the parent plus its children at K = 2, 4 and 8.

**Gap G2 — `sysl.process` has no `fork`.** There is `start` (spawn) and `exec`. `fork` appears in the
library only inside `__posix__/testprocess.c` and `hosted/__posix__/spawn.c` (the spawn helper's C).
This is a library gap in the compiler's own project. Per Rule 9 it is reported, and not worked around
with a private `extern fork` in `compiler/`. A `fork` binding owes:
- the rule that the child may use only the forking thread;
- the macOS `atfork` behaviour of libmalloc;
- a `Child`-like handle whose `wait` reports status.

The compiler runs on a non-main big-stack thread (`run_cli_here`), so the child continues on that
thread, which is the one it needs. Recommendation: a small library item for 0.15. Probe p8,
`import sysl.process.fork` then `print(fork())`, gives:

```
error: 'sysl.process' declares no 'fork' — there is no 'sysl.process.fork'
```

### 4.5 One budget for every kind of parallelism

`codegen_units` already sizes its clangs by `cpu_count()`, and cg2 adds concurrent test shards. marshal
admits a job by units. Each worker count in this note (lowering K, checks P) takes **one** process-wide
budget. The default is `cpu_count()` divided among the concurrent shards that cg2 starts.
`SYSL_FRONT_JOBS` overrides it, the same pattern as `SYSL_CODEGEN_UNITS`. A build under marshal with
`--units 1` must not fan out to 18.

## 5. How real toolchains do it

**Go.** `go build` runs package compilations in parallel along the import DAG (`-p`, default
`GOMAXPROCS`). A package's export data lets its importers start as soon as it is type-checked. Within one
package, `cmd/compile` parses files concurrently and type-checks (`types2`) serially. Then it compiles
functions to SSA and machine code **concurrently** (the concurrent back end, `-c`, since Go 1.9). Each
function is compiled independently against frozen package-level data. The output is assembled in a
fixed order, so the object file does not depend on scheduling. Go's lesson for sysl is the same as
these measurements: the per-function back end is where parallelism paid, and type checking stayed
serial.

**rustc.** Everything is a memoised **query** keyed by stable `DefId`s and `DefPath` hashes. Symbol
names and diagnostics derive from content and paths, never from counters. That is what makes a
parallel front end possible. The parallel front end (`-Z threads=N`, on nightly since late 2023)
type-checks and borrow-checks item bodies concurrently (`par_body_owners`). It needed every shared
structure to be `Sync`: `Lrc` became `Arc`, and `Lock` and sharded interners were added under a
`parallel` cfg. The atomic cost on single-threaded builds was serious enough that the two modes were
compiled separately for years (`DynSync`). Codegen is parallel by codegen units handed to LLVM. Its
lessons for sysl: content-derived naming is the precondition (§2.4), and the cost of making every count
atomic is real, which is why G1 asks for a lend with no counts rather than `&sync` everywhere.

**Swift.** The driver (`swift-driver`) runs **separate frontend processes**. In batch mode, each of N
jobs owns a batch of "primary" files. Each job parses every file, and type-checks lazily only what its
primaries need, then emits their object code. Redundant parsing and declaration work is accepted in
exchange for processes that share nothing. Whole-module mode has one frontend, with `-num-threads`
parallelising LLVM. Swift's lesson for sysl: when the front end is cheap relative to what follows (here
8 s against 275 s), processes that repeat or inherit the cheap part and split the expensive part are
the low-risk route. This is the reasoning behind §4.4, and fork beats Swift's re-parse because the
child inherits the analysed heap.

**Zig.** The self-hosted compiler parses and lowers each file to ZIR (`AstGen`) **on a thread pool**,
because that step is per file and needs no semantic information. Semantic analysis (`Sema`) has been
single-threaded, and the `InternPool` was redesigned with per-thread shards so it can become parallel.
Code generation for the self-hosted back ends runs per function and can proceed concurrently with
`Sema`, which hands finished function bodies to codegen workers. Zig's lesson for sysl: per-file parse is
the easy part and was done first. Semantic analysis is the hard part and needed the core tables
redesigned for sharing, which is what G1 is for in sysl.

## 6. The staged plan

Each stage is one shippable item. Savings are on the 290 s compiler build measured above, before cg1,
and do not add exactly because cg1 shrinks the same phases.

| stage | item | release | expected saving | what it binds |
|---|---|---|---:|---|
| **A** | **Build `untouched_summary` once**: the checks build it, lowering reuses it and recomputes only `quiet_callees` over `owning_funcs`. Test: a summary-equality test between the reused and the rebuilt summary, over the `bls_`/`bcs_` fixtures plus the compiler's own program. | **0.15** | ~50 s (17%) | `Analysis` keeps the summary alive from checks to lowering. Memory: the summary is held for ~150 s longer; measure the peak. |
| **B** | **Order independence, without threads**: closure/env/unique names become enclosing symbol + per-function index; lowering's module-level registries are replayed from per-function request lists in function order; the per-function check walks write per-function buffers. `SYSL_FRONT_ORDER=reverse` debug switch and a test family asserting forward ≡ reverse output for bodies, checks and lowering. | **0.15** | 0 s | Closure symbols change spelling (stage 1 and stage 2 both use the new scheme, so `tests_self` still holds; no `.syslib` from an older compiler links, which is already the case via the compiler digest). The 24 collector globals become per-function buffers. |
| **C** | **Parallel lowering in forked children** (§4.4): K children, function shares balanced by body size, text and requests merged in order; `SYSL_FRONT_JOBS`; tests: 1 vs 4 byte-identical, units 1 vs 4 still identical, a child failure reported after every child is waited for. Needs **G2** (`sysl.process.fork`), and B. | 0.15 if G2 lands early in 0.15, else 0.16 | lowering's `gen_function` part (~95 s after A) → ~95/K; at K = 6 about **80 s** | The lowering becomes a pure function of the post-check heap: any `Emit` write that is not per-function or a replayed request is a bug (B's reverse test finds it). Peak memory with copy-on-write must be measured; if it exceeds the marshal budget for a build, K is capped by memory too. |
| **D** | **Parallel per-function walks in the three heavy checks** (threads, frozen lend): `untouched_summary`'s, `check_keeps`'s and `fpa_analyze`'s per-function walk on P workers, the SCC fixed points serial. Needs **G1**, and B. | waits (0.16+) | most of the ~75 s left in checks after A; at P = 8 about **60 s** | The check summaries become per-function records merged in order; nothing in a walk may write to `Analysis`. |
| **E** | Parallel parse (scoped threads, works today, p1) and wave-parallel body analysis (needs G1 and the overlay of §2.4). | waits; last | ≤ 1.9 s and ≤ 5.7 s | `parse_kept` is filled after the fan-out; for bodies, the four rewinds become overlay truncation. Not worth doing until A–D are done. |

After A and C the build would be about 290 − 50 − 80 ≈ **160 s**. After D, **about 100 s**. With cg1's
constant factor on top, the 60–80 s of §1.4 is reachable.

## 7. Open questions, with recommendations

1. **Fork (G2) or wait for the frozen lend (G1) for lowering?** Recommend fork first. It needs a small
   library binding and no change to the language, its failure mode is memory (measured in stage C's
   first deliverable), and it delivers the biggest single parallel saving. G1 is still needed for the
   checks (stage D). For the checks, fork would need every summary serialised back to the parent, which
   is more code than G1's design.
2. **Should the worker count be part of the run-cache key?** No. The design's invariant is that output
   does not depend on it, and stage B's tests make that a checked claim. Keying on it would hide a
   violation.
3. **Change closure naming in 0.15 even if parallel bodies wait?** Yes, as part of stage B. Stage C needs
   lowering to be order-independent, and closure symbols are lowered names. It is also the precondition
   rustc's experience points to.
4. **Is the 3% from parallel parsing and body analysis worth the risk at all?** Not until A–D are done.
   The answer to the user's question is "yes for codegen, and for the checks once the language can lend
   a frozen graph; parsing and type checking are already a rounding error."
