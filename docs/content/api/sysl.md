---
title: sysl
layout: api-module
headingShift: 0
slugStyle: github
module: sysl
summary: "The core: what every program has without importing anything."
---

`Option` and `Result`, the operator and rendering traits, `println` and the assertions, `exit` for a
program that chooses its own status. Nothing here is asked for by name — a file that declares no
imports at all can still write `Some(3)`, `assert`, `f"..."` and `x + y`, and that is what makes
this module the one a reader meets first.

**It is fourteen files and none of them speaks for the whole**, which is why this one exists and
holds nothing else. `check.sysl` is the assertions, `option.sysl` the optional value,
`ops.sysl` the trait catalog, `print.sysl` the printing surface; each is a good file with a good
header, and any one of them standing in for the module would describe a corner of it as though it
were the middle.

## Index

[`DebugDepth`](#debugdepth) [`cpu_name`](#cpu_name) [`esink`](#esink) [`f`](#f) [`s`](#s) [`sink`](#sink) [`target_name`](#target_name) [`assert`](#assert) [`assert_eq`](#assert_eq) [`assert_ne`](#assert_ne) [`assert_slice_eq`](#assert_slice_eq) [`at`](#at) [`at`](#at-1) [`caller_location`](#caller_location) [`cpu`](#cpu) [`cpu_count`](#cpu_count) [`dc`](#dc) [`dc`](#dc-1) [`debug`](#debug) [`debug_address`](#debug_address) [`debug_enter`](#debug_enter) [`debug_leave`](#debug_leave) [`debug_padded`](#debug_padded) [`debug_quoted`](#debug_quoted) [`debug_union`](#debug_union) [`display_bf16`](#display_bf16) [`display_bool`](#display_bool) [`display_char`](#display_char) [`display_digits`](#display_digits) [`display_f128`](#display_f128) [`display_f128_shortest`](#display_f128_shortest) [`display_f16`](#display_f16) [`display_f32`](#display_f32) [`display_f32_shortest`](#display_f32_shortest) [`display_fill`](#display_fill) [`display_int`](#display_int) [`display_pad`](#display_pad) [`display_part`](#display_part) [Display for bool](#display-for-bool) [`display_real`](#display_real) [`display_real_shortest`](#display_real_shortest) [`display_str`](#display_str) [`display_uint`](#display_uint) [`dmb`](#dmb) [`dsb`](#dsb) [`encode_utf8`](#encode_utf8) [`eprint`](#eprint) [`eprintln`](#eprintln) [`eprints`](#eprints) [`eputbytes`](#eputbytes) [`flush`](#flush) [`format_count_of`](#format_count_of) [`hash_bool`](#hash_bool) [`hash_run`](#hash_run) [`hash_str`](#hash_str) [`hash_u128`](#hash_u128) [`hash_u64`](#hash_u64) [`ic`](#ic) [`ic`](#ic-1) [`ic`](#ic-2) [`isb`](#isb) [`nop`](#nop) [`os`](#os) [`panic`](#panic) [`print`](#print) [`println`](#println) [`prints`](#prints) [`putbytes`](#putbytes) [`read_sysreg`](#read_sysreg) [`sev`](#sev) [`sevl`](#sevl) [`slice_iter`](#slice_iter) [`stderr`](#stderr) [`stdout`](#stdout) [`tlbi`](#tlbi) [`tlbi`](#tlbi-1) [`trap`](#trap) [`wfe`](#wfe) [`wfi`](#wfi) [`write_pstate`](#write_pstate) [`write_sysreg`](#write_sysreg) [`exit`](#exit) [`AtOp`](#atop) [`BarrierOption`](#barrieroption) [`ByAddress`](#byaddress) [`ChainIter`](#chainiter) [`Counting`](#counting) [`CountKind`](#countkind) [`Cpu`](#cpu-1) [`DcOp`](#dcop) [`DedupIter`](#dedupiter) [`DifferenceIter`](#differenceiter) [`Embedded`](#embedded) [`EnumerateIter`](#enumerateiter) [`FilterIter`](#filteriter) [`FilterMapIter`](#filtermapiter) [`FInterpolator`](#finterpolator) [`FlatMapIter`](#flatmapiter) [`FlattenIter`](#flatteniter) [`FormatSpec`](#formatspec) [`Formatting`](#formatting) [`IcOp`](#icop) [`InspectIter`](#inspectiter) [`IntersectionIter`](#intersectioniter) [`Kind`](#kind) [`Location`](#location) [`MapIter`](#mapiter) [`MergeIter`](#mergeiter) [`Option`](#option) [`Order`](#order) [`Os`](#os-1) [`PeekableIter`](#peekableiter) [`Range`](#range) [`Rendering`](#rendering) [`Result`](#result) [`RevIter`](#reviter) [`Rounding`](#rounding) [`SInterpolator`](#sinterpolator) [`SkipIter`](#skipiter) [`SkipWhileIter`](#skipwhileiter) [`SliceIter`](#sliceiter) [`Stderr`](#stderr-1) [`Stdout`](#stdout-1) [`StepByIter`](#stepbyiter) [`SymmetricDifferenceIter`](#symmetricdifferenceiter) [`TakeIter`](#takeiter) [`TakeWhileIter`](#takewhileiter) [`TlbiOp`](#tlbiop) [`UnionIter`](#unioniter) [`ZipIter`](#zipiter) [`Add`](#add) [`AnyBits`](#anybits) [`Back`](#back) [`BitAnd`](#bitand) [`BitOr`](#bitor) [`BitXor`](#bitxor) [`Building`](#building) [`Carrying`](#carrying) [`Checked`](#checked) [`Debug`](#debug-1) [`Display`](#display) [`Div`](#div) [`Drop`](#drop) [`EmbeddedFiles`](#embeddedfiles) [`Eq`](#eq) [`Fallible`](#fallible) [`FixedPoint`](#fixedpoint) [`FloatBits`](#floatbits) [`Fn0`](#fn0) [`Fn1`](#fn1) [`Fn2`](#fn2) [`Fn3`](#fn3) [`Fn4`](#fn4) [`From`](#from) [`FromIter`](#fromiter) [`FromRepr`](#fromrepr) [`Hash`](#hash) [`Index`](#index) [`IndexPlace`](#indexplace) [`IndexSet`](#indexset) [`Integer`](#integer) [`Interpolator`](#interpolator) [`Iterable`](#iterable) [`Iterate`](#iterate) [`Mul`](#mul) [`Neg`](#neg) [`Not`](#not) [`Nullable`](#nullable) [`One`](#one) [`Ord`](#ord) [`PartialOrd`](#partialord) [`Rem`](#rem) [`Send`](#send) [`Share`](#share) [`Shl`](#shl) [`Shr`](#shr) [`SimpleEnum`](#simpleenum) [`SpecBuilding`](#specbuilding) [`Sub`](#sub) [`Walk`](#walk) [`Writer`](#writer) [`Zero`](#zero) [Back for ChainIter\[I, J\]](#back-for-chainiteri-j) [Back for FilterIter\[I, P\]](#back-for-filteriteri-p) [Back for FilterMapIter\[I, F, U\]](#back-for-filtermapiteri-f-u) [Back for InspectIter\[I, F\]](#back-for-inspectiteri-f) [Back for MapIter\[I, F, U\]](#back-for-mapiteri-f-u) [Back for Range\[T\]](#back-for-ranget) [Back for RevIter\[I\]](#back-for-reviteri) [Back for SliceIter\[T\]](#back-for-sliceitert) [Building for Formatting](#building-for-formatting) [Building for Rendering](#building-for-rendering) [Debug for (..A)](#debug-for-a) [Debug for \*const T](#debug-for-const-t) [Debug for \[\]T](#debug-for-t) [Debug for \[N\]T](#debug-for-nt) [Debug for bf16](#debug-for-bf16) [Debug for bool](#debug-for-bool) [Debug for char](#debug-for-char) [Debug for F](#debug-for-f) [Debug for f128](#debug-for-f128) [Debug for f16](#debug-for-f16) [Debug for f32](#debug-for-f32) [Debug for never](#debug-for-never) [Debug for Option\[T\]](#debug-for-optiont) [Debug for real](#debug-for-real) [Debug for Result\[T, E\]](#debug-for-resultt-e) [Debug for string](#debug-for-string) [Debug for T](#debug-for-t-1) [Debug for T](#debug-for-t-2) [Debug for unit](#debug-for-unit) [Debug for weak T](#debug-for-weak-t) [Display for (..A)](#display-for-a) [Display for \[\]T](#display-for-t) [Display for \[N\]T](#display-for-nt) [Display for bf16](#display-for-bf16) [Display for char](#display-for-char) [Display for Embedded](#display-for-embedded) [Display for f128](#display-for-f128) [Display for f16](#display-for-f16) [Display for f32](#display-for-f32) [Display for Location](#display-for-location) [Display for never](#display-for-never) [Display for Option\[T\]](#display-for-optiont) [Display for Range\[T\]](#display-for-ranget) [Display for real](#display-for-real) [Display for Result\[T, E\]](#display-for-resultt-e) [Display for string](#display-for-string) [Display for T](#display-for-t-1) [Display for T](#display-for-t-2) [Display for unit](#display-for-unit) [EmbeddedFiles for \[\]const Embedded](#embeddedfiles-for-const-embedded) [Eq for (..A)](#eq-for-a) [Eq for \[\]T](#eq-for-t) [Eq for \[N\]T](#eq-for-nt) [Eq for ByAddress\[T\]](#eq-for-byaddresst) [Eq for never](#eq-for-never) [Eq for Option\[T\]](#eq-for-optiont) [Eq for Result\[T, E\]](#eq-for-resultt-e) [Eq for unit](#eq-for-unit) [Fallible for Counting](#fallible-for-counting) [Fallible for Rendering](#fallible-for-rendering) [Fallible for Stderr](#fallible-for-stderr) [Fallible for Stdout](#fallible-for-stdout) [FloatBits for bf16](#floatbits-for-bf16) [FloatBits for f128](#floatbits-for-f128) [FloatBits for f16](#floatbits-for-f16) [FloatBits for f32](#floatbits-for-f32) [FloatBits for real](#floatbits-for-real) [FromIter for \[\]T](#fromiter-for-t) [FromIter for string](#fromiter-for-string) [FromRepr for E](#fromrepr-for-e) [Hash for (..A)](#hash-for-a) [Hash for \[\]T](#hash-for-t) [Hash for \[N\]T](#hash-for-nt) [Hash for bool](#hash-for-bool) [Hash for ByAddress\[T\]](#hash-for-byaddresst) [Hash for char](#hash-for-char) [Hash for never](#hash-for-never) [Hash for Option\[T\]](#hash-for-optiont) [Hash for string](#hash-for-string) [Hash for T](#hash-for-t-1) [Hash for unit](#hash-for-unit) [Interpolator for FInterpolator](#interpolator-for-finterpolator) [Interpolator for SInterpolator](#interpolator-for-sinterpolator) [Iterable for \[\]const T](#iterable-for-const-t) [Iterate for ChainIter\[I, J\]](#iterate-for-chainiteri-j) [Iterate for DedupIter\[I, T\]](#iterate-for-dedupiteri-t) [Iterate for DifferenceIter\[I, J, T\]](#iterate-for-differenceiteri-j-t) [Iterate for EnumerateIter\[I\]](#iterate-for-enumerateiteri) [Iterate for FilterIter\[I, P\]](#iterate-for-filteriteri-p) [Iterate for FilterMapIter\[I, F, U\]](#iterate-for-filtermapiteri-f-u) [Iterate for FlatMapIter\[I, F, J\]](#iterate-for-flatmapiteri-f-j) [Iterate for FlattenIter\[I, J\]](#iterate-for-flatteniteri-j) [Iterate for InspectIter\[I, F\]](#iterate-for-inspectiteri-f) [Iterate for IntersectionIter\[I, J, T\]](#iterate-for-intersectioniteri-j-t) [Iterate for MapIter\[I, F, U\]](#iterate-for-mapiteri-f-u) [Iterate for MergeIter\[I, J, T\]](#iterate-for-mergeiteri-j-t) [Iterate for PeekableIter\[I, T\]](#iterate-for-peekableiteri-t) [Iterate for Range\[T\]](#iterate-for-ranget) [Iterate for RevIter\[I\]](#iterate-for-reviteri) [Iterate for SkipIter\[I\]](#iterate-for-skipiteri) [Iterate for SkipWhileIter\[I, P\]](#iterate-for-skipwhileiteri-p) [Iterate for SliceIter\[T\]](#iterate-for-sliceitert) [Iterate for StepByIter\[I\]](#iterate-for-stepbyiteri) [Iterate for SymmetricDifferenceIter\[I, J, T\]](#iterate-for-symmetricdifferenceiteri-j-t) [Iterate for TakeIter\[I\]](#iterate-for-takeiteri) [Iterate for TakeWhileIter\[I, P\]](#iterate-for-takewhileiteri-p) [Iterate for UnionIter\[I, J, T\]](#iterate-for-unioniteri-j-t) [Iterate for ZipIter\[I, J\]](#iterate-for-zipiteri-j) [Nullable for \*const T](#nullable-for-const-t) [Nullable for \*T](#nullable-for-t) [One for bf16](#one-for-bf16) [One for f16](#one-for-f16) [One for f32](#one-for-f32) [One for real](#one-for-real) [Ord for (..A)](#ord-for-a) [Ord for \[\]T](#ord-for-t) [Ord for \[N\]T](#ord-for-nt) [Ord for never](#ord-for-never) [Ord for unit](#ord-for-unit) [PartialOrd for (..A)](#partialord-for-a) [PartialOrd for \[\]T](#partialord-for-t) [PartialOrd for \[N\]T](#partialord-for-nt) [PartialOrd for never](#partialord-for-never) [PartialOrd for unit](#partialord-for-unit) [PeekableIter\[I, T\]](#peekableiteri-t) [SpecBuilding for Formatting](#specbuilding-for-formatting) [Writer for Counting](#writer-for-counting) [Writer for Rendering](#writer-for-rendering) [Writer for Stderr](#writer-for-stderr) [Writer for Stdout](#writer-for-stdout) [Zero for bf16](#zero-for-bf16) [Zero for f16](#zero-for-f16) [Zero for f32](#zero-for-f32) [Zero for real](#zero-for-real)

## Constants

### `DebugDepth`

```sysl
const DebugDepth: int = 32
```

How deep a supplied rendering may nest before it stops and writes `…` in place of the rest. A
reference is followed like any field, so a structure that refers back to itself would otherwise
render for ever; the limit is what makes every value safe to show, and it is deep enough that
only a cycle or a very long chain reaches it.

## Values

### `cpu_name`

```sysl
val cpu_name = "aarch64"
```

### `esink`

```sysl
val esink: *Stderr = ptr_cast(0)
```

The `*Stderr` that `stderr()` hands out as a `*Writer`; stateless for the same reason `sink` is.

### `f`

```sysl
val f = FInterpolator()
```

The interpolator `f"…"` calls; `sysl.f"…"` reaches it past a local of the name.

### `s`

```sysl
val s = SInterpolator()
```

The interpolator `s"…"` calls. A local or a parameter named `s` hides it, as it hides any name;
`sysl.s"…"` still reaches it.

### `sink`

```sysl
val sink: *Stdout = ptr_cast(0)
```

The `*Stdout` that `stdout()` hands out as a `*Writer`.

A writer with no state has nothing for its data word to point at, so the pointer the sink is built
on addresses nothing -- and nothing ever reads through it, because `write` above never looks at
`self`. The type carries the whole of what this sink is.

### `target_name`

```sysl
val target_name = __TARGET__
```

The target this program was compiled for, by the name `--target` takes: `"thumb-freestanding"`,
`"aarch64-macos"` -- the host's own name where the build named none.

**It is finer than `cpu_name` and `os()` together**: two targets may share a processor and a
system and differ in their floating-point unit, and only the name tells them apart. It is the
compiler's `__TARGET__`, so it folds wherever a constant does.

## Functions

### `assert`

```sysl
assert(cond: bool, msg: string = "", file: string = "", line: long = 0)
```

The condition is checked and nothing else is: a false one names where it was written, and the
message if it was given one.

`panic` is tracked as this is, so the location travels to it with nothing written here.

### `assert_eq`

```sysl
assert_eq[T: Eq + Debug](got: T, want: T, msg: string = "", file: string = "", line: long = 0)
```

`got` and `want` in that order, which is Go's and the order a failure is read in: what happened,
then what was meant to.

### `assert_ne`

```sysl
assert_ne[T: Eq + Debug](got: T, unwanted: T, msg: string = "", file: string = "", line: long = 0)
```

The opposite check: `got` must differ from `unwanted`. The two are equal when it fails, so the
report shows the value once: `got 5, want anything else`. A string keeps its quotes, as in
`assert_eq`'s report.

### `assert_slice_eq`

```sysl
assert_slice_eq[T: Eq + Debug](got: []const T, want: []const T, msg: string = "", file: string = "", line: long = 0)
```

The same for a slice, which needs more than `==` to be useful: a report saying two slices differ
sends its reader to find out where, and finding out where is a loop nobody wants to write at each
call. Length first, since a length mismatch explains every index after the shorter one.

### `at`

```sysl
at(const op: AtOp, va: u64) -> u64
```

Translates a virtual address on AArch64 and answers `PAR_EL1`: `at(s1e1r, va)`.

The answer holds the physical address, or bit 0 set and the fault where the translation failed.
The `isb` the architecture requires between the translation and the read of `PAR_EL1` is part of
the call.

### `at`

```sysl
at[T](const op: AtOp, va: *const T) -> u64
```

Translates the address a pointer holds, on AArch64, and answers `PAR_EL1`: `at(s1e1r, p)`.

### `caller_location`

```sysl
caller_location() -> Location
```

Where the function this is written in was called from -- the line of the call, where that
function is `@track_caller`, and the line of this call otherwise. A chain of tracked functions
answers the outermost call that is not itself in one.

### `cpu`

```sysl
cpu() -> Cpu
```

Which processor this program was compiled for, on the same terms as `os` above: a constant the
compiler already holds, reaching an expression rather than a gated line.

A program wanting an address width should ask for one -- `sizeof(usize)` is the question, and it
is right for a processor this list has not got yet.

### `cpu_count`

```sysl
cpu_count() -> usize
```

How many logical processors this machine has online -- the number to size a pool of workers
by, so that a program starting one job per processor neither leaves processors idle nor queues
work behind itself.

**Unlike `cpu` above it is a question, not a constant**, because it is about the machine the
program is *running* on rather than the one it was compiled for: the same binary answers 4 on a
laptop and 64 on a build server. "Online" is the word that matters -- a processor the system has
taken offline is not one a program can schedule work on, so it is not counted.

It is never less than one, since no program runs on zero processors, and a caller dividing work
by it should not have to say so. **It needs an operating system to ask, and says so**: a module
that has given up `os` is refused at the call. Where there is no POSIX `sysconf` to ask -- a
freestanding image, WASI -- the answer is that one.

### `dc`

```sysl
dc(const op: DcOp, addr: u64)
```

Maintains the data cache block holding an address, on AArch64: `dc(civac, addr)`.

### `dc`

```sysl
dc[T](const op: DcOp, addr: *T)
```

Maintains the data cache block a pointer points into, on AArch64: `dc(zva, block)`.

### `debug`

```sysl
debug[T](x: T) -> string
```

The string `x`'s `Debug` writes -- what `f"${x}%?"` makes, with no width. A string comes out
quoted and escaped, a structure with every field shown, a raw pointer as its address, a callable
as `<fn>`; a type with no `Debug` at all, an opaque one, as its name in angle brackets. A value
whose whole rendering is such a placeholder is told, as a warning, at the argument.

**Device memory is not read**: an array of `volatile` elements is shown as its type, `<[3]volatile
uint>`, and the compiler hands it over without loading it, since reading a register is an act
with consequences. A `volatile` scalar is read and shown as the number it holds.

### `debug_address`

```sysl
debug_address(a: usize, out: *Writer, fmt: FormatSpec)
```

An address, in lower-case hex with a `0x` and no padding digits -- what a raw pointer shows as,
the null one as `0x0`. A pointer is shown rather than followed: what it points at may be gone.

### `debug_enter`

```sysl
debug_enter() -> bool
```

Entered by every supplied rendering of a value with parts; whether there is room to go one level
deeper. Each call is paired with a `debug_leave`, whatever it answered.

### `debug_leave`

```sysl
debug_leave()
```

Leaves the level `debug_enter` entered: lowers the nesting depth by one. Every `debug_enter` is
paired with exactly one call to this, including when `debug_enter` answered `false`.

### `debug_padded`

```sysl
debug_padded[T: Debug](x: T, out: *Writer, fmt: FormatSpec)
```

`x`'s debug rendering in the field `fmt` describes, for a `Debug` written by hand that honours a
width by showing itself with none: the value is shown once into a counting sink with no width to
learn how long it comes out, then padded once around a second showing. Nothing is gathered. The
supplied `Debug` pads without it, since calling it from `debug` makes a cycle of calls.

### `debug_quoted`

```sysl
debug_quoted(text: []const u8, quote: u8, out: *Writer, fmt: FormatSpec)
```

`text` between two `quote` bytes, escaped, in the field `fmt` describes. Measured first where a
width was asked for, so nothing is gathered.

### `debug_union`

```sysl
debug_union[T](name: string, x: *T, out: *Writer, fmt: FormatSpec)
```

A union's rendering: its name and every byte of its storage in hex, `In6(00 00 … 01)`. Nothing
records which field a union holds, so no field is read, and showing one never traps whatever its
bytes are. A width pads the whole rendering, whose length is known before anything is written.

### `display_bf16`

```sysl
display_bf16(x: bf16, out: *Writer, fmt: FormatSpec)
```

A `bf16` the way `display_real` renders a `real`, in the digits a `bf16` needs; under a precision
it widens, exactly, and is `%g`'s.

### `display_bool`

```sysl
display_bool(b: bool, out: *Writer, fmt: FormatSpec)
```

### `display_char`

```sysl
display_char(ch: char, out: *Writer, fmt: FormatSpec)
```

### `display_digits`

```sysl
display_digits(text: []const u8, out: *Writer, fmt: FormatSpec)
```

### `display_f128`

```sysl
display_f128(x: f128, out: *Writer, fmt: FormatSpec)
```

An `f128` as `println`, `to_string` and a plain hole render it: `display_real`'s rule at binary128's width,
the fewest digits that read back as the same `f128`, set out positionally. A precision is a count of
significant digits, as `display_real` reads one, at most forty.

### `display_f128_shortest`

```sysl
display_f128_shortest(x: f128, out: *Writer, fmt: FormatSpec)
```

An `f128` in the fewest digits that read back as the same `f128` -- `0.1` for `0.1f128`, and the
thirty-odd digits a value that needs them has. It is binary128's own reading, never a `real`'s: no
digit of it passes through a narrower float.

### `display_f16`

```sysl
display_f16(x: f16, out: *Writer, fmt: FormatSpec)
```

An `f16` the way `display_real` renders a `real`, in the digits an `f16` needs; under a precision
it widens, exactly, and is `%g`'s.

### `display_f32`

```sysl
display_f32(x: f32, out: *Writer, fmt: FormatSpec)
```

An `f32` the way `display_real` renders a `real`, taken apart at its own width rather than widened:
`0.1` for `f32(0.1)`, the digits an `f32` needs and not the seventeen its widened value would.

### `display_f32_shortest`

```sysl
display_f32_shortest(x: f32, out: *Writer, fmt: FormatSpec)
```

An `f32` in the fewest digits that read back as the same `f32` -- `0.1` for `f32(0.1)`, where the
same value widened to a `real` needs seventeen.

### `display_fill`

```sysl
display_fill(out: *Writer, b: u8, n: int)
```

### `display_int`

```sysl
display_int(n: long, out: *Writer, fmt: FormatSpec)
```

The two below render a number a program already holds at 64 bits, and they are what a caller
with a `long` in hand reaches directly.

**Nothing in the library routes through them any longer.** Every integer, at every width, renders
from the one blanket `impl Display` in `display.sysl`, whose buffer is measured from the type it
was instantiated at. What that replaced was three ranges of special case: these two below 64
bits, a hand-rolled pair between 64 and 128 where C has no conversion wide enough, and above that
a fall back through `str` that allocated -- so the widest values were the ones a `no alloc`
module could not print, which is exactly backwards. The three wide renderers are gone with the
routing that chose them; these two stay because a `long` is a thing programs have.

`display_digits` above is where all of them ended, and it is where the blanket ends still.

### `display_pad`

```sysl
display_pad(text: []const u8, out: *Writer, fmt: FormatSpec)
```

### `display_part`

### Display for bool

```sysl
display_part[T: Display](x: T, out: *Writer, fmt: FormatSpec)
impl Display for bool
```

One part of a rendering made of parts -- an element, a payload, a field -- through its own
`Display`, except that **a raw pointer shows its address and is never followed**, as `println` shows
one. A `*P` meets `T: Display` through `P`, so `x.display(…)` on it would read the storage behind
it, which may be gone or never the program's. Every library rendering of a value that holds others
writes each part through this; a `Debug` writes each through `` `debug part` ``, which applies
the same rule.

### `display_real`

```sysl
display_real(x: real, out: *Writer, fmt: FormatSpec)
```

A float as `println`, `to_string` and a plain hole render it, which is what Rust's `{}` writes for the same
value: the fewest digits that read back as the same `real`, set out positionally -- `0.1`, `1`,
`100000000000000000000`, `0.0000001` -- never an exponent and never a trailing `.0`, with `-0`,
`inf`, `-inf` and `NaN`. A width pads it.

A precision asks for `%g` instead -- that many significant digits, correctly rounded, in whichever
of fixed point and an exponent `%g` picks, at most forty. Both are worked out in sysl, so neither
needs a C library or an allocator.

### `display_real_shortest`

```sysl
display_real_shortest(x: real, out: *Writer, fmt: FormatSpec)
```

A `real` written in the fewest digits that read back as the same number, which is what a
serializer needs and what `display_real` cannot give it.

A precision is a count of significant digits, so any fixed one is a choice between losing the
value and printing digits nobody asked for: six -- the default, and the one `str` shows a person
-- turns 3.141592653589793 into 3.14159, and seventeen turns 0.1 into 0.10000000000000001. What a
document wants is neither, and the answer has been the same since Steele and White: **the
shortest text that parses back to the value you started with**.

The digits are JavaScript's and Python's: the fewest that read back; among those, the closest to
the value; and a tie to the even digit. `shortest_real` finds them exactly, with no round trip
through a reader, and `shortest.sysl` says how. The spelling around them is `%g`'s, so `1e+23`,
`0.5`, `-0`, `inf` and `nan` read as they always have. A caller that needs `null` or `Infinity`
written for a non-finite value is writing a format's syntax and owns that decision.

### `display_str`

```sysl
display_str(s: string, out: *Writer, fmt: FormatSpec)
```

### `display_uint`

```sysl
display_uint(n: ulong, out: *Writer, fmt: FormatSpec)
```

### `dmb`

```sysl
dmb(const option: BarrierOption)
```

The data memory barrier, `dmb`, on AArch64 and M-profile Thumb: `dmb(ish)`.

The memory accesses before it are seen, by everything in the option's domain, before the ones
after it. It orders accesses; it does not wait for them to finish.

### `dsb`

```sysl
dsb(const option: BarrierOption)
```

The data synchronization barrier, `dsb`, on AArch64 and M-profile Thumb: `dsb(sy)`.

Nothing after it runs until the memory accesses and the cache, TLB and branch predictor
maintenance before it have finished, in the option's domain.

### `encode_utf8`

```sysl
encode_utf8(ch: char, into: []u8) -> usize
```

A character's UTF-8 bytes, written into storage the caller owns, answering how many were written.
No character needs more than four, so `var b: [4]u8` is always enough and always on the stack --
which is what keeps this usable where there is no allocator.

The caller supplying the buffer is what makes that true, and it is the same shape every other
place in the library takes when a result has a known bound. A slice with fewer than the four bytes
is a mistake in the program rather than a truncation, and the bounds check says so: how many bytes
are needed is not known until the character has been looked at, so there is no honest way to
answer "it did not fit" that is cheaper than having room.

**It lives in `sysl` rather than beside `from_utf8` in `sysl.text`, and that is forced.** A
submodule may name the standard module freely and `sysl` may not name back (`reference/modules.md
§ The module graph is acyclic`), so an encoder over in `sysl.text` would be one `println` of a `char`
could not call -- and the second encoder that would then have to be written for it is exactly the
hand-rolled copy this function exists to prevent. One encoder in an odd place beats two in tidy
ones.

### `eprint`

```sysl
eprint[..A](xs: ..A)
```

### `eprintln`

```sysl
eprintln[..A](xs: ..A)
```

### `eprints`

```sysl
eprints(s: string)
```

Write a string to standard error exactly as it is: no separator and no newline, and unbuffered, so
it has left the process when the call returns. An empty string writes nothing. The standard-error
counterpart of `prints`.

### `eputbytes`

```sysl
eputbytes(b: []const u8)
```

The other stream, which is where a program's diagnostics belong.

**The distinction is not decoration.** A program whose output is being read by another program --
piped, redirected, captured in a variable -- writes its answer to one stream and its complaints to
the other, so that a complaint never lands in the middle of the answer and a redirect that keeps
the answer still lets a person see what went wrong. `sysl.args` puts a usage error here and its
`--help` text on standard output for exactly that reason: the help *was* what was asked for.

It goes through `write` rather than through `putchar`'s neighbour `fputc`, and directly rather
than a byte at a time, because there is no buffer between this and the descriptor: a diagnostic
written just before the program stops has to have left, and C's standard error is unbuffered for
the same reason. That also makes it the one printing path whose output cannot be lost to a trap,
which is worth knowing when a program is being debugged.

A short write is looped over rather than ignored, since a signal may cut one anywhere, and a full
descriptor is waited for, as `putbytes` waits; a write that reports failure ends the loop, because
there is nowhere left to report *that* to.

### `flush`

```sysl
flush() -> int
```

Push everything `putbytes` has been holding out to wherever standard output is going, right now
rather than waiting for the buffer to fill or the process to exit.

**C fully buffers a stream that is not a terminal.** A live report -- rows streamed to a log as
they complete, output piped into another program, a test runner reading a child's output while it
still runs -- can otherwise sit on everything already printed until the process ends, because
`putbytes` writes through C's buffered `stdout`. This is the call that pushes it out early.

It goes through `sysl.io.sys`'s `fd_flush` hook for descriptor 1. On a hosted target the library
answers it as `fflush(NULL)` does, which flushes every open output stream rather than naming one --
`stdout` is a `#define` on Darwin (`reference/ffi.md § An extern also declares a variable`), so an
`extern` naming it by pointer would not link there, and flushing everything costs nothing a program
would notice, since there is normally only the one stream open to flush. A target with no C library
answers the hook itself. It answers zero, or a negative number where the flush failed.

`eprints` needs no matching call: `eputbytes` writes with a raw `write(2)`, which keeps no buffer
of its own to hold anything back.

### `format_count_of`

```sysl
format_count_of[C](n: C) -> int
```

A width or precision written as a hole, `${x}%.${n}f`, as the count `format_count` makes of it.

The count may be any integer up to 64 bits, a `usize` or an `i64` among them, and is saturated at
`int`'s range. Anything else is refused while compiling, at the hole: a count that is not an
integer, and one wider than 64 bits, which no `int` count could hold.

### `hash_bool`

```sysl
hash_bool(b: bool) -> u64
```

A `bool` is one bit, and one bit does not widen to a number in this language -- the same reason
`display_bool` exists rather than a widening into the integer renderer.

### `hash_run`

```sysl
hash_run[T: Hash](xs: []const T) -> u64
```

The fold the slice, the array, the `Buf` and the `Frozen` share.

### `hash_str`

```sysl
hash_str(s: string) -> u64
```

FNV-1a over the bytes, which is what a string is: a validated `[]u8`, so there is nothing to
decode and every byte counts once. It is not finished by a mixer: FNV's multiply carries a
difference in the last byte only a few bits up, but the table's own fold and multiply reach its top
bits from every bit.

### `hash_u128`

```sysl
hash_u128(v: u128) -> u64
```

Past 64 bits the two halves are hashed separately and combined, because the mixer above is
defined on a word and a wider integer has no single one.

### `hash_u64`

```sysl
hash_u64(v: u64) -> u64
```

The mixers a built-in's `Hash` membership renders through. A built-in has no `impl` block, so
there is no lowered `int.hash` to call; what it has is one of these, chosen by type, and naming
them is what lets a `Hash` written for a struct mix its own fields.

**It is the value xored with a constant, and nothing more**, so that zero does not hash to zero
and a fold of several hashes (`derives Hash`, a tuple) does not cancel a zero field. The mixing a
table needs is the table's own: `Map` folds the hash and multiplies it by the golden ratio before
taking its slot from the top bits, whatever `Hash` produced it. Doing it there rather than here is
what keeps the integer path to one multiply in all -- a multiply here and another in the table
would place a dense run of keys at random, where one multiply spaces them a slot apart -- and what
lets a hand-written `Hash` return a raw id.

**It is not seeded**, and neither is anything else here: the same key hashes to the same number in
every run and on every machine. A table fed keys chosen by an adversary can be made to collide;
one that must stand up to that wraps its key in a type whose `Hash` mixes in a secret.

### `ic`

```sysl
ic(const op: IcOp)
```

Invalidates the whole instruction cache, on AArch64: `ic(iallu)`.

### `ic`

```sysl
ic(const op: IcOp, addr: u64)
```

Invalidates the instruction cache block holding an address, on AArch64: `ic(ivau, addr)`.

### `ic`

```sysl
ic[T](const op: IcOp, addr: *const T)
```

Invalidates the instruction cache block a pointer points into, on AArch64: `ic(ivau, code)`.

### `isb`

```sysl
isb()
```

The instruction synchronization barrier, `isb`, on AArch64 and M-profile Thumb.

Every instruction after it is fetched again, so a change to a system register that the processor
reads while decoding has taken effect by the next instruction.

### `nop`

```sysl
nop()
```

The instruction that does nothing, `nop`, on AArch64, M-profile Thumb and RISC-V.

It takes one instruction's time and space and changes no state: padding a sequence whose length
matters, or a delay of a known number of cycles.

### `os`

```sysl
os() -> Os
```

Which operating system this program was compiled for.

**It is a constant, not a query.** A sysl program is compiled for exactly one target, so the
answer is something the compiler already holds and this costs a program nothing at run time --
there is no table to consult and no environment to read, and a freestanding target pays for it
exactly as much as a hosted one does, which is nothing.

**What it adds over `#if` is expression position.** `#if` gates lines, before the lexer, so a
program could already define a different `val` per platform; what it could not do is pass a
platform to a function, compare one, or `match` on one. This is that half:

```
val leaf = os() match
    MacOS -> "Library/Caches"
    Windows -> "AppData"
    _ -> ".cache"
```

**There is deliberately no `#else` under this**, so an operating system added to the compiler's
registry without a branch here fails to build for that target rather than quietly answering
something else.

### `panic`

```sysl
panic(msg: string, file: string = "", line: long = 0) -> never
```

The location is **streamed** rather than interpolated, and that is not a style choice: an
f-string builds a string, and building one makes heap storage, which would put `panic` and
everything through it out of reach of a module that declared `@no_alloc` (`reference/modules.md §
Capabilities are a module property`). An assertion is exactly what an allocator-free module wants
most, so it is composed of writes that each go straight to standard error's bytes.
Caught by the `@no_alloc` test that already existed.

### `print`

```sysl
print[..A](xs: ..A)
```

### `println`

```sysl
println[..A](xs: ..A)
```

The printing surface as ordinary library code. `println(a, b, c)` writes each value as it renders,
a space between them, and a newline; `eprintln` does the same on standard error. `print` and
`eprint` are the forms without the newline, on standard output and standard error. Every argument is evaluated, left to right, before anything is written,
because they are the arguments of an ordinary call.

**Every value prints.** A value renders through its `Display` where its type has one, and through
its `Debug` otherwise, so `println(p)` works for any struct or enum, and `impl Display` is how a
type says how it reads. It works on an unbounded type parameter too: the choice is made at each
instantiation.

**Printing a scalar allocates nothing**: an integer at any width renders into the frame and a string
goes straight to the sink. Separators go out as bytes rather than strings for the same reason.

### `prints`

```sysl
prints(s: string)
```

Write a string to standard output exactly as it is: no separator and no newline. An interior NUL
goes out like any other byte, and an empty string writes nothing. It is the bare string form of
`print`, with no formatting step in between.

### `putbytes`

```sysl
putbytes(b: []const u8)
```

The printing surface, which lives in the library rather than in the compiler: `println` and its
neighbours below are ordinary functions, and the compiler implements no printing of its own.

Everything goes out through the single sink `putbytes`, and that is not incidental: two mechanisms
means two buffers, and output emerging in the wrong order. Where there is a C library it hands the
whole buffer to stdio's `stdout` in one call -- counted rather than terminated, so an interior NUL
goes out like any other byte, which `puts`, `%s` and even `%.*s` would all stop at. It stays on
stdio rather than a raw `write(1, ...)` because C in the same program writing through `printf`
shares that buffer, and one queue is what keeps the two in order.

A freestanding target has no stdio, so there it writes a byte at a time through the `putchar` the
board supplies. That is also one of the two things such a target has to supply: answer `putchar`
with a `write` syscall, and `sysl.io.sys`'s `fd_read` hook with a `read` one, and the whole surface
above both is unchanged.

**A full descriptor is waited for, in non-blocking mode too.** The mode is shared with whoever else
holds the same terminal or pipe, so another process can turn it on; the bytes that do not fit wait
until they do, and arrive once and in order.

A short answer is looped over, and one that took nothing ends the loop -- the stream has failed, and
there is nowhere left to report that to.

### `read_sysreg`

```sysl
read_sysreg(const name: string) -> u64
```

The value of an AArch64 system register, `mrs`: `read_sysreg("cntfrq_el0")`.

The name is the Arm architecture's, in any case, or the generic `s<op0>_<op1>_c<n>_c<m>_<op2>`.
It is part of the instruction, so it is a constant, and the assembler is what knows whether the
register exists and can be read. Every call reads the register again.

### `sev`

```sysl
sev()
```

Send an event to every core, `sev`, on AArch64 and M-profile Thumb: it wakes the cores stopped
in `wfe()`.

### `sevl`

```sysl
sevl()
```

Send an event to this core alone, `sevl`, on AArch64: the next `wfe()` here returns at once.

### `slice_iter`

```sysl
slice_iter[T](xs: []const T) -> SliceIter[T]
```

The cursor over all of `xs`.

### `stderr`

```sysl
stderr() -> *Writer
```

Standard error as a `*Writer`, for rendering a value onto the diagnostic stream through its own
`Display` or `Debug`. The counterpart of `stdout()`: every call answers the same stateless sink.

### `stdout`

```sysl
stdout() -> *Writer
```

Standard output as a `*Writer`, for rendering a value into it through its own `Display` or `Debug`
(`value.display(stdout(), spec)`) rather than through a `print*` call. Every call answers the same
stateless sink, so it costs nothing and holds nothing.

### `tlbi`

```sysl
tlbi(const op: TlbiOp)
```

Invalidates TLB entries on AArch64, with an operation that takes no operand:
`tlbi(vmalle1is)`.

### `tlbi`

```sysl
tlbi(const op: TlbiOp, page: u64)
```

Invalidates TLB entries on AArch64, with an operation that reads a page, an ASID or both:
`tlbi(vae1is, page)`.

### `trap`

```sysl
trap() -> never
```

Stops the program at once, silently, with the target's trap instruction: `udf` on Thumb, `brk`
on AArch64, `unimp` on RISC-V, `ud2` on x86-64. It never returns, runs no `defer` and flushes nothing, which is what
a compiler-inserted check does, and it is legal on every target and under `@no_alloc`.

### `wfe`

```sysl
wfe()
```

Wait for an event, `wfe`, on AArch64 and M-profile Thumb.

The processor stops until an event arrives: an interrupt, or another core's `sev()`. A lock that
waits writes it in its loop.

### `wfi`

```sysl
wfi()
```

Wait for an interrupt, `wfi`, on AArch64, M-profile Thumb and RISC-V.

The processor stops until an interrupt is pending, whether or not interrupts are masked. It is
the body of an idle loop.

### `write_pstate`

```sysl
write_pstate(const field: string, const value: int)
```

Writes an AArch64 PSTATE field from a constant, `msr` with an immediate:
`write_pstate("daifset", 3)`.

The fields are `spsel`, `daifset`, `daifclr`, `pan`, `uao`, `dit`, `ssbs` and `tco`, which hold 0
to 15, and `allint` and `pm`, which hold 0 or 1. The value is part of the instruction, so it is a
constant, held to the field's range.

### `write_sysreg`

```sysl
write_sysreg(const name: string, value: u64)
```

Writes an AArch64 system register, `msr`: `write_sysreg("vbar_el1", base)`.

The name is a constant, as `read_sysreg`'s is. A PSTATE field (`daifset`, `daifclr`, `spsel`,
`pan`, …) is not written this way: its value is part of the instruction, and `write_pstate` is
the function that writes one.

