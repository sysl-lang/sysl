---
title: Standard Library
summary: What ships with the compiler, module by module — the core every program has, and the layers a target may not.
weight: 40
---

The [reference](/reference/) is the *language*: what the compiler reads, what a type is, what a
declaration binds. This section is the other half of what a program has — **the modules that ship
with the compiler**, and what each of them offers.

They are kept apart on purpose. Nothing in this section is a language feature: every type here is an
ordinary struct or enum, every function is ordinary sysl, and a program could have written any of it.
`Option` is a generic enum, `unwrap` is a member that calls `exit`, `println` is a library
function. The line matters because it is the language's own rule about itself —
**there are no functions built into the compiler that a program could not have written**, and the one
exception is the seam out to C.

So a page in the reference tells you what the compiler will accept. A page here tells you what
somebody already wrote for you, and where it will not be there.

## The library is a tree, and the tree is the point

`sysl` is one module with submodules under it, and each is a directory. A program reaches the core
without asking; everything below it is [imported](/reference/modules/) by name.

| module | holds | requires |
|---|---|---|
| [`sysl`](/library/core/) | the core — `Option`, `Result`, `Display`, the operator traits, `println`, `assert`, and [`exit`](/library/core/#choosing-an-exit-status) for a program that chooses its own status | — |
| [`sysl.text`](/library/text/) | the whole text surface — validation, the character cursors, `Ascii` and `Search`, splitting and joining, `StrBuilder`, the parsers, `CString` | — |
| [`sysl.fmt`](/library/fmt/) | integers in base sixteen, two and eight as plain functions — `hex`, `binary`, `octal` — over the renderer an `f"$v%x"` hole uses, so a bare target has them | — |
| [`sysl.unicode`](/library/unicode/) | the Unicode Character Database — case mapping that answers for `é`, [`fold`](/library/unicode/#case-mapping-is-a-character-at-a-time-and-folding-is-not) as the comparison key, the four [normal forms](/library/unicode/#normalization-and-why-comparing-needs-it), [grapheme clusters](/library/unicode/#a-grapheme-cluster-is-the-third-answer-to-how-long-text-is), and `General_Category` | — |
| [`sysl.regex`](/library/regex/) | POSIX Extended Regular Expressions — `regex`, `Regex`, `Match` | — |
| [`sysl.cmp`](/library/cmp/) | the wrapper orders — [`Rev`](/library/cmp/#rev-turns-an-order-round), an order turned round, so `Heap[Rev[int]]` is a max-heap, and [`Total`](/library/cmp/#total-a-float-ordered-by-ieee-totalorder), a float under IEEE 754's totalOrder, so it can be sorted, keyed and heaped; `Order`, the three-way answer `compare` gives, is the core's | — |
| [lazy iteration](/library/iter/) (in `sysl`) | `Iterate`'s adapters and consumers — `map`, `filter`, `take`, `zip`, `fold`, `sum`, `collect` and the rest, lazy and free of cost; `Back` for a walk from either end; `FromIter` for what `collect` builds; `xs.iter()` as a slice's or a `Buf`'s chain head | — |
| [`sysl.buf`](/library/buf/) | `Buf[T]`, the growable sequence, and `ByteSink` | — |
| [`sysl.alloc`](/library/buf/#allocation-that-may-fail) | `AllocError` and `try_box`, the box that answers a refused heap rather than trapping | — |
| [`sysl.container`](/library/container/) | five containers — [`Map`](/library/container/#the-map) and [`Set`](/library/container/#the-set) over one flat probe table, [`Deque`](/library/container/#the-queue-at-both-ends), [`Heap`](/library/container/#the-priority-queue), and an immutable [`List`](/library/container/#the-immutable-list) that shares its tail | — |
| [`sysl.container.ring`](/library/ring/) | `Ring[T]`, a queue of a **fixed** capacity over storage the caller supplies — no allocator, a full ring that answers rather than grows, and [`overwrite`](/library/ring/#overwrite-is-what-makes-it-a-ring-rather-than-a-bounded-queue) for a window over an unbounded stream | — |
| [`sysl.dma`](/library/dma/) | `Region`, memory a device can reach by address — it carries the device's address of its first byte, a part of it is a region too, and [`to_device`/`from_device`](/library/dma/#the-handover-is-the-cache-maintenance) are the cache maintenance a handover needs | — |
| [`sysl.io`](/library/io/) | `Reader`, `stdin()`, `lines()` and `console_lines()`, and the in-memory `bytes_reader()` / `bytes_writer()` | — |
| [`sysl.path`](/library/path/) | a path by the string alone — `join`, `parent`, `file_name`, `extension`, `stem`, `normalize`, `relative_to`. It opens nothing | — |
| [`sysl.fs`](/library/fs/) | what is at the end of a path — `read_text`, `write_bytes`, `metadata`, the links, `make_dir_all`, `copy_file`, `canonicalize`, and `IoError` | `os` |
| [`sysl.math`](/library/math/) | `max`, `min`, `pi`, the float functions, the integer traits `Signed` and `Bits`, [`Magnitude`](/library/math/#magnitude--how-big-when-that-is-not-which-is-greater) and the size a type measures in, and the integer arithmetic above them — `pow`, `gcd`, `lcm`, `divmod`, `is_power_of_two`, `next_power_of_two` | — |
| [`sysl.math.complex`](/library/complex/) | `Complex[F: Float]` — the operators at two argument lists each, the transcendental set, and the branch cuts | — |
| [`sysl.math.bigint`](/library/bigint/) | `BigInt` — an integer with no width: sign and magnitude over machine-word limbs, the five operators, `pow`, and text in [any base from 2 to 36](/library/bigint/#text-in-any-base-from-2-to-36) | — |
| [`sysl.math.decimal`](/library/decimal/) | `Decimal` — exact decimal arithmetic, so a tenth and a fifth make three tenths: a coefficient and a [scale that is part of the value](/library/decimal/#the-scale-is-part-of-the-value), and a division that [takes a rounding mode](/library/decimal/#division-takes-a-scale-and-a-rounding-mode-because-it-cannot-be-exact) | — |
| [`sysl.math.rational`](/library/rational/) | `Rational` — exact fractions over `BigInt`, in lowest terms: the four operators, `floor`/`ceil`/`trunc`, a [comparison against a `real` at its exact value](/library/rational/#a-real-is-read-at-its-exact-value), and a [correctly rounded `to_real`](/library/rational/#and-a-real-comes-back-correctly-rounded) | — |
| [`sysl.time`](/library/time/) | `Instant` and `Duration` — with `5.ms` and `5.hours` on any integer — the civil calendar — `Date`, `Time`, `DateTime`, `Offset`, `Period` — the fixed-offset conversions, `Zone` and `Zoned` for a zone whose clocks move, and the ISO 8601 renderers and parsers — and [`now`/`monotonic`](/library/time/#the-portable-spelling--sysltimenow), which read a clock the linker supplies rather than one this module knows about | — |
| [`sysl.time.tzif`](/library/time/#decoding-a-zone) | a zone decoded from the bytes of a TZif file — no copy, no allocator, and no filesystem | — |
| [`sysl.posix.time`](/library/time/#reading-a-clock--syslposixtime) | the two clocks the host keeps — `now` for a wall reading, `monotonic` for measuring — the zone it is set to, and the zone database by name | `posix` |
| [`sysl.env`](/library/env/) | the environment a program was started with — `get`, `get_or`, `is_set`, and `vars` to list it. Reading only; answered by the program where there is no C library (`sysl.env.sys`) | `os` (`vars`: `posix`) |
| [`sysl.process`](/library/process/) | starting another program and waiting for it — `run`, `capture`, `Status`, a timeout so a child that never ends cannot hold its caller, and no shell anywhere in it | `posix` |
| [`sysl.signal`](/library/signal/) | signals as flags — `watch` and [`Watch.take`](/library/signal/#why-a-flag-and-not-a-handler), [`listen`](/library/signal/#waking-a-poller) for a descriptor a poller wakes on, [`finish`](/library/signal/#ending-a-watch-with-an-answer) to end either with an answer, `ignore`, `restore_default`, `send` and `raise`, at the target's own numbers, with no sysl code ever run inside a handler; answered by the program where there is no C library (`sysl.signal.sys`) | `os` |
| [`sysl.net`](/library/net/) | blocking TCP and UDP — `resolve`, `socket`, `udp_socket`, `bind`, `listen`, `accept`, `connect`, `send`, `recv`, `send_to`, `recv_from`, `shutdown`, `close`, a timeout so a blocking call cannot wait forever, and addresses as values (`ipv4`, `ipv6`); answered by the program where there is no C library (`sysl.net.sys`) | `os` |
| [`sysl.sync`](/library/sync/) | `Atomic[T]`, `SpinLock`, and the five memory orderings | — |
| [`sysl.fenv`](/library/fenv/) | the floating-point environment — `rounding`/`set_rounding`, `with_rounding`, the five flags (`flags`, `clear_flags`), flush-to-zero and default-NaN — which a [`@strict_fp`](/reference/attributes/#strict_fp--floating-point-that-follows-the-environment-it-runs-in) body follows | a floating-point unit |
| [`sysl.cpu`](/library/cpu/) | `has`, which asks the processor a program is running on whether it has an instruction-set extension — the question an [`@unchecked("…")`](/reference/attributes/#extensions--a-body-compiled-for-instructions-the-build-does-not-promise) block promises was asked — and `names`, the extensions there are to ask about; `sysctlbyname`, `getauxval` or `cpuid`, asked once | `os` |
| [`sysl.io.poll`](/library/poll/) | the kernel's readiness set over many descriptors — `Poller.open`, `register`, `modify`, `deregister` with a token and a `Mode` (level, one-shot, edge), a `wait` that fills the caller's slice and allocates nothing, a `Waker` for any thread, a `WakeFd` registered like a descriptor, and `fd()` for nesting; kqueue or epoll, answered by the program where there is no C library (`sysl.io.sys`) | `os` |
| [`sysl.fs.watch`](/library/watch/) | watching files and directories for changes — `Watcher.open`, `add`, `remove`, a `read` that never waits and answers `Created`, `Removed`, `Modified`, `Renamed`, `Attributes` and `Overflow` with their paths, and `fd()`, the kernel's own descriptor, for `readable` or a `Poller`; kqueue or inotify, non-recursive, answered by the program where there is no C library (`sysl.fs.sys`) | `os` |
| [`sysl.threads`](/library/threads/) | `spawn`, `Thread.join`, `yield_now`, `Mutex[T]`, `Condvar`, and `Channel[T]` — the bounded queue two threads hand values across | `os` |
| [`sysl.fiber`](/library/fiber/) | stacks a program makes for itself and the switch between them — `Stack.reserve` (committed as touched, a [guard that reports an overflow](/library/fiber/#an-overflow-says-it-is-one)), `Context.start`, `switch` — what a runtime builds lightweight threads on, and [what stays with the carrier](/library/fiber/#a-fiber-may-move-between-threads) when a fiber moves | `posix`, aarch64 or x86_64 |
| [`sysl.term`](/library/term/) | the escape sequences a terminal understands — colour, emphasis, the screen, and the alternate screen and synchronized redraw a full-screen program draws with | — |
| [`sysl.term.keys`](/library/term/#reading-keys--sysltermkeys) | keystrokes out of a terminal's bytes — `KeyDecoder` and `Key`: both spellings of every arrow, the numbered keys, Alt, and a lone Escape told apart by `pause` | — |
| [`sysl.posix.tty`](/library/term/#whether-to-write-escapes-at-all--syslposixtty) | whether to write them at all — `is_tty`, `color_wanted`, `color`, `color_err` — the window's size (`size`, `window_size`), and the host's half of taking the terminal over: `flush`, `tty_writer`, and `sysl.tty`'s `raw`, `hidden` and `cooked` under this module's names | `posix` |
| [`sysl.tty`](/library/term/#taking-the-terminal-over--sysltty) | a terminal's mode — `raw`, `hidden` for a password, `cooked`, and `mode`/`set_mode` over a `Mode`; answered by the program where there is no C library (`sysl.tty.sys`) | `os` |
| [`sysl.term.edit`](/library/term/#reading-a-line--sysltermedit) | a line editor for a terminal with no line discipline — echo, editing, history, over a `Reader` and a `Writer` | — |
| [`sysl.slices`](/library/slices/) | what a program does *to* a `[]T` — searching, comparing, `reverse`, `copy`, two sorts that neither allocate, `binary_search`, and `as_ptr` for a C binding | — |
| [`sysl.seq`](/library/seq/) | what a program asks *of* a sequence — `map`, `filter`, `fold`, `any`, `all`, `find`, `position`, `count_where`, `each`, `flat_map`, on a slice or a `Buf` alike | — |
| [`sysl.graphs`](/library/graphs/) | a directed graph as a node count and a successor function (or an adjacency list) — `components`, its strongly connected components [callees first](/library/graphs/#components-come-callees-first), and `topological_order`, an order or [the cycle that prevents one](/library/graphs/#a-topological-order-or-the-cycle); iterative, O(n + e), a few allocations a call | — |
| [`sysl.encoding`](/library/encoding/) | hexadecimal and base64 both ways, fixed-width integers to and from bytes at either byte order, and `DecodeError` | — |
| [`sysl.encoding.json`](/library/json/) | JSON read into a `Json` tree that keeps its order and its integers, written back compactly or `pretty`, and refused with a `JsonError` naming line and column; `to_json`/`from_json` for any type that derives `Codec` | — |
| [`sysl.codec`](/library/codec/) | `derives Codec` on a struct or an enum, read and written by any format — the `Encode`/`Decode` traits, a format's `Encoder`/`Decoder`, `@rename`, `@default`, `@skip`, `@flatten`, `@tag`, and a `CodecError` naming the path and the byte | — |
| [`sysl.crypto`](/library/crypto/) | the SHA-2 family, SHA-1 and HMAC over any of them — digests as bytes, a hasher that streams, and no allocator | — |
| [`sysl.checksum`](/library/checksum/) | CRC-32 (the zip, PNG and Ethernet one) and CRC-32C (iSCSI's, ext4's, RocksDB's; the machine's instruction where it has one) — in one call or fed in pieces; `hash64`, a stable seeded hash for tables; for accidental corruption, not security | — |
| [`sysl.hint`](/library/hint/) | `black_box`, an identity the optimizer must treat as opaque, so a test or a benchmark keeps a value of any type from being folded or dropped; `prefetch`, which asks for memory to be brought into the cache before it is read | — |
| [`sysl.rand`](/library/rand/) | PCG32, seeded by the caller and reproducible — `below` without modulo bias, `range`, `unit`, `shuffle` | — |
| [`sysl.posix.rand`](/library/rand/#taking-a-seed-from-the-host--syslposixrand) | `seed_from_os` and `entropy_from_os`, kept apart so the generator stays freestanding | `posix` |
| [`sysl.args`](/library/args/) | command-line options — `Scan`, `Options`, and `args_of` for a raw `argv` | — |
| [`sysl.log`](/library/log/) | structured logging — a `Record`, a `Sink` of one method, `text` and `json` renderings, and a threshold that [costs a relaxed load](/library/log/#the-threshold-is-an-atomic-and-the-sink-is-under-a-lock) on a filtered call | — |
| [`sysl.testing`](/reference/attributes/#a-test-may-find-out-that-it-cannot-run) | `skip(why)` — a `@test` that finds out it cannot run ends without a verdict, reported as skipped | — |
| [`sysl.harness`](/library/harness/) | a test framework that runs **on the target** — `run`, `check`, `check_eq`, `check_slice_eq`, `skip`, and a tally | — |
| [`sysl.sys`](/library/sys/) | the platform seam — what a freestanding target replaces | — |

**The split is by capability, not by taste**, and the namespace is the column written into the path.
`sysl.fs` is `requires os`, because a filesystem is something the environment either has or does not
— and files exist on operating systems that are not POSIX, which is why it is the one gated module
that does *not* sit under `sysl.posix`. **Everything under `sysl.posix` is `requires posix, libc` and
nothing else**: threads because pthreads is what they are, `tty` because `isatty` and `termios` are,
`rand` because entropy comes from the kernel, `time` because `clock_gettime` is a call into
it — and `libc` because each of them calls those functions by symbol, so it needs a C library to
link against as well as POSIX's behaviour. So a module a target cannot support is not one that
fails to link — it is one a [capability clause](/reference/modules/) will not let that program import
in the first place, and now one you can spot by its name.

**`sysl.path` is the same rule one step further out**, and the clearest instance of it: not a
submodule of `sysl.fs` but a module beside it, because it requires **nothing**. It touches no
syscall — it is string manipulation whose rules happen to be per-platform — so one `getcwd` filed
next to `join` would have taken the whole of path handling away from every program that has no
operating system to ask. What that buys is concrete rather than tidy: a module loader can resolve an
import and then say *which file* it could not read, which is only writable because the resolution
never touched the disk.

It is also why `sysl.posix.tty`, `sysl.posix.rand` and `sysl.posix.time` are modules of their own
rather than functions in `sysl.term`, `sysl.rand` and `sysl.time`. **A requirement is module-wide**,
so one function asking for `posix`
beside the escape sequences would have taken all forty constants away from the allocator-free programs
that most want to colour a line; one asking for it beside the generator would have taken PCG32
away from every target that has no operating system to seed it from; and one asking for it beside
`Instant` would have taken the whole civil calendar away from a program that only wanted to add two
durations. Three instances of one shape, and
the shape is worth naming: where a module is portable except for how it gets started, the *getting
started* goes in a submodule.

That is why the atomics live apart from the threads: `sysl.sync` requires **nothing**, so a kernel
can have a spinlock without acquiring a scheduler along with it.

**`alloc` is not in that column, and the omission is the point.** No module requires it, because
allocation is refused at the **call** rather than at the import — so a program under `no alloc` still
imports `sysl.text` and still gets `from_utf8`, the cursors, and `Search`, and is refused only where
it reaches for `join` or a `StrBuilder`. A capability that gated whole modules would have cost the
allocator-free subset most of the library it can actually use.

## What belongs here, and what is a package

**The library is what a program cannot get on with the language without.** That is the whole rule, and
it is a principle rather than a list because a list goes stale the first time somebody adds a module
and answers nothing about the next one.

Read as a question to ask of a candidate: **can a program take part in the language without it?**

- **Yes, and it is a domain** — matrices, an FFT, a JSON parser, a QR encoder, a physics engine.
  Those are **packages**, fetched by coordinate. They are not lesser; they are simply not what
  *everybody* has to have, and a standard library that carried one carries an opinion about what
  everybody is writing.
- **No, because the language desugars onto it** — `Option` and `Result` for `?`, `Display` for an
  interpolation hole, `Iterate` for `for … in`, the operator traits for `+`, `Drop` for a
  destructor, `From` for a `?` across two error types. These are in `sysl` itself, unimported, because
  a program that had to name them would be naming part of the language.
- **No, because it is the platform** — the filesystem, the clock, the environment, threads, the
  terminal, starting another process. These are modules a program **imports**, and they are here
  rather than in packages because there is one right answer per operating system and every program
  that wants one wants the same one.
- **No, because all code touches it** — text, slices, sequences, containers, hashing, formatting,
  encoding. The line here is the vaguest of the four and the test is the same: a program that avoided
  `sysl.text` would be writing UTF-8 validation, which is not a domain, it is a tax.

**The `display_*` renderers are the boundary case, and they sharpen the rule rather than escaping
it.** No desugaring names one, so the letter of the first test puts them in a `sysl.fmt` — and the
split was tried and works. They stay in `sysl` because **a program writing `impl Display` is not
reaching for a library; it is implementing a language feature**, and the renderers are the vocabulary
that contract is written in. A program that could not write its `display` body without an import has
been asked to name part of the language.

**Two things have left for being domains**, which is the rule working rather than a reversal: matrices
and vectors went out to [`linalg`](https://github.com/sysl-lang/linalg) and the FFT to
[`fft`](https://github.com/sysl-lang/fft). Both were leaves — nothing else in the library imported
them — and both were a *subject* in a library otherwise made of the platform and of things all code
touches. `sysl.math.complex` stays, and the reason generalises: standard libraries across languages
carry the complex **type** and leave the algorithms over it to packages.

**What "complete" means here is that the four answers above are covered, not that the list is long.**
A module added because it would be useful, rather than because one of the four asks for it, is a
package that has not been written yet.

## Where some of this already is

Three pieces of the library are documented in the reference instead, because the language has
machinery that only makes sense beside them:

- **`Option`, `Result` and the `Fallible` latch** are on [errors and
  contracts](/reference/errors/), because `?` is a language form and it is what those types are for.
- **`assert` and `panic`** are on [attributes and compile time](/reference/attributes/), beside the
  `@test` protocol they exist to serve.
- **The operator traits** — which trait a `+` or a `<` reaches — are on
  [expressions](/reference/expressions/), because dispatch is a rule about the operator rather than
  about the trait.

This section links to them rather than repeating them.