## Externs

### `exit`

```sysl
extern exit(code: int) -> never
```

The hosted exit, and the one C declaration the library offers rather than keeps.

It takes no link name, which is deliberate where the four in `sysl.sys` all take one: this is the
library's offer of the hosted exit, a word every program has and the four platform names are not.
It is how a program *finishes* with a status of its own choosing, running every `atexit` handler on
the way out. A panic does not finish this way: it is a failure, and stops with `abort`
(`check.sysl`), except on a target with no operating system, whose board supplies this.

An extern's symbol is not qualified and cannot be, since it names something the linker already
has and the linker knows nothing about sysl's modules. So this is keyed under `sysl` like every
other name here while going on resolving to `exit`.

## Types

### `AtOp`

```sysl
enum AtOp
    s1e1r
    s1e1w
    s1e0r
    s1e0w
```

The stage 1 address translations of `at`: as EL1 (`s1e1`) or EL0 (`s1e0`) would see the address,
for a read (`r`) or a write (`w`).

### `BarrierOption`

```sysl
enum BarrierOption
    sy
    st
    ld
    ish
    ishst
    ishld
    nsh
    nshst
    nshld
    osh
    oshst
    oshld
```

What a barrier waits for: the domain it reaches and the accesses it orders.

`sy` is the whole system and every access. `ish`, `nsh` and `osh` are the inner shareable domain,
this core alone, and the outer shareable domain; a trailing `st` orders stores only, `ld` loads
only. An M-profile Thumb core has `sy` alone.

### `ByAddress`

```sysl
struct ByAddress[T]
    target: &T
```

A reference keyed by the object it names rather than by its value. A `&T` compares and
hashes as its referent does wherever `T` defines `Eq` and `Hash` (`reference/memory.md §
References compare through their referent`), which is what a table of values wants and not what a
table of *objects* does -- a visited set over a graph, a cache per node. Wrapping the reference
keys by its identity instead: two of these are equal exactly when they hold one object, whatever
`T` says, and they hash by the address, so the two always agree.

```
var seen: Set[ByAddress[Node]] = set()
seen.add(ByAddress(node))
```

### `ChainIter`

```sysl
struct ChainIter[I, J]
    a: I
    b: J
    second: bool
```

`a.chain(b)`; `second` once `a` has ended.

### `Counting`

```sysl
struct Counting
    n: usize
```

A sink that keeps the length of what it was given and drops the bytes, which is how a value made
of parts honours a width without gathering: the parts are rendered twice and stored nowhere,
rather than once into a buffer that has to be allocated. `sysl` cannot reach `sysl.buf` -- that
module is built on this one -- so a growable buffer is not available here even if one were wanted.

**Public, because the problem it answers is not the library's.** A specifier describes the field
the *whole* value occupies (`library/core.md § A specifier is the whole value's field`), so any
`Display` rendering more than one part has to know how wide the whole came out before it can pad
once -- and an implementation written outside `sysl` had nowhere to measure into but a buffer.
`[]T`, `Option`, `Result`, `Complex[F]` and the tuple above all honour a width this way, from five
separate files -- and so does **every derived `Display`**, which the compiler writes in this shape
(`reference/traits.md § The compiler writes four of them`).

### `CountKind`

```sysl
enum CountKind
    PlainCount
    SyncCount
```

The two kinds of count a counted reference comes in, which is what a `count K` parameter stands
for: the ordinary count of a `&T`, and the atomic count of a `&sync T`.

A program does not name this type or its variants. It writes `[count K]` in a declaration's
parameter list, `&K T` for a reference whose kind is the parameter, and `plain` or `sync` where an
instance is spelled: `Node[int, sync]`.

### `Cpu`

```sysl
enum Cpu
    Aarch64
    X86_64
    Riscv64
    Riscv32
    Thumb
    Wasm32
    X86
    Craft
```

The processor a program was compiled for, named as `#if` and an `asm` arm name it.

**`Thumb` rather than `Arm`, because it is the instruction set that a program gating on a
processor has to be right about** -- a Cortex-M executes Thumb and nothing else. The two widths of
RISC-V are two rows for the same reason a 32-bit and a 64-bit x86 are: an address width is the
thing most code asking this question is asking about.

### `DcOp`

```sysl
enum DcOp
    civac
    cvac
    cvau
    ivac
    zva
```

The data cache operations of `dc`, each on the block holding an address: clean and invalidate
(`civac`), clean to the point of coherency (`cvac`) or of unification (`cvau`), invalidate
(`ivac`), and zero (`zva`).

### `DedupIter`

```sysl
struct DedupIter[I, T]
    src: I
    prev: Option[T]
```

`it.dedup()`; `prev` is the element answered last, which a repeat of it is passed over against.

### `DifferenceIter`

```sysl
struct DifferenceIter[I, J, T]
    a: PeekableIter[I, T]
    b: PeekableIter[J, T]
```

`a.difference(b)`: the values of the left that are not in the right, in order.

### `Embedded`

```sysl
struct Embedded
    path: string
    bytes: []const u8
```

One file of a directory read while compiling, as `embed_dir("dir")` lists it.

`path` is the file's place under the directory that was embedded, with `/` between its parts on
every host -- `"boot.c"`, `"lib/mem.c"` -- and `bytes` is what the file held, laid down as
`embed("file")` lays one file down. Both are constant data in the program, so a list of them costs
no allocation, may sit in a module `val` on a target with no allocator, and is in the same order
on every machine: sorted byte by byte on `path`.

### `EnumerateIter`

```sysl
struct EnumerateIter[I]
    src: I
    at: usize
```

`it.enumerate()`; `at` is the index the next element gets.

### `FilterIter`

```sysl
struct FilterIter[I, P]
    src: I
    p: P
```

`it.filter(p)`.

### `FilterMapIter`

```sysl
struct FilterMapIter[I, F, U]
    src: I
    f: F
```

`it.filter_map(f)`.

### `FInterpolator`

```sysl
struct FInterpolator
end FInterpolator
```

The prefix `f`: `s`'s string, with a specifier allowed after each hole.

### `FlatMapIter`

```sysl
struct FlatMapIter[I, F, J]
    src: I
    f: F
    front: Option[J]
```

`it.flat_map(f)`; `front` is the cursor `f` answered last, until it ends.

### `FlattenIter`

```sysl
struct FlattenIter[I, J]
    src: I
    front: Option[J]
```

`it.flatten()`; `front` is the inner cursor being walked.

### `FormatSpec`

```sysl
struct FormatSpec
    width: int
    prec: int
    left: bool
```

What a format string's flags are carried in (`library/core.md § A specifier is the whole value's
field`): the field the whole value occupies, the precision each renderer reads in its own terms,
and which side the padding goes on.

What honours it is the `display_*` family, whose prose is where the three fields are explained.

### `Formatting`

```sysl
struct Formatting
    out: Rendering
```

The buffer an `f"…"` renders into: a `Rendering`, which also takes a hole's specifier.

### `IcOp`

```sysl
enum IcOp
    iallu
    ialluis
    ivau
```

The instruction cache operations of `ic`: invalidate all of it on this core (`iallu`) or on
every core of the inner shareable domain (`ialluis`), which take no operand, and invalidate the
block holding an address (`ivau`).

### `InspectIter`

```sysl
struct InspectIter[I, F]
    src: I
    f: F
```

`it.inspect(f)`.

### `IntersectionIter`

```sysl
struct IntersectionIter[I, J, T]
    a: PeekableIter[I, T]
    b: PeekableIter[J, T]
```

`a.intersection(b)`: the values in both, in order, the left's.

### `Kind`

```sysl
enum Kind
    Struct
    Tuple
    SimpleEnum
    DataEnum
    Union
    Array
    Vector
    Slice
    Int
    Float
    Fixed
    Bool
    Char
    String
    Unit
    Ref
    Weak
    Pointer
    Fn
    Trait
    Opaque
    Never
```

What a type is made of, as `T::Kind` answers it while compiling.

A subtype is the kind of the type it narrows, `volatile T` is the kind of `T`, and a bitfield
struct is a `Struct`. A function pointer of any convention is a `Fn`; a closure is reached
through a reference, so it is a `Ref`. A struct a C header declares with no body, and the C
variadic cursor, are `Opaque`. `never`, the type with no values, is `Never`: a body instantiated at
it asks what its parameter is as any instantiation does.

### `Location`

```sysl
struct Location
    at: *u8
```

Where a call was written, as `file:line:column`.

**What `caller_location()` answers, and what a `@track_caller` function reports**
(`reference/attributes.md § @track_caller`). The file is named as it sits in what was built --
`main.sysl`, `src/parse.sysl` -- which is the name a failed bounds check gives too, and the column
counts from one.

It is one pointer: the address of the NUL-terminated text the compiler laid down for the call,
which is the very text a failed check hands `sysl_bounds_fail` as `at`. A build that dropped
locations (`bounds_locations = false`) lays down none, and a location there is *unknown*: `known`
is false, the file is empty and the line and column are zero. Nothing about it allocates, so a
`@no_alloc` module can ask for one and print it.

| Member | Signature | Description |
|---|---|---|
| `known` | `known(self) -> bool` | Whether the build laid a location down for this call. |
| `text` | `text(self) -> []const u8` | The whole of it, `file:line:column`, or nothing where it is unknown. |
| `file` | `file(self) -> string` | The file, as the build names it -- a copy, so it allocates; `println(loc)` does not. |
| `file_bytes` | `file_bytes(self) -> []const u8` | The file's bytes where the location holds them, which costs nothing. |
| `line` | `line(self) -> u32` | The line, from one; zero where the location is unknown. |
| `column` | `column(self) -> u32` | The column, from one; zero where the location is unknown. |

### `MapIter`

```sysl
struct MapIter[I, F, U]
    src: I
    f: F
```

`it.map(f)`.

### `MergeIter`

```sysl
struct MergeIter[I, J, T]
    a: PeekableIter[I, T]
    b: PeekableIter[J, T]
```

`a.merge(b)`: every element of both, in order; on a tie the left's first.

### `Option`

```sysl
enum Option[T]
    None = 0
    Some(value: T)
```

A value that may be absent. This is an ordinary generic enum rather than anything the analyzer
builds: what the compiler knows is that `?` unwraps it and which variant means which, and it asks
`Library.tryVariants` for that rather than spelling the names.

`unwrap` and `expect` stop the program through `exit`, which is what `11-error-handling.md` says a
trap does under the `os` capability -- so neither needs compiler support of its own beyond
`@track_caller`, which is what lets the panic name the line that called them.

`None` is written `= 0`, so it is the zero value: a `var x: Option[T]` with no initializer, a
zeroed array of them and a struct field left to its zero all start out `None`.

| Member | Signature | Description |
|---|---|---|
| `is_some` | `is_some(self) -> bool` | Whether this is a `Some`. |
| `is_none` | `is_none(self) -> bool` | Whether this is `None`; the negation of `is_some`. |
| `unwrap_or` | `unwrap_or(self, default: T) -> T` | The value of a `Some`, or `default` on `None`. |
| `unwrap` | `unwrap(self) -> T` | The value, or -- on `None` -- a panic naming the line that called `unwrap`. |
| `expect` | `expect(self, msg: string) -> T` | `unwrap` with the panic line saying `msg`. |
| `unwrap_or_else` | `unwrap_or_else(self, f: () -> T) -> T` | The default computed rather than passed, for a default that costs something to make. |
| `map` | `map[U](self, f: T -> U) -> Option[U]` | The payload transformed, absence carried through. |
| `and_then` | `and_then[U](self, f: T -> Option[U]) -> Option[U]` | The same for a function that may itself answer nothing, which is what keeps the two from nesting: `map` of an `Option`-returning function is an `Option[Option[U]]` and this is not. |
| `or_else` | `or_else(self, f: () -> Option[T]) -> Option[T]` | Another option where this one is absent -- the first that has something wins. |
| `filter` | `filter(self, pred: T -> bool) -> Option[T]` | Absent unless the payload passes -- `Some(4).filter(even)` is `Some(4)` and `Some(5)` is `None`. |
| `ok_or` | `ok_or[E](self, e: E) -> Result[T, E]` | The crossing into the other enum: absence becomes the error the caller names. |
| `take` | `take(*self) -> Option[T]` | What the place held, leaving `None` in it -- the value moves out, no count is taken or given back. |
| `replace` | `replace(*self, x: T) -> Option[T]` | Puts `Some(x)` in the place and answers what it held, as `take` does. |

### `Order`

```sysl
enum Order
    Less
    Equal
    Greater
```

The answer of a three-way comparison: `a.compare(b)` is `Less`, `Equal` or `Greater` as `a` is
below, equivalent to, or above `b`. It is here, beside `Ord`, because `Ord.compare` answers it,
and so a program has it without an import, as it has `Option`; a program's own `Order` still wins
in its own files.

Not `Ordering`: that name is `sysl.sync`'s memory order. The variants are declared in ascending
order, so the derived `Ord` has `Less < Equal < Greater`; `==` is a simple enum's own.

| Member | Signature | Description |
|---|---|---|
| `reverse` | `reverse(self) -> Order` | The answer with its two ends exchanged: `a.compare(b).reverse()` is `b.compare(a)`. |
| `then` | `then(self, next: Order) -> Order` | `self`, unless it is `Equal`, and then `next` -- the lexicographic chaining of two keys: `a.x.compare(b.x).then(a.y.compare(b.y))`. |
| `is_lt` | `is_lt(self) -> bool` | `Less`. |
| `is_le` | `is_le(self) -> bool` | `Less` or `Equal`. |
| `is_gt` | `is_gt(self) -> bool` | `Greater`. |
| `is_ge` | `is_ge(self) -> bool` | `Greater` or `Equal`. |
| `is_eq` | `is_eq(self) -> bool` | `Equal`: the two compared values are equivalent under the order, which is not to say `==`. |
| `is_ne` | `is_ne(self) -> bool` | Not `Equal`. |

### `Os`

```sysl
enum Os
    MacOS
    Linux
    Windows
    Freestanding
    Android
    Wasi
    Ios
```

The operating system a program was compiled for.

**These are the same systems `#if` gates on**, under the same names a source file writes at
the margin: `#if macos` and `os() == MacOS` ask one question, and the two must never come to
disagree. `Freestanding` is a member because a target with no operating system under it is still a
target with an answer, and a program that has to say what it is running on would otherwise have
one case it could not spell.

`Android` is its own row rather than a kind of `Linux`, for the reason `Conditional.osSymbol`
gives: what a program asking this wants to know is which libc and which conventions it has, and
Bionic is neither glibc's nor its headers'. A program that means either writes
`os() == Linux || os() == Android`. `Ios` is likewise its own row beside `MacOS`, and is the answer
in the simulator as well as on a device; `#if ios_simulator` tells those two apart.

### `PeekableIter`

```sysl
struct PeekableIter[I, T]
    src: I
    peeked: Option[Option[T]]
```

`it.peekable()`. `peeked` is `Some` once `peek` has read ahead: `Some(Some(x))` holds the element
read, `Some(None)` that the source had ended.

### `Range`

```sysl
struct Range[T]
    lo: T
    hi: T
    inclusive: bool
```

A range with both ends written, as a value.

`0..<n` and `0..n` are a **form** first: in a `for` header, a slice index, a `match` pattern and a
quantifier the compiler reads the two bounds directly and there is no `Range` anywhere in what it
emits. A counted `for` is still a counter and a comparison, which is what keeps the most ordinary
loop in the language free of a struct, an `Option` a step, and a call.

What this type is for is every *other* position — a range bound to a name, passed to a function,
returned from one, or handed to something generic. A range is the one obvious cursor, and
`(0..<n).map(f)` needs a receiver to be a method on: it is `Iterate`'s lazy `map`, and a range is
a `Back`, so `(0..<n).rev()` walks it downwards.

**Only a fully-bounded range becomes one.** `..`, `lo..` and `..hi` mean something in a slice
index and nothing on their own — a value would have to say what an absent bound *is*, and the
answer differs by what it is indexing — so they stay index-only and are refused elsewhere by name.

### `Rendering`

```sysl
struct Rendering
    bytes: *u8
    len: usize
    cap: usize
    scratch: [64]u8
```

The buffer an `s"…"` renders into: a header -- the bytes, how many are used, how many fit -- and
64 bytes of scratch the bytes land in before they outgrow the frame. Its layout is the compiler's
runtime buffer (`writer_runtime.sysl`'s `buffer_lty`), and `put`, `put_char` and `finish` are that
buffer's own definitions, reached by `extern`: past the scratch the bytes move to the heap, capacity
doubles, and `finish` hands heap bytes over as the string's storage rather than copying them.
A zeroed header is a fresh buffer.

### `Result`

```sysl
enum Result[T, E]
    Ok(value: T)
    Err(error: E)
```

An answer that may have failed, carrying why. The error is a type parameter rather than a fixed
one so that a module can answer with an enum of its own failure cases and have them matched
exhaustively -- which is what the library's own conversions do (`from_utf8` answers with a
`Utf8Error`).

Like `Option` this is an ordinary generic enum; `?` reaches it through `Library.tryVariants`.

| Member | Signature | Description |
|---|---|---|
| `is_ok` | `is_ok(self) -> bool` | Whether this is an `Ok`. |
| `is_err` | `is_err(self) -> bool` | Whether this is an `Err`; the negation of `is_ok`. |
| `unwrap_or` | `unwrap_or(self, default: T) -> T` | The value of an `Ok`, or `default` on an `Err` (the error is dropped). |
| `unwrap` | `unwrap(self) -> T` | The success's value, or -- on an `Err` -- a panic that names the error and prints where it came from (`sysl.debug`'s error return trace) before the program exits with status 1. |
| `expect` | `expect(self, msg: string) -> T` | `unwrap` with the panic line saying `msg`, the error after it. |
| `unwrap_err` | `unwrap_err(self) -> E` | The error of an `Err`, or -- on an `Ok` -- a panic naming the line that called it. |
| `unwrap_or_else` | `unwrap_or_else(self, f: E -> T) -> T` | The failure computed rather than passed, for a default that costs something to make. |
| `map` | `map[U](self, f: T -> U) -> Result[U, E]` | The success transformed, the failure carried through. |
| `map_err` | `map_err[F](self, f: E -> F) -> Result[T, F]` | The failure transformed, the success carried through -- which is how one layer's error type becomes the next one's at a boundary the caller chose. |
| `and_then` | `and_then[U](self, f: T -> Result[U, E]) -> Result[U, E]` | The same as `map` for a function that may itself fail, which is what keeps the two from nesting: `map` of a `Result`-returning function is a `Result[Result[U, E], E]` and this is not. |
| `or_else` | `or_else[F](self, f: E -> Result[T, F]) -> Result[T, F]` | Another attempt where this one failed, with the failure in hand to decide by. |
| `ok` | `ok(self) -> Option[T]` | The success as an `Option`, dropping the failure -- the crossing back from the enum that carries a reason to the one that does not. |
| `err` | `err(self) -> Option[E]` | And the failure as an `Option`, dropping the success. |
| `expect_err` | `expect_err(self, msg: string) -> E` | The error of an `Err`, or -- on an `Ok` -- a panic whose message is `msg`. |

### `RevIter`

```sysl
struct RevIter[I]
    src: I
```

`it.rev()`: the walk from the back, which is itself a `Back` whose back is the front.

### `Rounding`

```sysl
enum Rounding
    HalfEven
    HalfUp
    Down
    Up
    Floor
    Ceiling
```

How a value that falls between two representable ones is settled.

**One vocabulary for every place the library or the language drops digits** -- a `Decimal`
division (`sysl.math.decimal.divide`) and a fixed-point conversion (`q15(x, Floor)`) read the same
six words. Each place takes the ones it can honour and says which where it is handed another.

It sits in the standard module, so a variant is written bare wherever the position says it is a
`Rounding`: `q15(x, Floor)` needs no import.

`HalfEven` is what money code should use: rounding halves consistently up biases a long run of
sums upward, and rounding them to the nearest even value does not. It is what IEEE 754 does with
binary floating point and what accountants call banker's rounding.

### `SInterpolator`

```sysl
struct SInterpolator
end SInterpolator
```

The prefix `s`: the string the pieces make, each hole rendered as `println` renders it.

### `SkipIter`

```sysl
struct SkipIter[I]
    src: I
    left: usize
```

`it.skip(n)`; `left` is how many are still to be passed over before the first answer.

### `SkipWhileIter`

```sysl
struct SkipWhileIter[I, P]
    src: I
    p: P
    started: bool
```

`it.skip_while(p)`; `started` once `p` has refused one.

### `SliceIter`

```sysl
struct SliceIter[T]
    private items: []const T
    private at: usize
    private stop: usize
```

A cursor over a slice: what is left is `items[at..<stop]`, `next` taking from `at` and `next_back`
from just below `stop`. It holds the view, and the view keeps its storage alive.

**The view is never cut as the walk goes**: a step moves an index, where shortening the view would
store a new view -- and a view carries its owner, so every step would be a share taken and one
given back. Two indices are what keeps a chain over a slice a loop of loads.

### `Stderr`

```sysl
struct Stderr
end Stderr
```

Standard error as a `Writer`, so a value renders itself onto the diagnostic stream through the
same `Display` it uses for standard output. It carries no state for the reason `Stdout` does not.

### `Stdout`

```sysl
struct Stdout
end Stdout
```

Standard output as a `Writer`, which is what a value writes itself into when it renders through
its own `Display` rather than through one of the `print*` functions above.

It is an ordinary sink written in ordinary sysl, and it is worth saying why that is possible at
all: a destination fixed at compile time keeps no state, so the type has no fields -- and a struct
may have none. Everything the compiler used to supply here by hand is now three declarations a
reader can check, and the sink they end in is still `putbytes`, so a freestanding target replaces
the same one function it always did.

### `StepByIter`

```sysl
struct StepByIter[I]
    src: I
    step: usize
    first: bool
```

`it.step_by(n)`; `first` until the first element has been answered.

### `SymmetricDifferenceIter`

```sysl
struct SymmetricDifferenceIter[I, J, T]
    a: PeekableIter[I, T]
    b: PeekableIter[J, T]
```

`a.symmetric_difference(b)`: the values in one but not the other, in order.

### `TakeIter`

```sysl
struct TakeIter[I]
    src: I
    left: usize
```

`it.take(n)`; `left` is how many it may still answer.

### `TakeWhileIter`

```sysl
struct TakeWhileIter[I, P]
    src: I
    p: P
    done: bool
```

`it.take_while(p)`; `done` once `p` has refused one.

### `TlbiOp`

```sysl
enum TlbiOp
    vmalle1
    vmalle1is
    vae1
    vae1is
    vale1
    vale1is
    aside1
    aside1is
    vaae1
    vaae1is
    vaale1
    vaale1is
```

The TLB invalidations of `tlbi`: all of stage 1 (`vmalle1`), by address (`vae1`), by ASID
(`aside1`), by address in every ASID (`vaae1`); `l` for the last level only, and a trailing `is`
for every core of the inner shareable domain. The two `vmalle1` operations take no operand.

### `UnionIter`

```sysl
struct UnionIter[I, J, T]
    a: PeekableIter[I, T]
    b: PeekableIter[J, T]
```

`a.union(b)`: every value of either, in order; a value in both once per pair, the left's.

### `ZipIter`

```sysl
struct ZipIter[I, J]
    a: I
    b: J
```

`a.zip(b)`. The left side is asked first, so where it has ended the right is not asked at all.

## Traits

### `Add`

```sysl
trait Add[Rhs = Self, Out = Self]
    add(self, rhs: Rhs) -> Out
```

| Member | Signature | Description |
|---|---|---|
| `add` | `add(self, rhs: Rhs) -> Out` |  |

### `AnyBits`

```sysl
trait AnyBits
```

A type every bit pattern of whose storage is a value of it, so storage nobody wrote still holds
one -- an unspecified value, never an invalid one.

**The membership is the compiler's**, and nothing implements it: a type is one where every part of
it is an integer of whole bytes, a float, a fixed-point number of whole bytes, a raw pointer `*T`,
or an array or a struct of members. A `bool`, an enum, a `char`, a subtype with a range, and
anything the program counts or reads an address through -- `&T`, a string, a slice, a function
pointer -- are out, each having bit patterns that are not a value.

It is what `sysl.buf`'s `set_len` asks of a buffer's element type (`library/core.md § AnyBits`).

### `Back`

```sysl
trait Back: Iterate
    next_back(*self) -> Option[Self::Item]
    rev(self) -> RevIter[Self]
    rfind(self, p: Self::Item -> bool) -> Option[Self::Item]
    rfold[A](self, init: A, f: (A, Self::Item) -> A) -> A
    rposition(self, p: Self::Item -> bool) -> Option[usize]
```

A cursor that can also be walked from the **back**: slices, `Range`, and the `Deque`, `Ring` and
`Buf` cursors. `next` and `next_back` take from the two ends of what is left, and the walk ends when
they meet.

| Member | Signature | Description |
|---|---|---|
| `next_back` | `next_back(*self) -> Option[Self::Item]` |  |
| `rev` | `rev(self) -> RevIter[Self]` | The walk backwards. |
| `rfind` | `rfind(self, p: Self::Item -> bool) -> Option[Self::Item]` | The last element satisfying `p`. |
| `rfold` | `rfold[A](self, init: A, f: (A, Self::Item) -> A) -> A` | `fold` from the back. |
| `rposition` | `rposition(self, p: Self::Item -> bool) -> Option[usize]` | The index, **from the front**, of the last element satisfying `p`. |

### `BitAnd`

```sysl
trait BitAnd[Rhs = Self, Out = Self]
    bitand(self, rhs: Rhs) -> Out
```

| Member | Signature | Description |
|---|---|---|
| `bitand` | `bitand(self, rhs: Rhs) -> Out` |  |

### `BitOr`

```sysl
trait BitOr[Rhs = Self, Out = Self]
    bitor(self, rhs: Rhs) -> Out
```

| Member | Signature | Description |
|---|---|---|
| `bitor` | `bitor(self, rhs: Rhs) -> Out` |  |

### `BitXor`

```sysl
trait BitXor[Rhs = Self, Out = Self]
    bitxor(self, rhs: Rhs) -> Out
```

| Member | Signature | Description |
|---|---|---|
| `bitxor` | `bitxor(self, rhs: Rhs) -> Out` |  |

### `Building`

```sysl
trait Building
    type Output
    literal(*self, text: string)
    hole[T](*self, x: T)
    finish(*self) -> Self::Output
```

What an interpolation feeds, piece by piece: each literal piece, escape sequences decoded, and
each hole's value, in the order written; then `finish` once for the answer. A hole may hold a value
of any type, so a builder that takes only some refuses the rest with `compile_error` in `hole`,
which the compiler reports at the hole.

| Member | Signature | Description |
|---|---|---|
| `literal` | `literal(*self, text: string)` |  |
| `hole` | `hole[T](*self, x: T)` |  |
| `finish` | `finish(*self) -> Self::Output` |  |

### `Carrying`

```sysl
trait Carrying
    add_carry(self, rhs: Self, carry: bool) -> (Self, bool)
    sub_borrow(self, rhs: Self, borrow: bool) -> (Self, bool)
```

One limb of a multi-word sum or difference: the value and the carry or borrow out, with a carry or
borrow in.

`x.add_carry(y, c)` is `x + y + c` as `(low bits, carried)`, where `c` and `carried` are `bool`s:
`255u8.add_carry(0, true)` is `(0, true)`. `x.sub_borrow(y, c)` is `x - y - c` the same way, with
`borrowed` where `carried` is: `0u8.sub_borrow(0, true)` is `(255, true)`. Chained from the lowest
word up, the carry out of each is the carry in of the next, which is how a number wider than the
machine's word is added.

**The membership is every unsigned integer type at every width** -- `u12` and `u128` as surely as
`u64` -- and it is the compiler's, for the reason `Checked`'s is. A signed type is not a member: the
carry out of a word is meaningful only where the word is a magnitude, and a signed word's overflow
is `Checked`'s question.

**Each is two `with.overflow` calls and an `or`**, not comparisons: the operands' own, then the carry
in's, so that the back end can see an add-with-carry instruction.

| Member | Signature | Description |
|---|---|---|
| `add_carry` | `add_carry(self, rhs: Self, carry: bool) -> (Self, bool)` | `self + rhs + carry`, as the low bits and whether the sum carried out of the type. |
| `sub_borrow` | `sub_borrow(self, rhs: Self, borrow: bool) -> (Self, bool)` | `self - rhs - borrow`, as the low bits and whether the difference borrowed from beyond the type's lowest value. |

### `Checked`

```sysl
trait Checked
    checked_add(self, rhs: Self) -> Option[Self]
    checked_sub(self, rhs: Self) -> Option[Self]
    checked_mul(self, rhs: Self) -> Option[Self]
    checked_div(self, rhs: Self) -> Option[Self]
    checked_rem(self, rhs: Self) -> Option[Self]
    checked_neg(self) -> Option[Self]
```

Integer arithmetic that answers `None` where the plain operator would have wrapped or trapped.

`a + b` wraps at the declared width, which is what the machine does and what a program that has
proved its values fit wants. A program that cannot prove it -- a parser reading a count off the
wire, a total over input it did not write -- asks a different question: *did that fit?* These are
that question, and the answer is the result or nothing: `250u8.checked_add(5)` is `Some(255)`,
and `250u8.checked_add(6)` is `None`.

**The membership is every integer type, signed and unsigned, at every width** -- `u12` and `i128`
as surely as `int` -- and it is the compiler's, for the reason `sysl.math`'s `Bits` is: the integers
are an open family, so there is no finite list of widths to write an `impl` for. A body bounded by
`[T: Checked]` is written once and reaches every width.

**Each one is the machine's own test, not arithmetic after the fact.** A sum, a difference and a
product are LLVM's `with.overflow` intrinsics, which on most machines are the instruction and the
flag it already set; a quotient and a remainder are one comparison of the divisor before the divide.

**A ranged or derived integer type is not a member.** Its overflow is its range's, which a width's
test does not see -- a sum that fits `int` can still leave `int within 0..100` -- so the member it
would get answers a question the type does not ask. Convert to the base first.

**There is no `checked_shl` or `checked_shr`.** A shift by the width or more is defined in sysl
(`reference/expressions.md § Shifting by the width or more`): it gives zero, or the sign, and never
an answer that needs refusing. **Nor are there wrapping or saturating members**: those are the
operators `+%` and `+|`, which say the same thing in the expression itself.

| Member | Signature | Description |
|---|---|---|
| `checked_add` | `checked_add(self, rhs: Self) -> Option[Self]` | `self + rhs`, or `None` where the sum does not fit the type. |
| `checked_sub` | `checked_sub(self, rhs: Self) -> Option[Self]` | `self - rhs`, or `None` where the difference does not fit -- for an unsigned type, wherever `rhs` is the larger. |
| `checked_mul` | `checked_mul(self, rhs: Self) -> Option[Self]` | `self * rhs`, or `None` where the product does not fit. |
| `checked_div` | `checked_div(self, rhs: Self) -> Option[Self]` | `self / rhs`, or `None` where `rhs` is zero -- and, for a signed type, at the one quotient that does not fit: the most negative value over `-1`. |
| `checked_rem` | `checked_rem(self, rhs: Self) -> Option[Self]` | `self % rhs`, or `None` exactly where `checked_div` is: a zero divisor, or the most negative value over `-1`, whose remainder is zero but whose divide is the one a machine traps on. |
| `checked_neg` | `checked_neg(self) -> Option[Self]` | `-self`, or `None` where the negation does not fit: the most negative value of a signed type, and every value of an unsigned type but zero. |

### `Debug`

```sysl
trait Debug
    debug(self, out: *Writer, fmt: FormatSpec)
    debug_string(self) -> string
```

How a value is shown to the person debugging it: its structure, with nothing hidden.

**Every type has one, and none has to be written.** The compiler supplies a `Debug` for every
struct and enum that does not write its own -- `Point(x: 1, y: 2)`, `Shape.Circle(r: 3.0)`,
`Color.Red` -- each field shown through its own `Debug`, so a string inside a structure is quoted
and escaped where a top-level one prints raw. The blocks below are the library's half: the scalars,
and every shape the library builds out of parts.

**An `impl Debug` of a program's own replaces the supplied one**, to hide a field or abbreviate a
large buffer, and a structure holding the type shows it through that block.

`println` and an interpolation hole reach `Display` where a value has one and this where it does not,
which is what makes every value printable; `f"${x}%?"` and `x.debug_string()` always reach this.
The shape is `Display`'s -- a sink and the field the whole value occupies -- so a debug rendering
allocates nothing either.

| Member | Signature | Description |
|---|---|---|
| `debug` | `debug(self, out: *Writer, fmt: FormatSpec)` |  |
| `debug_string` | `debug_string(self) -> string` | The string `debug` writes, with no width: what `f"${x}%?"` and `debug(x)` make of the value, in one allocation. |

### `Display`

```sysl
trait Display
    display(self, out: *Writer, fmt: FormatSpec)
    to_string(self) -> string
```

How a value renders itself.

A `Display` writes its value's text into a sink rather than returning a fresh `string`, so
rendering costs no allocation and a `no alloc` module can still log. The sink is a `*Writer`,
which is the trait object of `02` -- and which this file does not declare: a module's members are
one set however many files they came from, so `Writer` is reached here with nothing to import.

| Member | Signature | Description |
|---|---|---|
| `display` | `display(self, out: *Writer, fmt: FormatSpec)` |  |
| `to_string` | `to_string(self) -> string` | The string `display` writes, with no width: what `s"${x}"` makes of the value, in one allocation. |

### `Div`

```sysl
trait Div[Rhs = Self, Out = Self]
    div(self, rhs: Rhs) -> Out
```

| Member | Signature | Description |
|---|---|---|
| `div` | `div(self, rhs: Rhs) -> Out` |  |

### `Drop`

```sysl
trait Drop
    drop(*self)
```

What a type does when the last reference to one of its values goes (`reference/memory.md § A
destructor`).

**It is for a resource the language does not manage.** ARC returns the storage and releases
whatever the value holds; what it cannot do is close a descriptor, unmap a region, or hand a
handle back to the C library that made it -- those are the far end of a `*T` or an integer, and
nothing about them says they are owned. A `Drop` is where that is said, once, next to the type.

**`defer` is the other way to say it and neither replaces the other.** `defer close(f)` covers
every site a program can *name*; a value can also die where there is no site to write one -- a
`File` inside a `[]File` that goes out of scope, a resource inside a struct inside a container.
Those are the cases this exists for, and they are why the two are not redundant. Where both would
work, prefer the destructor: it is written once, and a caller cannot forget it.

**It runs when a box's strong count reaches zero, and that is the whole of the rule.**

- It runs *before* the value's own references are released, so `self` is intact and a field may
be read to close what it names.
- It runs for a value held behind `&T`. A value that never reached the heap has no single point
of death -- it is copied, and a copy is not a second resource -- so the destructor is not
called for one. `reference/memory.md § A destructor` states the whole limit.
- It **does not** run for a value in a reference cycle, which never reaches zero. Its storage is
not returned either; that is the cost of counting rather than collecting, and `weak T` is what
breaks a cycle.
- It **does not** run for a value in module storage at the end of the program. Storage that
lasts the whole run is never let go of (`reference/modules.md § static`), and a process
exiting is what returns what it held.

**It answers nothing, and cannot fail.** It runs at an arbitrary point in a teardown with no
caller to receive an error and no `?` to carry one out. A close whose failure the program cares
about is called explicitly, where there is somewhere to report it; the destructor is the backstop
for the paths that did not.

**An implementation writes `drop(self)` or `drop(*self)`.** `(self)` is handed a copy of the
value, which is all a destructor that reads a field needs. `(*self)` is handed the address of the
object's own storage -- the address every `(*self)` method saw while it lived -- for the destructor
that gives C back a pointer it registered, or wipes the storage itself.

| Member | Signature | Description |
|---|---|---|
| `drop` | `drop(*self)` |  |

### `EmbeddedFiles`

```sysl
trait EmbeddedFiles
    find(self, path: string) -> Option[[]const u8]
```

Looking a file up by its path in what `embed_dir` listed.

| Member | Signature | Description |
|---|---|---|
| `find` | `find(self, path: string) -> Option[[]const u8]` | The bytes of the file whose `path` is exactly `path`, or `None` when no entry has it. |

### `Eq`

```sysl
trait Eq
    eq(self, rhs: Self) -> bool
```

| Member | Signature | Description |
|---|---|---|
| `eq` | `eq(self, rhs: Self) -> bool` |  |

### `Fallible`

```sysl
trait Fallible
    failed(*self) -> bool
```

Whether a stream has gone wrong, which is the one thing reading and writing were always going to
have to agree about.

It is a trait of its own, required by both `Writer` and `Reader`, because of what a type that is
**both** runs into otherwise. Two traits may each declare a member of one name for one type, and
a call says which by naming the trait (`reference/traits.md § Reaching a member through its
trait`) -- but `failed` takes no arguments, and a program that reads and writes a file has both
traits in scope by definition, so nothing about the call could say which was meant and it is
refused where it is written. The two halves of the byte surface were built a module apart and
each grew a `failed` of its own; an open file is the first thing that had to be both, and one
required trait is what makes the question go away rather than move. A diamond needs no rule of
its own: the walk takes each trait the first time it reaches it, so a reader that is also a
writer carries these members once.

The default is `false`, which is the library's own use of the mechanism `02` calls for: most
streams cannot fail, and one that cannot should not have to write down that it cannot.

**It latches rather than returning**, and that is the shape everything above it is built on: an
implementation stays straight-line, `println(x)` stays a statement, and a caller asks once after a
run of operations rather than after each. Whether a stream *ended* is a separate question from
whether it ended badly, which is why reading answers the first with an empty result and leaves
this to answer the second.

| Member | Signature | Description |
|---|---|---|
| `failed` | `failed(*self) -> bool` |  |

### `FixedPoint`

```sysl
trait FixedPoint
    decimal(self) -> []const u8
```

Every fixed-point format -- `q15`, `i32q16`, `u64q8`, a subtype over one -- and nothing else, a
family that is **closed** for the reason `Integer` is: it is open in both the width and the
fraction, so the blocks below are written once over the family.

Its one member is the compiler's own renderer, the one `println` reaches: `x.decimal()` is the
shortest decimal that reads back as the same value, never in exponent form, as a view of
characters written into a buffer in the **caller's own frame**. Nothing is allocated, so
rendering one works under `@no_alloc`. The view is for the statement that asks for it: it is
not kept past the frame that made it.

| Member | Signature | Description |
|---|---|---|
| `decimal` | `decimal(self) -> []const u8` |  |

### `FloatBits`

```sysl
trait FloatBits
    type Word
    bits(self) -> Self::Word
    from_bits(b: Self::Word) -> Self
```

A float's IEEE 754 encoding, as the unsigned integer of the same width.

**This is a reinterpretation, not a conversion.** `u64(1.0)` is `1`, the value carried across;
`1.0.bits()` is `0x3ff0000000000000`, the sign, exponent and fraction exactly as the machine lays
them out. Nothing is rounded and nothing is refused in either direction: every pattern is some
float, and every float -- a negative zero, an infinity, a NaN with whatever payload it carries --
comes back from `from_bits` as the same bits it went out as.

**The associated type is why this is a trait.** Each width answers with the integer of its own
width -- `u64` for `real`, `u32` for `f32`, `u16` for the two half widths -- so a body generic over
the trait can take a value apart and put it back together without knowing which width it holds.

It is in the standard module rather than beside `Float`, because the code that wants it is the
code below the mathematics: a decimal printer, a hash of a float, a `nextafter` written on the
encoding because a freestanding target has no libm to ask.

| Member | Signature | Description |
|---|---|---|
| `bits` | `bits(self) -> Self::Word` | The encoding of `self`, sign bit highest. |
| `from_bits` | `from_bits(b: Self::Word) -> Self` | The float whose encoding is `b`. |

### `Fn0`

```sysl
trait Fn0[R]
    call(*self) -> R
```

What a value that can be called looks like, one trait per arity.

There is one per arity rather than one variadic trait because a call's argument types are part of
what it promises, and there is no way to write that variadically. `call` takes `*self` so that a
closure may carry mutable state -- a counter that answers differently each time is a thing worth
being able to write.

There is one at **every** arity. These five are written out; the compiler supplies `Fn5`, `Fn6`, …
the first time a program asks for one, as `Fn1` widened -- `trait FnN[A0, …, A(N-1), R]` declaring
`call(*self, a0: A0, …) -> R` -- in this module beside them, so no callable is too wide to call.

| Member | Signature | Description |
|---|---|---|
| `call` | `call(*self) -> R` |  |

### `Fn1`

```sysl
trait Fn1[A, R]
    call(*self, a: A) -> R
```

| Member | Signature | Description |
|---|---|---|
| `call` | `call(*self, a: A) -> R` |  |

### `Fn2`

```sysl
trait Fn2[A, B, R]
    call(*self, a: A, b: B) -> R
```

| Member | Signature | Description |
|---|---|---|
| `call` | `call(*self, a: A, b: B) -> R` |  |

### `Fn3`

```sysl
trait Fn3[A, B, C, R]
    call(*self, a: A, b: B, c: C) -> R
```

| Member | Signature | Description |
|---|---|---|
| `call` | `call(*self, a: A, b: B, c: C) -> R` |  |

### `Fn4`

```sysl
trait Fn4[A, B, C, D, R]
    call(*self, a: A, b: B, c: C, d: D) -> R
```

| Member | Signature | Description |
|---|---|---|
| `call` | `call(*self, a: A, b: B, c: C, d: D) -> R` |  |

### `From`

```sysl
trait From[T]
    from(value: T) -> Self
```

A value of one type built from a value of another, without either type being changed to know
about the other (`reference/errors.md § A ? converts through From`).

**It is what `?` converts through.** A function returning `Result[T, Fault]` may write `?` on a
call returning `Result[U, Io]` exactly when `Fault` implements `From[Io]`, so the two layers of
error type are joined once, in the block that says how, rather than at every call that crosses
between them. Nothing else in the language reads it; a program may implement and call it for its
own conversions like any other trait.

**The parameter is the SOURCE and `Self` is the destination**, which is the direction that lets a
type accept conversions from types it does not own: `impl From[Io] for Fault` is written where
`Fault` is, and `Io` need never have heard of it. Written the other way round the block would
have to live with the source, and the orphan rule would put every conversion in whichever module
lost the argument.

A type may implement it several times over — `From[int]` and `From[real]` for one type are two
blocks — and a call says which it means by the argument it wrote.

| Member | Signature | Description |
|---|---|---|
| `from` | `from(value: T) -> Self` |  |

### `FromIter`

```sysl
trait FromIter[E]
    from_iter[I: Iterate[Item = E]](it: I) -> Self
```

What `collect` builds: a collection made from a walk of its elements.

| Member | Signature | Description |
|---|---|---|
| `from_iter` | `from_iter[I: Iterate[Item = E]](it: I) -> Self` |  |

### `FromRepr`

```sysl
trait FromRepr: SimpleEnum
    try[I: Integer](n: I) -> Option[Self]
```

A simple enum read back from an integer, answering `None` where the integer is none of its
discriminants.

| Member | Signature | Description |
|---|---|---|
| `try` | `try[I: Integer](n: I) -> Option[Self]` |  |

### `Hash`

```sysl
trait Hash
    hash(self) -> u64
```

What a value mixes down to when something needs to key on it (`library/core.md § Hashing`).

A `u64` rather than a `usize`, so a hash means the same thing on every target and a table moved
between two of them does not resize because the word did.

**A `Hash` owes distinct values for distinct keys, and nothing about which bits differ**: `Map`
mixes whatever it is given before indexing (a fold and Fibonacci hashing's multiply), so a field
returned as it is (`u64(self.id)`) spreads over a table as well as a mixed one. Two keys that are
not `==` but hash alike share a probe run; that, not the shape of the bits, is the cost to avoid.

| Member | Signature | Description |
|---|---|---|
| `hash` | `hash(self) -> u64` |  |

### `Index`

```sysl
trait Index[I, E]
    index(self, i: I) -> E
```

What a subscript means on a type that has no elements of its own.

A built-in array or slice is indexed by walking to an address, and that is the compiler's; these
two are what `b[i]` means when the receiver is a type someone wrote. The difference is not
cosmetic -- reading through `Index` is a **call**, so it yields a value rather than a place, which
is why `b[i] += 1` is refused rather than quietly evaluating the receiver and the index twice.

Reading and writing are separate traits because a type may offer one without the other: a view
that computes its elements has an `Index` and no `IndexSet` to give.

| Member | Signature | Description |
|---|---|---|
| `index` | `index(self, i: I) -> E` |  |

### `IndexPlace`

```sysl
trait IndexPlace[I, E]
    index_place(*self, i: I) -> *E
    index_place_unchecked(*self, i: I) -> *E
    index_place_mut(*self, i: I) -> *E
    index_view(*self, i: I) -> []E
    index_view_unchecked(*self, i: I) -> []E
```

What makes a subscript on a type someone wrote a **place**, as an array's element is.

`index_place` answers the address of the element, checked against the bounds, and `b[i]` means
`*b.index_place(i)` -- so `b[i].f` reads one field without copying the element, `b[i].f = v` and
`b[i] += 1` write the element where it lives, and `ref e = b[i]` names it. A type that has this
is indexed through it rather than through `Index` and `IndexSet`, which it may still implement for
code generic over them.

The trait takes `*self`, so a container whose elements are its own bytes answers an address in
the container rather than in a copy of it; a handle whose elements live behind it -- a `Buf` --
takes `self`, which an implementation may. The address is good until the storage moves, and a
member that can move it is marked `@relocates`, which is what keeps a live `ref` to an element
from seeing the call.

| Member | Signature | Description |
|---|---|---|
| `index_place` | `index_place(*self, i: I) -> *E` |  |
| `index_place_unchecked` | `index_place_unchecked(*self, i: I) -> *E` | What `b[i]` reads through inside an `@unchecked` block: the same address, with the bounds test left out where the container knows how to leave it out (`reference/arrays.md § Unchecked access`). |
| `index_place_mut` | `index_place_mut(*self, i: I) -> *E` | What `b[i]` goes through where the program **writes** through it -- the target of an assignment or a compound assignment, the operand of `&` or `++`, the place a `ref` names, the receiver of a `*self` method called on the element -- where `index_place` is what a read goes through. |
| `index_view` | `index_view(*self, i: I) -> []E` | The element as a view of one, **carrying the owner of the storage it lives in** -- what a view of part of the element (`c[i][..]`, `c[i].cells[1..]`) is taken through, so that the view keeps that storage alive past a growth or a drop of the container, as a view of part of a `Buf`'s element does. |
| `index_view_unchecked` | `index_view_unchecked(*self, i: I) -> []E` | `index_view` inside an `@unchecked` block, as `index_place_unchecked` is `index_place` there. |

### `IndexSet`

```sysl
trait IndexSet[I, E]
    index_set(*self, i: I, v: E)
```

The write half of indexing: `index_set` stores `v` at `i`, which is what `b[i] = v` means for a
type that has this trait. A type may have `Index` without it, as a view that computes its
elements does.

| Member | Signature | Description |
|---|---|---|
| `index_set` | `index_set(*self, i: I, v: E)` | Storing `v` is the method's whole job, so every implementation may keep it: an element that carries an address -- a `Buf[*Node]`'s -- is stored as a `Buf`'s own `push` stores it, and the caller is held to handing over only what may outlive the call. |

### `Integer`

```sysl
trait Integer: Add + Div + Rem + Ord + Eq + Sub + Mul
```

The integers, which are the family that is **open**: `i5` and `u24` are types a program may
name, so there is no finite list of widths to write the blocks above for.

What stands in for the list is one block written over the whole family at once, and `Integer` is
what names the family. It declares no member of its own -- a type is one of the integers or it is
not, which is the compiler's answer and not something a program can join -- so what it carries is
the operators the block below needs, exactly as `sysl.math`'s `Float` carries the ones its two
widths share.
**`Mul` joined this list for rendering**, which is the one member here that is not about taking a
number apart. Chunked decimal conversion multiplies in two places -- computing the chunk divisor,
and recovering a remainder as `rest - q * chunk` -- and every integer type has `Mul` at every
width, so nothing is excluded by asking for it and the compiler supplies the membership either
way.
**`Add` joined it for walking a range**, on the same terms: `Range`'s `Iterate` steps its cursor
in the type's base, `T::Base`, which a body knows only as an `Integer`, and every integer, every
subtype and every `new` type adds.

### `Interpolator`

```sysl
trait Interpolator
    type Builder: Building
    start(self, literal_bytes: usize, holes: usize) -> Self::Builder
    whole(self, text: string) -> Self::Builder::Output
```

What the prefix of an interpolated literal names: `id"a${x}b"` evaluates `id`, then every hole in
the order written, then hands the pieces to the builder `id.start` makes, and answers what its
`finish` answers.

`start` is told the literal's byte count and its number of holes, both constants, so a builder can
size its storage once. A literal with no holes goes to `whole` instead, which by default is a
builder fed the one piece; a prefix whose answer can be the literal itself (`s"abc"`) says so by
overriding it, and the literal stays the immortal constant it was written as.

| Member | Signature | Description |
|---|---|---|
| `start` | `start(self, literal_bytes: usize, holes: usize) -> Self::Builder` |  |
| `whole` | `whole(self, text: string) -> Self::Builder::Output` |  |

### `Iterable`

```sysl
trait Iterable[E]
    iter(self) -> SliceIter[E]
```

Where a lazy chain over contiguous storage starts: `xs.iter()` on a slice or a `Buf`, and
`arr[..].iter()` on an array.

**It is not `walk()`, and a slice is not itself an `Iterate`.** A `for` walks a slice, an array and
a `Buf` by address, and a `Buf`'s `walk` answers its view so the loop stays an index: a method that
answers an element found by such a loop is then known to answer a place of its receiver, and is
called without a count (`reference/memory.md § A method's answer borrowed from its receiver`).
Through a cursor the element would come out of `next` and the borrow would no longer be followed.
So `walk` stays what a `for` uses, and `iter` is the cursor a chain starts from.

**An array has no `iter` of its own**: a member taking the array by value cannot answer a view of
its copy, and one taking `*self` cannot be called on a `val`. `arr[..]` is the view, and its `iter`
is the chain head.

| Member | Signature | Description |
|---|---|---|
| `iter` | `iter(self) -> SliceIter[E]` |  |

### `Iterate`

```sysl
trait Iterate
    type Item
    next(*self) -> Option[Self::Item]
    size_hint(self) -> (usize, Option[usize])
    map[U, F: Fn1[Self::Item, U]](self, f: F) -> MapIter[Self, F, U]
    filter[P: Fn1[Self::Item, bool]](self, p: P) -> FilterIter[Self, P]
    filter_map[U, F: Fn1[Self::Item, Option[U]]](self, f: F) -> FilterMapIter[Self, F, U]
    take(self, n: usize) -> TakeIter[Self]
    skip(self, n: usize) -> SkipIter[Self]
    take_while[P: Fn1[Self::Item, bool]](self, p: P) -> TakeWhileIter[Self, P]
    skip_while[P: Fn1[Self::Item, bool]](self, p: P) -> SkipWhileIter[Self, P]
    step_by(self, n: usize) -> StepByIter[Self]
    enumerate(self) -> EnumerateIter[Self]
    zip[J: Iterate](self, other: J) -> ZipIter[Self, J]
    chain[J: Iterate[Item = Self::Item]](self, other: J) -> ChainIter[Self, J]
    flat_map[J: Iterate, F: Fn1[Self::Item, J]](self, f: F) -> FlatMapIter[Self, F, J]
    flatten(self) -> FlattenIter[Self, Self::Item]
    peekable(self) -> PeekableIter[Self, Self::Item]
    inspect[F: Fn1[Self::Item, unit]](self, f: F) -> InspectIter[Self, F]
    dedup(self) -> DedupIter[Self, Self::Item]
    merge[J: Iterate[Item = Self::Item]](self, other: J) -> MergeIter[Self, J, Self::Item]
    union[J: Iterate[Item = Self::Item]](self, other: J) -> UnionIter[Self, J, Self::Item]
    intersection[J: Iterate[Item = Self::Item]](self, other: J) -> IntersectionIter[Self, J, Self::Item]
    difference[J: Iterate[Item = Self::Item]](self, other: J) -> DifferenceIter[Self, J, Self::Item]
    symmetric_difference[J: Iterate[Item = Self::Item]](self, other: J) -> SymmetricDifferenceIter[Self, J, Self::Item]
    fold[A](self, init: A, f: (A, Self::Item) -> A) -> A
    each(self, f: Self::Item -> unit)
    count(self) -> usize
    count_where(self, p: Self::Item -> bool) -> usize
    any(self, p: Self::Item -> bool) -> bool
    all(self, p: Self::Item -> bool) -> bool
    find(self, p: Self::Item -> bool) -> Option[Self::Item]
    position(self, p: Self::Item -> bool) -> Option[usize]
    last(self) -> Option[Self::Item]
    nth(self, n: usize) -> Option[Self::Item]
    min(self) -> Option[Self::Item]
    max(self) -> Option[Self::Item]
    min_by(self, lt: (Self::Item, Self::Item) -> bool) -> Option[Self::Item]
    max_by(self, lt: (Self::Item, Self::Item) -> bool) -> Option[Self::Item]
    min_by_key[K: Ord](self, key: Self::Item -> K) -> Option[Self::Item]
    max_by_key[K: Ord](self, key: Self::Item -> K) -> Option[Self::Item]
    sum(self) -> Self::Item
    product(self) -> Self::Item
    is_sorted(self) -> bool
    is_sorted_by(self, lt: (Self::Item, Self::Item) -> bool) -> bool
    eq_iter[J: Iterate[Item = Self::Item]](self, other: J) -> bool
    is_subset[J: Iterate[Item = Self::Item]](self, other: J) -> bool
    collect[C: FromIter[Self::Item]](self) -> C
```

What a `for` walks, when what it walks is not a range, an array or a slice.

The cursor is advanced through `*self`, so a loop iterates a *copy* of whatever it was given --
which is why a cursor that means to report something after the walk (a reader's failure latch)
has to borrow what it reports on rather than own it.

`next` answers with an `Option`, so ending and yielding are one question with one answer, and
there is no separate `has_next` for the two to disagree about.

The element is an **associated** type rather than a parameter, because a cursor walks one kind of
thing and the choice is the cursor's. That is what lets a signature be generic over what it walks
-- `count_all[I: Iterate](it: I)` names no element and needs none, where `Iterate[E]` would have
asked for an `E` nothing in the call could say. An object still says which: `*Iterate[string]`.

**Everything else here is provided, and LAZY.** An adapter (`map`, `filter`, `take`, …) answers a
named cursor struct holding its source **by value** and does nothing until something calls `next`
on it; a consumer (`fold`, `count`, `sum`, `collect`, …) is what calls it. The structs are public
(`MapIter`, `FilterIter`, …) so a function can return a chain. A callable is taken as a written
type parameter (`F: Fn1[Self::Item, U]`) or a bare arrow, so it is monomorphized and never boxed,
and a chain built and drained in one frame compiles to the loop a hand would write: no call, no
allocation and no adapter struct in memory at `-O2`.

A consumer takes the cursor **by value**, so it drains a copy: a cursor handed to `count` is still
where it was afterwards, as a `for` leaves it.

| Member | Signature | Description |
|---|---|---|
| `next` | `next(*self) -> Option[Self::Item]` |  |
| `size_hint` | `size_hint(self) -> (usize, Option[usize])` | How many elements are left, as a lower bound and an upper bound where one is known. |
| `map` | `map[U, F: Fn1[Self::Item, U]](self, f: F) -> MapIter[Self, F, U]` | Every element, transformed by `f` when it is reached. |
| `filter` | `filter[P: Fn1[Self::Item, bool]](self, p: P) -> FilterIter[Self, P]` | The elements `p` accepts. |
| `filter_map` | `filter_map[U, F: Fn1[Self::Item, Option[U]]](self, f: F) -> FilterMapIter[Self, F, U]` | The `Some` payloads of `f`'s answers: a `filter` and a `map` in one step. |
| `take` | `take(self, n: usize) -> TakeIter[Self]` | The first `n` elements, or all of them where there are fewer. |
| `skip` | `skip(self, n: usize) -> SkipIter[Self]` | Every element after the first `n`; nothing where there are no more than `n`. |
| `take_while` | `take_while[P: Fn1[Self::Item, bool]](self, p: P) -> TakeWhileIter[Self, P]` | The elements before the first one `p` refuses. |
| `skip_while` | `skip_while[P: Fn1[Self::Item, bool]](self, p: P) -> SkipWhileIter[Self, P]` | Every element from the first one `p` refuses on. |
| `step_by` | `step_by(self, n: usize) -> StepByIter[Self]` | The first element, then every `n`-th after it. |
| `enumerate` | `enumerate(self) -> EnumerateIter[Self]` | Every element with its index from the start of this walk: `(0, a)`, `(1, b)`, … |
| `zip` | `zip[J: Iterate](self, other: J) -> ZipIter[Self, J]` | Pairs of one element from each side, ending when **either** side ends. |
| `chain` | `chain[J: Iterate[Item = Self::Item]](self, other: J) -> ChainIter[Self, J]` | This walk, then `other`'s. |
| `flat_map` | `flat_map[J: Iterate, F: Fn1[Self::Item, J]](self, f: F) -> FlatMapIter[Self, F, J]` | Every element turned into a cursor by `f`, and those cursors walked end to end. |
| `flatten` | `flatten(self) -> FlattenIter[Self, Self::Item]` | A walk of cursors, walked end to end. |
| `peekable` | `peekable(self) -> PeekableIter[Self, Self::Item]` | This walk with a `peek` that reads the next element without passing it. |
| `inspect` | `inspect[F: Fn1[Self::Item, unit]](self, f: F) -> InspectIter[Self, F]` | Every element unchanged, each handed to `f` first when it is reached. |
| `dedup` | `dedup(self) -> DedupIter[Self, Self::Item]` | Each run of equal adjacent elements answered once, by its first: on a sorted walk, each value once. |
| `merge` | `merge[J: Iterate[Item = Self::Item]](self, other: J) -> MergeIter[Self, J, Self::Item]` | Every element of both sorted walks, in order: equal elements the left's first, so merging two runs of a stable order keeps it stable. |
| `union` | `union[J: Iterate[Item = Self::Item]](self, other: J) -> UnionIter[Self, J, Self::Item]` | Every value in either sorted walk, in order, a value in both once (the left's). |
| `intersection` | `intersection[J: Iterate[Item = Self::Item]](self, other: J) -> IntersectionIter[Self, J, Self::Item]` | The values in both sorted walks, in order (the left's). |
| `difference` | `difference[J: Iterate[Item = Self::Item]](self, other: J) -> DifferenceIter[Self, J, Self::Item]` | The values of this sorted walk that are not in `other`, in order. |
| `symmetric_difference` | `symmetric_difference[J: Iterate[Item = Self::Item]](self, other: J) -> SymmetricDifferenceIter[Self, J, Self::Item]` | The values in one sorted walk and not the other, in order. |
| `fold` | `fold[A](self, init: A, f: (A, Self::Item) -> A) -> A` | Every element, in order, passed to something that returns a value carried to the next. |
| `each` | `each(self, f: Self::Item -> unit)` | Every element, in order, handed to `f`. |
| `count` | `count(self) -> usize` | How many elements there are. |
| `count_where` | `count_where(self, p: Self::Item -> bool) -> usize` | How many elements satisfy `p`. |
| `any` | `any(self, p: Self::Item -> bool) -> bool` | Whether any element satisfies `p`. |
| `all` | `all(self, p: Self::Item -> bool) -> bool` | Whether every element satisfies `p`; `true` for an empty walk. |
| `find` | `find(self, p: Self::Item -> bool) -> Option[Self::Item]` | The first element satisfying `p`. |
| `position` | `position(self, p: Self::Item -> bool) -> Option[usize]` | The index, from the start of this walk, of the first element satisfying `p`. |
| `last` | `last(self) -> Option[Self::Item]` | The last element. |
| `nth` | `nth(self, n: usize) -> Option[Self::Item]` | The element at index `n` of this walk, counted from 0. |
| `min` | `min(self) -> Option[Self::Item]` | The least element; **the first** of several equal ones. |
| `max` | `max(self) -> Option[Self::Item]` | The greatest element; **the last** of several equal ones, so `min` and `max` of a stable order are stable. |
| `min_by` | `min_by(self, lt: (Self::Item, Self::Item) -> bool) -> Option[Self::Item]` | The least element under `lt`; the first of several equal ones. |
| `max_by` | `max_by(self, lt: (Self::Item, Self::Item) -> bool) -> Option[Self::Item]` | The greatest element under `lt`; the last of several equal ones. |
| `min_by_key` | `min_by_key[K: Ord](self, key: Self::Item -> K) -> Option[Self::Item]` | The element whose `key` is least; the first of several equal ones. |
| `max_by_key` | `max_by_key[K: Ord](self, key: Self::Item -> K) -> Option[Self::Item]` | The element whose `key` is greatest; the last of several equal ones. |
| `sum` | `sum(self) -> Self::Item` | Every element added up; `zero()` for an empty walk. |
| `product` | `product(self) -> Self::Item` | Every element multiplied together; `one()` for an empty walk. |
| `is_sorted` | `is_sorted(self) -> bool` | Whether no element is less than the one before it. |
| `is_sorted_by` | `is_sorted_by(self, lt: (Self::Item, Self::Item) -> bool) -> bool` | Whether no element is less than the one before it under `lt`. |
| `eq_iter` | `eq_iter[J: Iterate[Item = Self::Item]](self, other: J) -> bool` | Whether the two walks have the same elements in the same order and end together. |
| `is_subset` | `is_subset[J: Iterate[Item = Self::Item]](self, other: J) -> bool` | Whether every value of this sorted walk is in the sorted walk `other` -- as many times, where a value repeats. |
| `collect` | `collect[C: FromIter[Self::Item]](self) -> C` | Every element gathered into a collection, the kind the context asks for: `val b: Buf[int] = it.collect()`. |

### `Mul`

```sysl
trait Mul[Rhs = Self, Out = Self]
    mul(self, rhs: Rhs) -> Out
```

| Member | Signature | Description |
|---|---|---|
| `mul` | `mul(self, rhs: Rhs) -> Out` |  |

### `Neg`

```sysl
trait Neg
    neg(self) -> Self
```

| Member | Signature | Description |
|---|---|---|
| `neg` | `neg(self) -> Self` |  |

### `Not`

```sysl
trait Not
    not(self) -> Self
```

| Member | Signature | Description |
|---|---|---|
| `not` | `not(self) -> Self` |  |

### `Nullable`

```sysl
trait Nullable
    type NonNull
    nonnull(self) -> Option[Self::NonNull]
```

A raw pointer asked whether it is null: `p.nonnull()` answers `Some` of the same address as a
pointer that is never null (`*nonnull T`), or `None` for null.

**It costs nothing.** An `Option[*nonnull T]` is the address alone, `None` being the null the
pointee never has (`reference/memory.md § *nonnull T`), so the answer is the pointer's own bits
read as the option, with no test made even unoptimized.

**The answer keeps the pointer's write licence**: a `*T` answers a `*nonnull T`, and a `*const T`
a `*const nonnull T`. A pointee whose own type has a member named `nonnull` keeps it, a call through
the pointer reaching that member as it always has. A pointer to a trait object is two words, with no
null to spare, and has no such member.

A C function pointer, `*extern(…) -> R`, answers `nonnull` too, by the compiler's rule: its family
is no shape a block can be written for.

| Member | Signature | Description |
|---|---|---|
| `nonnull` | `nonnull(self) -> Option[Self::NonNull]` |  |

### `One`

```sysl
trait One
    one() -> Self
```

The value `x * one() == x` holds for.

| Member | Signature | Description |
|---|---|---|
| `one` | `one() -> Self` |  |

### `Ord`

```sysl
trait Ord: PartialOrd
    compare(self, rhs: Self) -> Order
```

A **total** order: every two values compare, so of `a < b`, `a == b` and `a > b` exactly one
holds, and `a <= b` is `!(b < a)`. It declares no comparison of its own -- those are
`PartialOrd`'s, and `compare` below is built from them -- and is the promise a sort, a search, a heap and `sysl.math.max` need, since each
of those goes wrong on a pair that is not ordered.

**`impl Ord for T` with `lt` in it is the whole implementation**: the compiler files the block's
`lt` as `T`'s `PartialOrd`, with `le` answered as `!rhs.lt(self)`, which is the one reading a
total order allows. An empty `impl Ord for T` is the promise alone, for a type whose `PartialOrd`
is written or derived separately. `derives Ord` derives `PartialOrd` and refuses a field whose
type is not `Ord` itself -- a float above all -- naming it.

**`Ord` does not require `Eq`**: equality under an order is equivalence, `compare` answering
`Equal`, and no sort or search asks for more.

| Member | Signature | Description |
|---|---|---|
| `compare` | `compare(self, rhs: Self) -> Order` | `Less`, `Equal` or `Greater` as `self` is below, equivalent to, or above `rhs`. |

### `PartialOrd`

```sysl
trait PartialOrd
    lt(self, rhs: Self) -> bool
    le(self, rhs: Self) -> bool
```

An order that may leave two values **unordered**: `<`, `>`, `<=` and `>=` are all false between
them. A float is the type that needs it, since a NaN is neither less than, greater than nor equal
to any value, itself included -- so a float is `PartialOrd` and not `Ord`.

`<` and `>` are `lt`, the second with its operands exchanged, and `<=` and `>=` are `le` the same
way. Both are stated because neither follows from the other once values may be unordered:
`!(b < a)` is true of a NaN and a number, and `a <= b` is not.

**An `impl Ord` writing `lt` alone is this trait's implementation as well**, with `le` the
default below -- which is right for a total order and only for one. A block written for this
trait by hand is held to writing `le` itself, so that no partial order answers with the total
order's rule by omission.

| Member | Signature | Description |
|---|---|---|
| `lt` | `lt(self, rhs: Self) -> bool` |  |
| `le` | `le(self, rhs: Self) -> bool` |  |

### `Rem`

```sysl
trait Rem[Rhs = Self, Out = Self]
    rem(self, rhs: Rhs) -> Out
```

| Member | Signature | Description |
|---|---|---|
| `rem` | `rem(self, rhs: Rhs) -> Out` |  |

### `Send`

```sysl
trait Send
```

A type a value of which may be handed to another concurrency domain: every count it reaches is
atomic once each view and string inside it is copied on the way over.

**The membership is the compiler's**, and nothing implements it: it is the rule a `@crossing`
parameter taken by value is held to (`reference/memory.md § Send and Share`), given a name a
signature can write. A scalar, a `*T`, a `&sync T`, a `string`, a `[]T` of members, and an array, a
struct or an enum of members are in; a `&T`, a `weak T` and a `Buf` are out. A type whose own
members keep what it holds to one domain at a time says so with `@unchecked(Send)` above it.

### `Share`

```sysl
trait Share: Send
```

A type an object of which may be reached from two concurrency domains at once: every count it
reaches is atomic as it stands, nothing being copied.

**The membership is the compiler's**, and nothing implements it: it is the rule a `&sync T` is
formed under (`reference/memory.md § Send and Share`). It is `Send` and more -- a view and a
`string` are out, since sharing one shares its count. A type whose own members guard what it holds
says so with `@unchecked(Share)` above it.

### `Shl`

```sysl
trait Shl[Rhs = Self, Out = Self]
    shl(self, rhs: Rhs) -> Out
```

| Member | Signature | Description |
|---|---|---|
| `shl` | `shl(self, rhs: Rhs) -> Out` |  |

### `Shr`

```sysl
trait Shr[Rhs = Self, Out = Self]
    shr(self, rhs: Rhs) -> Out
```

| Member | Signature | Description |
|---|---|---|
| `shr` | `shr(self, rhs: Rhs) -> Out` |  |

### `SimpleEnum`

```sysl
trait SimpleEnum
    type Repr: Integer
```

Every simple enum -- one whose variants carry nothing -- and nothing else: a family that is
**closed** for the reason `Integer` is. Its members are declared one enum at a time, so the blocks
written over it (`impl[E: SimpleEnum] Tr for E`) are written once, and the compiler alone says
which types belong: an enum whose variants carry data is not one of them.

`Repr` is the enum's underlying integer, the type written after its name (`enum Colour: i8`), or
the one the compiler chose for it.

### `SpecBuilding`

```sysl
trait SpecBuilding: Building
    hole_spec[const Spec: string, T](*self, x: T, width: int, prec: int)
    hole_counted[const Spec: string, T, W, P](*self, x: T, width: W, prec: P)
```

A builder that takes a specifier after a hole, `${x}%08.3f`. Only an interpolator whose builder
implements this reads a `%…` after a hole as one; for any other it is literal text. `Spec` is the
specifier as written; `width` and `prec` are the counts its `*`s read, `0` and `-1` where it has
none.

| Member | Signature | Description |
|---|---|---|
| `hole_spec` | `hole_spec[const Spec: string, T](*self, x: T, width: int, prec: int)` |  |
| `hole_counted` | `hole_counted[const Spec: string, T, W, P](*self, x: T, width: W, prec: P)` | What the literal calls for a hole with a specifier: the counts written as holes, of whatever integer type they have, made `int` counts by `format_count_of` -- refused there if they are no integer or wider than 64 bits, saturated otherwise -- and handed to `hole_spec`. |

### `Sub`

```sysl
trait Sub[Rhs = Self, Out = Self]
    sub(self, rhs: Rhs) -> Out
```

| Member | Signature | Description |
|---|---|---|
| `sub` | `sub(self, rhs: Rhs) -> Out` |  |

### `Walk`

```sysl
trait Walk
    type Walker
    walk(self) -> Self::Walker
```

What a `for` walks a **container** through: `for x in c` over a type implementing this is
`for x in c.walk()`, the sequence asked for once before the first turn.

A container is deliberately not a cursor itself -- a `Buf`'s elements already sit in memory, and
reading them by index costs an index where a cursor would cost a call apiece -- so `walk` answers
with whatever is cheapest to walk: a slice for storage that is contiguous, a cursor for storage
that is not. What it answers is what the loop walks, element type and all, so `for (k, v) in m`
over a `Map` takes apart the pairs its cursor yields.

The sequence is a **snapshot** in the sense its type gives it: a slice is the elements there when
the loop began, so an element pushed during the walk is not visited.

| Member | Signature | Description |
|---|---|---|
| `walk` | `walk(self) -> Self::Walker` |  |

### `Writer`

```sysl
trait Writer: Fallible
    write(*self, bytes: []const u8)
```

The sink every rendering goes through (`library/core.md § Rendering to a sink`).

It takes bytes rather than a `string` because that is the direction that is free -- a `string`
*is* a validated `[]u8` -- and it reports failure by latching rather than by returning, so an
implementation stays straight-line and `println(x)` stays a statement.

The latch itself is `Fallible`, in the file beside this one, and is **required rather than
declared here**: reading asks the same question, and a type that does both may carry only one
answer to it. A sink that cannot fail writes `impl Fallible` for itself and nothing inside the
block: `failed` has a default and *membership* does not, so the opt-in is still written while the
answer is not (`reference/traits.md § Conformance is explicit, always`). One that can fail -- a
bounded buffer, a device that goes away -- says so once, and nothing about the latch changes.

| Member | Signature | Description |
|---|---|---|
| `write` | `write(*self, bytes: []const u8)` | *The bytes are borrowed for the call and may not be kept**, which is what keeps rendering allocation-free: a renderer writes into a buffer on its own stack and passes a slice of it, and without that every such call would put the buffer on the heap. |

### `Zero`

```sysl
trait Zero
    zero() -> Self
```

The value `x + zero() == x` holds for.

| Member | Signature | Description |
|---|---|---|
| `zero` | `zero() -> Self` |  |

## Implementations

### Back for ChainIter\[I, J\]

```sysl
impl[I: Back, J: Back[Item = I::Item]] Back for ChainIter[I, J]
```

### Back for FilterIter\[I, P\]

```sysl
impl[I: Back, P: Fn1[I::Item, bool]] Back for FilterIter[I, P]
```

### Back for FilterMapIter\[I, F, U\]

```sysl
impl[I: Back, F: Fn1[I::Item, Option[U]], U] Back for FilterMapIter[I, F, U]
```

### Back for InspectIter\[I, F\]

```sysl
impl[I: Back, F: Fn1[I::Item, unit]] Back for InspectIter[I, F]
```

### Back for MapIter\[I, F, U\]

```sysl
impl[I: Back, F: Fn1[I::Item, U], U] Back for MapIter[I, F, U]
```

### Back for Range\[T\]

```sysl
impl[T: Integer] Back for Range[T]
```

Walking one from the top end, with the same care at the bottom: the element equal to `lo` of an
inclusive range clears `inclusive` rather than stepping `hi` below it, so `0..0u8` never steps
under zero. A half-open range's `hi` is past the last element, so it steps down before answering;
it is one of the type's values, being written as one, and the step lands on `lo` at the lowest.

### Back for RevIter\[I\]

```sysl
impl[I: Back] Back for RevIter[I]
```

### Back for SliceIter\[T\]

```sysl
impl[T] Back for SliceIter[T]
```

### Building for Formatting

```sysl
impl Building for Formatting
```

### Building for Rendering

```sysl
impl Building for Rendering
```

### Debug for (..A)

```sysl
impl[A: Debug] Debug for (..A)
```

A tuple shows each element through its own `Debug`, so `(1, "a")` keeps its quotes.

### Debug for \*const T

```sysl
impl[T] Debug for *const T
```

A raw pointer is shown as its address (`debug_address`), never followed: the storage behind it may
be gone, or not the program's to read. A `*T` reaches this block as the `*const T` it reads as.

### Debug for \[\]T

```sysl
impl[T: Debug] Debug for []T
```

A slice shows as its `Display` does, `[1, 2, 3]`, with each element through its own `Debug`.

### Debug for \[N\]T

```sysl
impl[const N: usize, T: Debug] Debug for [N]T
```

### Debug for bf16

```sysl
impl Debug for bf16
```

### Debug for bool

```sysl
impl Debug for bool
```

### Debug for char

```sysl
impl Debug for char
```

A character is shown as its literal too, in single quotes.

### Debug for F

```sysl
impl[A, R, F: Fn(..)[(..A), R]] Debug for F
```

A callable -- a closure, a function, a callable object -- is shown as `<fn>`: its value is code and
what it captured, and there is nothing to show of it but that it is one. A type's own `override impl
Debug` replaces this for that type.

### Debug for f128

```sysl
impl Debug for f128
```

### Debug for f16

```sysl
impl Debug for f16
```

### Debug for f32

```sysl
impl Debug for f32
```

### Debug for never

```sysl
impl Debug for never
```

### Debug for Option\[T\]

```sysl
impl[T: Debug] Debug for Option[T]
```

An option shows as its `Display` does -- `Some(3)`, `None` -- with the payload through its own
`Debug`, so `Some("x")` keeps its quotes.

### Debug for real

```sysl
impl Debug for real
```

### Debug for Result\[T, E\]

```sysl
impl[T: Debug, E: Debug] Debug for Result[T, E]
```

A result shows as its `Display` does -- `Ok(3)`, `Err("x")` -- with the payload through its own
`Debug`.

### Debug for string

```sysl
impl Debug for string
```

A string is shown as the literal that would write it: quoted, with every quote, backslash and
control character escaped the way `reference/lexical.md` spells it. The quoting is what tells
`Name(s: "a, b")` from two fields.

### Debug for T

```sysl
impl[T: Integer] Debug for T
```

An integer is shown as the number it holds, in the scalar its type is built on (`T::Base`): a `new`
type that overrides `Display` keeps that override for a hole and `println`, but its `Debug` -- `%?`,
`debug_string`, a `&Debug` -- is the number. A type along the chain with an `impl Debug` of its own
replaces this block.

### Debug for T

```sysl
impl[T: FixedPoint] Debug for T
```

A fixed-point value is shown as it is displayed.

### Debug for unit

```sysl
impl Debug for unit
```

### Debug for weak T

```sysl
impl[T] Debug for weak T
```

A weak reference is shown as `weak(…)` without being followed: whether its value is still there is
what `upgrade` answers, and showing it must not keep it alive or find it gone.

### Display for (..A)

```sysl
impl[A: Display] Display for (..A)
```

Rendered as one field: a specifier describes the field the *whole* value occupies
(`library/core.md § A specifier is the whole value's field`), so `%8s` on a pair pads the pair and
not its first element.

**It is measured rather than gathered**, which is what a compound rendering costs when it is done
the obvious way: building the text first meant one string per element plus one per separator, all
of them thrown away as soon as they were written. Running the same writes into a `Counting` sink
answers the same question and stores nothing, and the sink is built only where a width was asked
for -- so an ordinary print of a tuple costs one pass and allocates nothing at all.

### Display for \[\]T

```sysl
impl[T: Display] Display for []T
```

### Display for \[N\]T

```sysl
impl[const N: usize, T: Display] Display for [N]T
```

Every array of a printable element, at every length -- one block, because a length is a value
parameter (`reference/generics.md § A parameter may stand for a value`) and so an argument to the
shape rather than part of it. Before that, one `impl` per length was the only way to write this
and no library could write them all.

The whole-array view is the elements a slice would have walked, so `Display for []T` renders it
and this one is a delegation rather than a second copy of the padding.

### Display for bf16

```sysl
impl Display for bf16
```

### Display for char

```sysl
impl Display for char
```

### Display for Embedded

```sysl
impl Display for Embedded
```

An entry shows as its path, quoted, and the size of what it holds: `Embedded("boot.c", len: 120)`.

### Display for f128

```sysl
impl Display for f128
```

An `f128` renders at its own width too: narrowing to a `real` would print a number the program
does not hold.

### Display for f16

```sysl
impl Display for f16
```

### Display for f32

```sysl
impl Display for f32
```

Every float renders at its own width, in the fewest digits that read back as the same value of
that type -- what Rust's `{}` writes -- so `f32(0.1)` and `f16(0.1)` both print `0.1`, the digits
their own width needs, rather than the longer reading of the value widened to a `real`.

### Display for Location

```sysl
impl Display for Location
```

`file:line:column`, or `<unknown>` where the build laid no location down.

### Display for never

```sysl
impl Display for never
```

### Display for Option\[T\]

```sysl
impl[T: Display] Display for Option[T]
```

An option renders as it is written -- `Some(3)` or `None` -- which is what makes a failed
`assert_eq` on one readable at all. `Eq` alone would not have been enough: `assert_eq` is bounded
over `Eq + Display`, so a comparable option nothing could render would still have been refused.

The width is honoured by rendering twice into a counter first, exactly as a slice does: a field is
the whole value, so the padding cannot be decided until the length of the whole is known, and
measuring this way costs no allocation.

### Display for Range\[T\]

```sysl
impl[T: Display] Display for Range[T]
```

A range shows as it is written, `0..<3` or `1..9`, rather than as its three fields. A width pads
the whole of it once, as a derived rendering's does.

### Display for real

```sysl
impl Display for real
```

### Display for Result\[T, E\]

```sysl
impl[T: Display, E: Display] Display for Result[T, E]
```

A result renders as it is written -- `Ok(3)` or `Err(NotFound)` -- which is what makes a failed
`assert_eq` on one readable. `assert_eq` is bounded over `Eq + Display`, so this is not a
convenience beside `Eq for Result[T, E]`: without it a comparable result is still refused, and the
refusal talks about `Display` rather than about the comparison.

The width is honoured by rendering twice into a counter first, exactly as a slice does: a field is
the whole value, so the padding cannot be decided until the length of the whole is known, and
measuring this way costs no allocation.

### Display for string

```sysl
impl Display for string
```

### Display for T

```sysl
impl[T: FixedPoint] Display for T
```

A fixed-point value renders as `println` writes it, padded as a width asks.

### Display for T

```sysl
impl[T: Integer] Display for T
```

### Display for unit

```sysl
impl Display for unit
```

### EmbeddedFiles for \[\]const Embedded

```sysl
impl EmbeddedFiles for []const Embedded
```

### Eq for (..A)

```sysl
impl[A: Eq] Eq for (..A)
```

### Eq for \[\]T

```sysl
impl[T: Eq] Eq for []T
```

Same length, same elements, same order -- which is the equality a sequence has when its elements
have one, and the reason it is written here rather than left to each caller.

`sysl.slices.equal` answers the same question and stays: it is a free function over `[]const T`
for a caller that has one, and the module it lives in is `@no_alloc` and reachable from a
freestanding target. What the block adds is `==` itself, and with it every generic bounded by
`Eq` -- `assert_eq` above all, which is where the absence was found, since a bare `bool` says a
comparison failed and neither of the two sequences that disagreed.

The length test comes first, so the common refusal costs nothing.

### Eq for \[N\]T

```sysl
impl[const N: usize, T: Eq] Eq for [N]T
```

Every array of an equatable element, at every length -- the whole-array view is the elements a
slice would have walked, so this is a delegation rather than a second copy of the loop, exactly as
`Display for [N]T` delegates to `Display for []T`.

### Eq for ByAddress\[T\]

```sysl
impl[T] Eq for ByAddress[T]
```

### Eq for never

```sysl
impl Eq for never
```

### Eq for Option\[T\]

```sysl
impl[T: Eq] Eq for Option[T]
```

Two options are equal when they are absent alike, or present with equal payloads -- which is the
only reading that keeps `==` agreeing with `match`. The bound is on the payload rather than on the
whole, so an `Option` of something incomparable simply is not comparable, and says so at the
comparison rather than at the declaration.

### Eq for Result\[T, E\]

```sysl
impl[T: Eq, E: Eq] Eq for Result[T, E]
```

Two results are equal when they took the same road and agree at the end of it -- which is the only
reading that keeps `==` agreeing with `match`. An `Ok` is never equal to an `Err` however the two
payloads compare, and they need not even be comparable to each other: the bounds are on the two
parameters separately, so a `Result[int, IoError]` compares exactly when both halves do.

### Eq for unit

```sysl
impl Eq for unit
```

### Fallible for Counting

```sysl
impl Fallible for Counting
```

### Fallible for Rendering

```sysl
impl Fallible for Rendering
```

### Fallible for Stderr

```sysl
impl Fallible for Stderr
```

### Fallible for Stdout

```sysl
impl Fallible for Stdout
```

### FloatBits for bf16

```sysl
impl FloatBits for bf16
```

### FloatBits for f128

```sysl
impl FloatBits for f128
```

### FloatBits for f16

```sysl
impl FloatBits for f16
```

### FloatBits for f32

```sysl
impl FloatBits for f32
```

### FloatBits for real

```sysl
impl FloatBits for real
```

### FromIter for \[\]T

```sysl
impl[T] FromIter[T] for []T
```

The walk's elements, in order, in a slice that owns its storage.

### FromIter for string

```sysl
impl FromIter[char] for string
```

The walk's characters, encoded as UTF-8.

### FromRepr for E

```sysl
impl[E: SimpleEnum] FromRepr for E
```

`Colour.try(n)` -- the conversion `Colour(n)` is, except that a value the enum does not declare
answers `None` rather than trapping, which is what a program reading an integer off a wire wants.
The argument may be any integer: one outside `Repr`'s range is none of the variants, so it answers
`None` too, compared by value and never truncated. Over an argument of type `Repr` the range test
folds away, leaving no test at all when every bit pattern is a variant and one membership test
otherwise.

### Hash for (..A)

```sysl
impl[A: Hash] Hash for (..A)
```

Mixed with the same FNV prime the string hash uses, so that the parts' order matters -- `(1, 2)`
and `(2, 1)` are different keys, and a plain XOR would make them the same one. The fold starts at
the FNV offset basis rather than at the first part's hash, which is what lets one loop cover every
arity rather than treating the first position as the seed.

### Hash for \[\]T

```sysl
impl[T: Hash] Hash for []T
```

Mixed with the same FNV prime the tuple's hash uses, so that position matters: `[1, 2]` and
`[2, 1]` are different keys, where a plain XOR would make them one. **The length is mixed in
as well**, so `[1], [2]` and `[1, 2]` are different keys, and the empty sequence differs from a
run of zeros.

It agrees with `Eq for []T`: equal contents give equal hashes. A `Buf` and a `Frozen` hash as
their `view()` does, so wherever one compares equal to another's contents it hashes alike.

**A slice hashes the elements it views right now.** A slice is a view, and a key whose storage
its owner can still write can change under a table and leave its entry unfindable. Key on a `Buf`
or an array, which own their elements, or leave the storage alone while it is a key.
`[]T` and `[]const T` are one membership.

### Hash for \[N\]T

```sysl
impl[const N: usize, T: Hash] Hash for [N]T
```

Every array of a hashable element, delegating to the slice as `Eq` does.

### Hash for bool

```sysl
impl Hash for bool
```

### Hash for ByAddress\[T\]

```sysl
impl[T] Hash for ByAddress[T]
```

### Hash for char

```sysl
impl Hash for char
```

### Hash for never

```sysl
impl Hash for never
```

### Hash for Option\[T\]

```sysl
impl[T: Hash] Hash for Option[T]
```

`None` is one key, and `Some(v)` is the key of `v` mixed after a variant tag, so `Some(0)` and
`None` differ and equal options hash alike.

### Hash for string

```sysl
impl Hash for string
```

### Hash for T

```sysl
impl[T: Integer] Hash for T
```

The integers, which are the family that is **open** -- `i5` and `u24` are types a program may
name, so no finite list of blocks could cover them. One block over the whole family says it
instead, exactly as `Display`'s does.

**The widening is the law, not an implementation detail.** Two integer types compare equal across
widths, so they have to hash equal too: `5u8`, `5u128` and `5i256` are the same number and reach
the same mixer having become the same `u64`. A value only a wider type can hold is mixed in two
halves rather than truncated, because a 128-bit identifier is the reason to have the width at all and dropping its
top half would bucket every one of them together.

### Hash for unit

```sysl
impl Hash for unit
```

### Interpolator for FInterpolator

```sysl
impl Interpolator for FInterpolator
```

### Interpolator for SInterpolator

```sysl
impl Interpolator for SInterpolator
```

### Iterable for \[\]const T

```sysl
impl[T] Iterable[T] for []const T
```

### Iterate for ChainIter\[I, J\]

```sysl
impl[I: Iterate, J: Iterate[Item = I::Item]] Iterate for ChainIter[I, J]
```

### Iterate for DedupIter\[I, T\]

```sysl
impl[I: Iterate[Item = T], T: Eq] Iterate for DedupIter[I, T]
```

### Iterate for DifferenceIter\[I, J, T\]

```sysl
impl[I: Iterate[Item = T], J: Iterate[Item = T], T: Ord] Iterate for DifferenceIter[I, J, T]
```

### Iterate for EnumerateIter\[I\]

```sysl
impl[I: Iterate] Iterate for EnumerateIter[I]
```

### Iterate for FilterIter\[I, P\]

```sysl
impl[I: Iterate, P: Fn1[I::Item, bool]] Iterate for FilterIter[I, P]
```

### Iterate for FilterMapIter\[I, F, U\]

```sysl
impl[I: Iterate, F: Fn1[I::Item, Option[U]], U] Iterate for FilterMapIter[I, F, U]
```

### Iterate for FlatMapIter\[I, F, J\]

```sysl
impl[I: Iterate, F: Fn1[I::Item, J], J: Iterate] Iterate for FlatMapIter[I, F, J]
```

### Iterate for FlattenIter\[I, J\]

```sysl
impl[I: Iterate[Item = J], J: Iterate] Iterate for FlattenIter[I, J]
```

### Iterate for InspectIter\[I, F\]

```sysl
impl[I: Iterate, F: Fn1[I::Item, unit]] Iterate for InspectIter[I, F]
```

### Iterate for IntersectionIter\[I, J, T\]

```sysl
impl[I: Iterate[Item = T], J: Iterate[Item = T], T: Ord] Iterate for IntersectionIter[I, J, T]
```

### Iterate for MapIter\[I, F, U\]

```sysl
impl[I: Iterate, F: Fn1[I::Item, U], U] Iterate for MapIter[I, F, U]
```

### Iterate for MergeIter\[I, J, T\]

```sysl
impl[I: Iterate[Item = T], J: Iterate[Item = T], T: Ord] Iterate for MergeIter[I, J, T]
```

### Iterate for PeekableIter\[I, T\]

```sysl
impl[I: Iterate[Item = T], T] Iterate for PeekableIter[I, T]
```

### Iterate for Range\[T\]

```sysl
impl[T: Integer] Iterate for Range[T]
```

Walking one, which is what makes a range value worth having.

**Every integer walks, a subtype and a `new` type included, and the step is taken in the base.**
`Neg(-9)..Neg(-7)` over `type Neg = int within -10..-5` is a range of `Neg`s, so each element is a
`Neg`; but a subtype has no `T.one()` (`One` would promise a value its range need not hold), and its
own arithmetic checks its range at every step. So the cursor steps as `T::Base` and comes back as a
`T`, which is always in range: it only ever moves to a value between the two ends.

**The inclusive end is cleared rather than stepped past**, which is the whole subtlety here. The
obvious spelling advances `lo` after yielding and tests `lo > hi`; at `0..255u8` that advance
wraps to zero and the walk starts again, because there is no `u8` one greater than the last one.
So on yielding the element equal to `hi` this clears `inclusive` and leaves `lo` where it is: the
half-open test then stops the next call, and nothing is ever incremented past the end — which is
also what keeps `Neg(-6)..Neg(-5)` from making the `-4` that is no `Neg`.

### Iterate for RevIter\[I\]

```sysl
impl[I: Back] Iterate for RevIter[I]
```

### Iterate for SkipIter\[I\]

```sysl
impl[I: Iterate] Iterate for SkipIter[I]
```

### Iterate for SkipWhileIter\[I, P\]

```sysl
impl[I: Iterate, P: Fn1[I::Item, bool]] Iterate for SkipWhileIter[I, P]
```

### Iterate for SliceIter\[T\]

```sysl
impl[T] Iterate for SliceIter[T]
```

### Iterate for StepByIter\[I\]

```sysl
impl[I: Iterate] Iterate for StepByIter[I]
```

### Iterate for SymmetricDifferenceIter\[I, J, T\]

```sysl
impl[I: Iterate[Item = T], J: Iterate[Item = T], T: Ord] Iterate for SymmetricDifferenceIter[I, J, T]
```

### Iterate for TakeIter\[I\]

```sysl
impl[I: Iterate] Iterate for TakeIter[I]
```

### Iterate for TakeWhileIter\[I, P\]

```sysl
impl[I: Iterate, P: Fn1[I::Item, bool]] Iterate for TakeWhileIter[I, P]
```

### Iterate for UnionIter\[I, J, T\]

```sysl
impl[I: Iterate[Item = T], J: Iterate[Item = T], T: Ord] Iterate for UnionIter[I, J, T]
```

### Iterate for ZipIter\[I, J\]

```sysl
impl[I: Iterate, J: Iterate] Iterate for ZipIter[I, J]
```

### Nullable for \*const T

```sysl
impl[T] Nullable for *const T
```

### Nullable for \*T

```sysl
impl[T] Nullable for *T
```

### One for bf16

```sysl
impl One for bf16
```

### One for f16

```sysl
impl One for f16
```

### One for f32

```sysl
impl One for f32
```

### One for real

```sysl
impl One for real
```

### Ord for (..A)

```sysl
impl[A: Ord] Ord for (..A)
```

### Ord for \[\]T

```sysl
impl[T: Ord] Ord for []T
```

### Ord for \[N\]T

```sysl
impl[const N: usize, T: Ord] Ord for [N]T
```

### Ord for never

```sysl
impl Ord for never
```

### Ord for unit

```sysl
impl Ord for unit
```

### PartialOrd for (..A)

```sysl
impl[A: PartialOrd] PartialOrd for (..A)
```

Lexicographic, and written as a ladder rather than as `<` on each part in turn because deciding a
position takes *two* comparisons: this one is less, or it is not at most the other (greater, or
unordered with it -- a NaN part) and the answer is decided, or the two agree and the next position
decides. Every position runs the same ladder; all-tied ends `false` for `lt` and `true` for `le`.
Written per arity this needed a last position that ended with a bare `<`, having no next position
to fall through to; the loop has no such case.

A tuple is partially ordered when its parts are, and **totally ordered exactly when every part
is** -- so `(int, string)` is `Ord` and `(real, int)` is only `PartialOrd`.

### PartialOrd for \[\]T

```sysl
impl[T: PartialOrd] PartialOrd for []T
```

Lexicographic, first element first, and a shorter sequence ordering before a longer one it is a
prefix of -- which is the rule a string already follows and the one a tuple's `Ord` follows over
its parts.

The ladder is the tuple's and is written for the same reason: deciding a position takes **two**
comparisons, since this one is less, or it is not at most the other (greater, or unordered with
it), or the two agree and the next position decides. All-tied then falls through to the lengths,
so `[1, 2]` is less than `[1, 2, 3]` and two equal sequences are each at most the other. A slice
is `Ord` exactly when its element is, and `PartialOrd` when its element is only that.

### PartialOrd for \[N\]T

```sysl
impl[const N: usize, T: PartialOrd] PartialOrd for [N]T
```

Every array of an orderable element, delegating to the slice exactly as `Eq` does. Two arrays of
one type have one length, so the length test the slice ends on can never decide here.

### PartialOrd for never

```sysl
impl PartialOrd for never
```

### PartialOrd for unit

```sysl
impl PartialOrd for unit
```

### PeekableIter\[I, T\]

```sysl
impl[I: Iterate[Item = T], T] PeekableIter[I, T]
```

| Member | Signature | Description |
|---|---|---|
| `peek` | `peek(*self) -> Option[T]` | The next element, without passing it: the following `next` answers the same. |

### SpecBuilding for Formatting

```sysl
impl SpecBuilding for Formatting
```

### Writer for Counting

```sysl
impl Writer for Counting
```

### Writer for Rendering

```sysl
impl Writer for Rendering
```

### Writer for Stderr

```sysl
impl Writer for Stderr
```

### Writer for Stdout

```sysl
impl Writer for Stdout
```

### Zero for bf16

```sysl
impl Zero for bf16
```

### Zero for f16

```sysl
impl Zero for f16
```

### Zero for f32

```sysl
impl Zero for f32
```

### Zero for real

```sysl
impl Zero for real
```
