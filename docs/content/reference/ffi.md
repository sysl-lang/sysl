---
title: The foreign interface
summary: '`extern`, link names, intrinsics, function addresses, variadics, opaque handles, interrupt handlers, and a library that carries C.'
weight: 120
---

sysl has no functions built into the compiler that a program could not have written. `Option` and
`Result` are library enums, `unwrap` is a library member, `println` is an ordinary library
function. **The one thing a program genuinely cannot write for itself is the first call out of
sysl** — into libc on a hosted target, into a driver primitive on a bare one.

`extern` is that seam, and nothing more. It is a declaration form rather than a set of names the
compiler knows, which is why the whole of this page is about *declaring* what is on the other side
and almost nothing about what is there.

## `extern` — a declaration with no body

```sysl
extern abs(n: int) -> int
extern strlen(s: *u8) -> usize
extern memcpy(dst: *u8, src: *u8, n: usize) -> *u8

println(abs(-5), abs(7))
```

```output
5 7
```

It is a function header, and **the absence of a body is the whole difference**. Everything
downstream is the ordinary path: a call is checked against the declared signature, its arity is
checked, and it lowers to an ordinary call. The result type is optional and absent means `unit`,
exactly as for a function.

Four rules follow from having no body:

- **Externs live in the one function namespace**, so an extern and a function cannot share a name.
- **An extern is never generic.** There is no body to monomorphize.
- **The escape analysis assumes the worst of it** — every argument may be kept, and the result may
  view any of them — because nothing can tell whether the foreign side held on to what it was
  handed.
- **A declaration nothing calls is not emitted at all**, so declaring more of a C library than a
  program uses costs nothing.

The namespace rule is the one that surprises, because the name a program uses is ordinarily the
symbol:

```sysl
extern abs(n: int) -> int

abs(n: int) -> int = n
```

```error
'abs' is already declared as an 'extern', which this would overload — what tells overloads of an 'extern' apart is the symbol each names, and a sysl function declares no symbol
```

Where a program wants that name for itself, the link name below is what separates the two.

`extern f() -> never` is how a program says the callee does not come back, which is what makes the
exit path of a panic ordinary sysl rather than a compiler intrinsic.

### An `extern` also declares a variable

Written `name: type`. What follows the name is what says which of the two a declaration is — a
parameter list makes it a function, a type makes it storage:

```sysl
extern optind: i32
extern environ: **u8

println(optind)
```

```output
1
```

**It is here because a C library's interface is not only its calls.** `stdout`, `stderr` and `stdin`
are variables, and half of `stdio.h` is reached through them; so are `environ`, `optarg`, `optind`,
`tzname` and `sys_errlist`. Where C also offers a getter there is a way round — `errno` is
`__error()` on Darwin, and an ordinary `extern` reaches that — but `stdout` has none that is the
*same object*, since `fdopen(1, "w")` is a different `FILE` with its own buffer and interleaves
wrongly with anything already writing to the real one. `environ` has no way round at all.

**The symbol is the platform's, and `stdout` is the example that bites.** An `extern` variable
resolves the name it is written under unless a link name says otherwise, and a C library is free to
reach a variable through a macro. Darwin's `<stdio.h>` does exactly that for the three above —
`stdout` is `#define`d to `__stdoutp` — while glibc has a real symbol called `stdout`. So a bare
`extern stdout: *FILE` links under one libc and fails under the other with an undefined `_stdout`,
and naming `__stdoutp` explicitly fixes the first at the cost of writing one implementation's private
name into a portable file.

Nothing is wrong with the form: `environ`, `optind` and `optarg` are ordinary symbols everywhere and
this is what reaches them. What the case shows is that a `#define` in front of a variable is still a
`#define`, and [a macro is one of the three things only C can reach](#a-library-may-carry-c) — so a
program wanting `stdout` portably reaches it from a line of C beside the module, which is what
`sysl.posix.tty` does to flush a terminal.

**The type is written and never inferred.** There is no initializer to infer it from, and what the
other side laid down is not something this compiler can see. Writing the wrong one is the same kind
of promise a wrong parameter list is. The one type refused is one that occupies nothing, because a
symbol is an address and a value with no representation has nothing to put one at:

```sysl
extern nothing: unit

println(1)
```

```error
'nothing' cannot be an 'extern' variable: a unit value occupies nothing, so there is no storage for the linker to resolve the name to
```

**It is a place, and a writable one** — the one respect in which it is unlike every other global the
language has. A [module-level `val`](/reference/modules/) is read-only at every depth and counts
nothing, because it owns what it names for the whole run and promises never to change it. An
`extern` variable owns nothing and promises nothing: the storage is C's, C writes it, and
`optind = 1` before a `getopt` loop is ordinary use of the interface being reached. The type rule
does not carry over either — a `val` is refused a `&T` because nothing would ever release it, and an
`extern` variable may name whatever the other side laid down, because releasing it was never this
program's job.

**On a bare machine its address is where it is now, as a module variable's is.** A freestanding
image is linked statically and nothing can come from a shared library, so every symbol a program
names — an `extern` variable, an `extern` function and the program's own definitions — is marked
local to the image, as clang marks them for the same triple, and `&` reaches each one directly
(`adrp`/`add` on aarch64) rather than through a table of addresses. Code that runs before the MMU is
on, at an address other than the one the image was linked at, therefore gets the address it is
running at for `&__bss_start` exactly as it does for `&pool`. A hosted machine is different on
purpose: there the symbol may live in a shared library, and it is reached the way the platform's
loader requires.

### Naming the symbol separately

A string before the name is what the linker resolves; the identifier after it is what the program
calls it by:

```sysl
extern "abs" magnitude(n: int) -> int
extern "abs" absolute(n: int) -> int

println(magnitude(-3), absolute(-4))
```

```output
3 4
```

Without one the two are the same, which is the common case and stays the default. The separation
exists because **a symbol's spelling belongs to whoever exported it**: it may be shaped nothing like
sysl, it may be a name the program wants for something of its own, and — the case that forced it —
a declaration in the *library* would otherwise spend that name out of every program's namespace. The
standard library writes through `putchar` on a board, and a program that declares `putchar` itself
must not collide with it.

The case where nothing else would do at all is a header macro. What C calls `stdout` is a `#define`,
and the symbol behind it is `__stdoutp` on Darwin and `stdout` elsewhere — so `extern "__stdoutp"
stdout: *u8` is the only declaration that reaches it, and a transcription of the header's spelling
would reach nothing.

The symbol must be one a linker could resolve — letters, digits, `_`, `$`, `.`:

```sysl
extern "not a symbol!" weird(n: int) -> int

println(weird(1))
```

```error
'not a symbol!' is not a symbol a linker can resolve
```

Two declarations may share one symbol under different sysl names, as above; a module declares each
symbol once. **A link name is an `extern`'s alone** — a sysl function is *defined* here, and what it
is called is its name.

Note what this does *not* do: nothing here changes what a sysl function's own symbol is. **That
symbol is the compiler's, never a C name.** A module's function carries its module path into it
(`mylib$add`), and a function of a file with no `module` header is laid down under its name followed
by `$$sysl` (`write$$sysl`) — `$` is a character no C identifier holds, so no C symbol can meet a
sysl function at the link. A program may call its own functions `write`, `read`, `abs` or `malloc`
without touching libc's: the library's printing and allocation go on reaching libc, and so does a C
file of the program's own package that calls `read`, which the compiler never sees. **A symbol C is
to reach is what `@export`, below, publishes** — the only C name a sysl function has, as
`#[no_mangle]` is in Rust; C that wants to call a sysl function calls an `@export` of it.

```sysl
write(p: *int)
    *p = 1

var x = 0

write(&x)
println(x)
```

```output
1
```

### A link name in the `llvm.` namespace names an instruction

```sysl
extern "llvm.sqrt" root(x: f64) -> f64
extern "llvm.sqrt" rootf(x: f32) -> f32

println(root(9.0), rootf(4.0))
```

```output
3 2
```

The two kinds of `extern` differ only in **who resolves them** — the linker, or the back end — and
that needs no keyword to say which, because LLVM owns that namespace: a module defining a symbol
beginning `llvm.` is invalid IR, so no library can export one and a link name there cannot mean
anything else.

**The width is derived, not written.** LLVM overloads an intrinsic on its operand type and spells
the choice in the name — `llvm.sqrt.f64`, `llvm.sqrt.f32` — so a declaration stating the whole thing
would say the width twice and let the two disagree. What is written is the base; the suffix comes
from the signature, which is why the pair above is one name at two widths.

**The set is closed**, and the reason is not caution about the feature. An intrinsic's signature
belongs to LLVM and moves between releases, and a declaration that disagrees is not a link error —
it is a verifier failure at best and a miscompile at worst, reported against generated IR rather
than against a line someone wrote. So the compiler holds the list it supports and checks each
declaration against it:

```sysl
extern "llvm.nosuchthing" bogus(x: f64) -> f64

println(bogus(1.0))
```

```error
'llvm.nosuchthing' is not an intrinsic sysl supports — it has llvm.ceil, llvm.copysign, llvm.fabs, llvm.floor, llvm.fma, llvm.maximum, llvm.maxnum, llvm.minimum, llvm.minnum, llvm.nearbyint, llvm.rint, llvm.round, llvm.roundeven, llvm.sqrt, llvm.trunc, llvm.aarch64.crc32cb, llvm.aarch64.crc32ch, llvm.aarch64.crc32cw, llvm.aarch64.crc32cx, llvm.x86.sse42.crc32.32.8, llvm.x86.sse42.crc32.32.16, llvm.x86.sse42.crc32.32.32, llvm.x86.sse42.crc32.64.64, llvm.aarch64.crypto.aese, llvm.aarch64.crypto.aesd, llvm.aarch64.crypto.aesmc, llvm.aarch64.crypto.aesimc, llvm.aarch64.crypto.eor3u, llvm.aarch64.crypto.eor3s, llvm.aarch64.crypto.bcaxu, llvm.aarch64.crypto.bcaxs, llvm.aarch64.crypto.rax1, llvm.aarch64.neon.sdot, llvm.aarch64.neon.udot, llvm.x86.aesni.aesenc, llvm.x86.aesni.aesenclast, llvm.x86.aesni.aesdec, llvm.x86.aesni.aesdeclast, llvm.x86.aesni.aesimc, llvm.x86.avx512.vpdpbusd.128, llvm.x86.avx512.vpdpbusd.256, llvm.x86.avx512.vpdpbusds.128, llvm.x86.avx512.vpdpbusds.256, llvm.x86.avx512.vpdpwssd.128, llvm.x86.avx512.vpdpwssd.256, llvm.x86.avx512.vpdpwssds.128, llvm.x86.avx512.vpdpwssds.256
```

**`llvm.fma` is `a * b + c` rounded once.** The product is never rounded on its own, so the
result can differ from rounding the product first — exactly where the product's low bits matter,
which is what it is for (an error term, a compensated sum, a polynomial evaluated with one rounding
per step):

```sysl
extern "llvm.fma" fma(a: f64, b: f64, c: f64) -> f64

val x = 1.0 + 1.0 / 1073741824.0
val c = -(1.0 + 1.0 / 536870912.0)
val p = x * x

println(fma(x, x, c) * 1152921504606846976.0, p + c)
```

```output
1 0
```

`x * x` is `1 + 2^-29 + 2^-60`, and the `2^-60` is below what a double holds beside a one: rounded
first, as the `val` rounds it, it is gone before `c` cancels the rest; fused, it is the whole answer.
`llvm.fma` fuses on every machine, at the price of a library call where the unit has no fused
instruction. Written as one expression, `x * x + c` is fused too — but only where the machine fuses
at that width ([expressions](/reference/expressions/#a-multiply-feeding-an-add-is-fused-where-the-machine-fuses)).

The other six round or compare and nothing more. `llvm.rint` and `llvm.nearbyint` round to the
nearest integer with a tie to the even one — sysl never changes the rounding mode, so the two
always agree, and both differ from `llvm.round`, which takes a tie away from zero. `llvm.minnum`
and `llvm.maxnum` are C's `fmin` and `fmax`, where a NaN loses to a number; `llvm.minimum` and
`llvm.maximum` are IEEE 754-2019's, where a NaN wins and a negative zero is the lesser zero:

```sysl
extern "llvm.rint" rint(x: f64) -> f64
extern "llvm.nearbyint" nearbyint(x: f32) -> f32
extern "llvm.round" round(x: f64) -> f64
extern "llvm.minnum" minnum(a: f64, b: f64) -> f64
extern "llvm.maximum" maximum(a: f64, b: f64) -> f64
extern "llvm.minimum" minimum(a: f64, b: f64) -> f64

println(rint(2.5), nearbyint(-3.5f32), round(2.5))
println(minnum(1.0, nan), maximum(1.0, nan), minimum(0.0, -0.0))
```

```output
2 -4 3
1 NaN -0
```

**`llvm.roundeven` is `llvm.rint` that does not follow the rounding mode.** It rounds to the nearest
integer with a tie to the even one in *every* mode, where `rint` and `nearbyint` use the mode in
force, and it raises no inexact flag. Outside a `@strict_fp` body, which is the only place the mode
changes, the values agree. The float types spell it `round_even()`:

```sysl
extern "llvm.roundeven" roundeven(x: f64) -> f64
extern "llvm.round" round(x: f64) -> f64

println(roundeven(0.5), roundeven(1.5), roundeven(2.5), roundeven(-0.5), round(2.5))
println((3.5f32).round_even(), (2.5).round_even())
```

```output
0 2 2 -0 3
4 2
```

**Where the machine has no fused instruction, `llvm.fma` is a call to C's `fma` or `fmaf`**, and a
freestanding machine has no C library to answer it — an Armv6-M at both widths, a Cortex-M4's
single-precision unit at `f64`, x86-64's baseline, WebAssembly. So `sysl.softfloat` exports both on
every freestanding target without the instruction, correctly rounded and weak, as it does the
binary64 arithmetic: a program that computes with `fma` links on a bare machine and asks nothing of
it, and a C library linked beside it wins — a package exporting its own `fma` included, which is the
one definition the link keeps. Whether
the width *is* an instruction is the `#if` symbols `fma` and `fma_dp` (C's `FP_FAST_FMAF` and
`FP_FAST_FMA`; [attributes](/reference/attributes/#the-symbols-are-derived-from-the-target-and-the-set-is-closed)).

`llvm.fma` is offered at `f32` and `f64` only. A half-width one computed in a wider format, as LLVM
does where there is no half-precision unit, rounds twice, and a binary128 one calls a routine no
freestanding machine has:

```sysl
extern "llvm.fma" fma16(a: f16, b: f16, c: f16) -> f16

println(fma16(1.0f16, 2.0f16, 3.0f16))
```

```error
'llvm.fma' is offered at f32 and f64, and this declaration states f16
```

**What it is for is not only speed.** An intrinsic that lowers to an instruction leaves no symbol
behind, so the operation needs no library at the link. Where the machine has no instruction for one
of the roots, roundings and extrema — a Cortex-M4 rounding anything, an Armv6-M at all, x86-64's
baseline rounding, WebAssembly's `round` — LLVM calls C's function of the same name, and
`sysl.softfloat` exports `sqrt`, `floor`, `ceil`, `trunc`, `round`, `rint`, `nearbyint`, `fmax` and
`fmin` at both widths on every such **freestanding** target, exactly rounded and weak as `fma` is. So
the standard module's roots, magnitudes, sign transfers and roundings work on a board with no libm
to ask. The transcendentals are another matter: `llvm.sin` exists and lowers to a call to the same
`sin` an ordinary `extern` names, and nothing on a board answers it, so they stay linked.

**The CRC-32C instructions are the other family**, and they are not overloaded: each name has one
signature, written exactly. AArch64's `llvm.aarch64.crc32cb`, `crc32ch` and `crc32cw` are `(u32, u32)
-> u32` and `crc32cx` is `(u32, u64) -> u32`; SSE 4.2's `llvm.x86.sse42.crc32.32.8`, `.32.16` and
`.32.32` take the value at its own width, and `.64.64` is `(u64, u64) -> u64`. Each folds one value
into a running remainder over the Castagnoli polynomial, with no inversion either side — that is
`sysl.checksum`'s `crc32c` to add. **They are optional on both machines**, and a back end asked for
one in a body not compiled for it has no instruction to emit. So each declaration is compiled for its
extension — `crc` on AArch64, `sse4.2` on x86-64 — as a function marked
[`@extensions`](/reference/attributes/#extensions--a-body-compiled-for-instructions-the-build-does-not-promise)
is, and each call is held to that rule: accepted where the build promises the extension (the `#if`
symbol `crc32c`, [attributes](/reference/attributes/#the-symbols-are-derived-from-the-target-and-the-set-is-closed)),
inside a function marked with it, or inside `@unchecked("crc")`. Where the whole program may use the
instruction, the declaration is written inside the condition:

```sysl
#if crc32c && aarch64
extern "llvm.aarch64.crc32cx" step(crc: u32, word: u64) -> u32
#elif crc32c && x86_64
extern "llvm.x86.sse42.crc32.64.64" step64(crc: u64, word: u64) -> u64
step(crc: u32, word: u64) -> u32 = u32(step64(u64(crc), word))
#else
step(crc: u32, word: u64) -> u32 = crc
#endif

println(step(0, 0) == 0)
```

```output
true
```

Outside the condition, a call from code without the extension is refused, naming the ways to make
it:

```sysl target=x86_64-freestanding
extern "llvm.x86.sse42.crc32.32.8" byte(crc: u32, b: u8) -> u32

println(byte(0, 1))
```

```error
'byte' is called, and it is compiled for the processor's 'sse4.2' extension, which 'x86_64-freestanding' does not promise
```

**The AES, SHA-3 and dot-product instructions are the third family, and their signatures are
[vectors](/reference/vectors/)** — a register in and a register out, which the back end hands the
instruction directly, so no calling convention is in play and a vector is allowed here though it is
refused on a C function. Each is compiled for its extension as the CRC-32C ones are, and each call is
held to the same rule (`@extensions`, the build's promise, or `@unchecked`):

| name | signature (lanes as sysl spells them) | extension |
|---|---|---|
| `llvm.aarch64.crypto.aese`, `aesd` | `(<16>u8, <16>u8) -> <16>u8`: one AES round without MixColumns, the state XORed with the key first | `aes` |
| `llvm.aarch64.crypto.aesmc`, `aesimc` | `(<16>u8) -> <16>u8`: MixColumns and its inverse | `aes` |
| `llvm.aarch64.crypto.eor3u`, `eor3s` | three 128-bit registers of one lane width (8 to 64 bits), unsigned or signed as the name says: `a ^ b ^ c` | `sha3` |
| `llvm.aarch64.crypto.bcaxu`, `bcaxs` | the same shapes: `a ^ (b & ~c)` | `sha3` |
| `llvm.aarch64.crypto.rax1` | `(<2>u64, <2>u64) -> <2>u64`: `a ^ rotl(b, 1)`, Keccak's theta step | `sha3` |
| `llvm.aarch64.neon.sdot`, `udot` | `(<4>i32, <16>i8, <16>i8) -> <4>i32` or `(<2>i32, <8>i8, <8>i8) -> <2>i32` (unsigned for `udot`): each accumulator lane gains the sum of four byte products | `dotprod` |
| `llvm.x86.aesni.aesenc`, `aesenclast`, `aesdec`, `aesdeclast` | `(<2>u64, <2>u64) -> <2>u64`: a full round, the key XORed last | `aes` |
| `llvm.x86.aesni.aesimc` | `(<2>u64) -> <2>u64` | `aes` |
| `llvm.x86.avx512.vpdpbusd`, `vpdpbusds`, `vpdpwssd`, `vpdpwssds`, each `.128` or `.256` | `(<4>i32, <4>i32, <4>i32) -> <4>i32` (`<8>i32` for `.256`): an accumulator and two registers whose 32-bit lanes each hold four bytes or two halves; the `s` forms saturate | `avxvnni` |

The overload suffix LLVM spells is built from the signature, as it is for the floats (`eor3u` over
`<2>u64` is `llvm.aarch64.crypto.eor3u.v2i64`). A declaration that is none of an instruction's
signatures is refused with the ones it has, and a name for the other processor is refused whatever
the build promises. The 256-bit VAES forms and `xar`, whose rotate is an immediate, are not offered.
`avxvnni` is LLVM's VEX encoding of VNNI; a build for `avx512vnni` and `avx512vl` promises it by
naming `avxvnni` as well.

```sysl
extern "llvm.aarch64.crypto.aese" aese(state: <16>u8, key: <16>u8) -> <16>u8

@extensions("aes")
round(state: <16>u8, key: <16>u8) -> <16>u8 = aese(state, key)
```

Called from a body that is neither marked nor in a block, the same declaration is refused:

```sysl target=aarch64-freestanding
extern "llvm.aarch64.crypto.rax1" rax1(a: <2>u64, b: <2>u64) -> <2>u64

val z: <2>u64 = 0

@export("main")
start() -> i32 = i32(rax1(z, z)[0])
```

```error
'rax1' is called, and it is compiled for the processor's 'sha3' extension, which 'aarch64-freestanding' does not promise
```

### What crosses the boundary

A scalar or a `*T` matches C directly. A `string` or a `&T` is a sysl layout C has no notion of, and
handing one over is the same kind of promise `*T` already is — **what crosses is the programmer's
business.** The usual move is to convert:

```sysl
import sysl.text.cstring

extern strlen(s: *u8) -> usize

var cs = cstring("hello")

println(strlen(cs.ptr))
```

```output
5
```

`cstring` copies the text into the NUL-terminated shape C reads and *owns* that copy, which is how a
language with no manual free says who frees it.

**A `string` handed by value is lent for the call.** A string of a few bytes
[holds them in its own words](/reference/strings/#a-string-of-a-few-bytes-holds-them-in-itself), and
C has no notion of that form, so such a string crosses as three long-shaped words whose pointer is a
copy in the caller's frame — good until the call returns. A C function that keeps the string past the
call is declared [`@keeps`](#keeps--a-c-function-that-holds-on-to-a-pointer) and gets a heap copy
instead. A raw pointer taken of a string's bytes (`as_ptr(s.bytes)`) follows the same rule and is
refused where it would outlive the frame; lend it at the call. C that reads a `string` through memory
— a field of a struct it holds a pointer to — reads the form itself, laid out on the strings page.

**What crosses by value is not the programmer's business.** A struct, a tuple, a view, an enum —
every aggregate — is handed over in whichever registers the machine's C convention names, which is
not the same as the registers a sysl-to-sysl call would use and is not what LLVM does with an
aggregate left to itself. So a foreign declaration is emitted in the **coerced** types that
convention asks for, and the call converts each value into and out of them. The shape a program
wrote is unchanged, nothing about it is visible in a program, and nothing about it applies to a
struct handed over behind a `*T`.

**An integer of any width crosses as C's `_BitInt(N)`**: a `u24` is an `unsigned _BitInt(24)` and an
`i96` a `_BitInt(96)`, in registers, on the stack or by address, and extended or not, as clang passes
one on that machine. The widths `stdint.h` names cross as its types and 128 bits as `__int128`; where a
32-bit machine has no `__int128`, as `_BitInt(128)`. The same holds of one inside a struct: the struct
is laid out as C lays it out, so `*S` over a C struct reads the fields C wrote. A generated header spells
each of them the same way. A `@packed` struct is the exception: it holds a `u24` in three bytes, where
`_BitInt(24)` is four even in a packed C struct, so [the header writes the bytes](#a-structs-layout-in-the-header)
and the struct crosses by value as C passes them.

| | clang's widest `_BitInt` | an integer past 64 bits sits on |
|---|---|---|
| x86-64, 64-bit RISC-V | 8388608 bits | 8 bytes, and 16 at exactly 128 bits |
| 32-bit RISC-V | 8388608 bits | 8 bytes |
| 32-bit Arm | 128 bits | 8 bytes |
| WebAssembly | 128 bits | 8 bytes below 128 bits, 16 from there |
| AArch64 | 128 bits | 16 bytes |

On x86-64, C code that uses integers wider than 128 bits needs clang 19 or newer. clang 18, Ubuntu 24.04's
`clang`, gives them the wrong size in arrays and on the stack, in C alone as well, so C built with it
disagrees with sysl about them. Narrower integers are unaffected.

An integer wider than C has on the machine being built for is refused wherever a C signature names it: an
`extern`, an `@export`, a `*extern` type, a variadic tail, or a struct crossing by value.

```sysl target=aarch64-macos
extern hash(seed: u256) -> u64

println(hash(1))
```

```error
u256, and C on 'aarch64-macos' has no integer that wide — clang takes a '_BitInt' of at most 128 bits there. Pass a pointer to it
```

**On Windows x64, a struct holding an empty struct does not cross by value.** An empty struct
occupies no bytes in sysl, and none in C on every other target here — but Microsoft's C gives one
four. An empty struct on its own still crosses, in the slot that C gives it; held as a field inside a
struct that occupies bytes, it moves every field after it, so the two sides would disagree about the
struct's size and where each field is. sysl keeps its own layout and refuses the crossing — as an
`extern`'s parameter or result, or an `@export`'s — on that target alone, at any depth and through
an array of empty structs as well. Built for `x86_64-windows`, this

```sysl
struct Empty
end Empty

struct Tagged
    id: i32
    mark: Empty
    len: i32

extern send(t: Tagged)

send(Tagged(1, Empty(), 2))
```

is refused with

```text
error: 't' of the 'extern' 'send' is Tagged, whose field 'mark' is Empty: an empty struct occupies no bytes in sysl and four in Microsoft's C on 'x86_64-windows', so Tagged is laid out differently on the two sides of the call. Give the empty struct a field, or take 'mark' out of Tagged
```

and built for any other target it compiles. Give the empty struct a field, or leave it out of the struct C sees. A pointer to such a struct is
not refused: the pointer is one register on both sides, and what C reads through it is the
programmer's business, as above. A pointer to an empty struct itself is another matter where an
`@export` hands it to C, since the header then declares the empty struct
(*A struct's layout in the header*, below).

**An `@align(n)` struct with no fields does not cross by value where C sizes it otherwise.** sysl
gives one its alignment's room — `n` bytes — and a struct or array made only of such structs as much
again. C lays the
same declaration out its own way: clang and gcc give it no bytes at all, and pass it as no argument;
Microsoft's C gives it its four bytes of an empty struct rounded up to the alignment, which agrees
from `@align(4)` up and not at `@align(2)`. So one is refused as an `extern`'s, an `@export`'s or a
function pointer's parameter or result, itself or held at any depth of a struct or an array passed by
value, on every target whose C sizes it differently — every target but Windows x64, and that one
at `@align(2)`:

```sysl
@align(16)
struct Pad
end Pad

extern take(p: Pad, x: i32)

take(Pad(), 7)
```

```error
error: 'p' of the 'extern' 'take' is Pad, which holds no data but occupies 16 bytes in sysl, for its alignment, and none in C on
```

Give the struct a field, or keep it out of what C is handed. Used only inside sysl it is unaffected,
and so is `@align(1)`, which asks for nothing and leaves a plain empty struct.

**A [function pointer](#a-functions-address--externa-b---r) whose signature carries such a struct by
value is refused on the same target, for the same reason**: a call through a `*extern(A) -> R` is an
`extern` call, and C calls through one it was handed under its own layout of `A`. The type itself is
refused, wherever the program mentions it — an `extern`'s parameter, a struct's field, module
storage, a local, another function pointer's signature — whether or not sysl ever calls through it,
and once per type. Built for `x86_64-windows`, this

```sysl
struct Empty
end Empty

struct Tagged
    id: i32
    mark: Empty
    len: i32

extern on_send(f: *extern(Tagged) -> unit)

on_send(null)
```

is refused with

```text
error: parameter 1 of the function pointer type '*extern(Tagged) -> unit' is Tagged, whose field 'mark' is Empty: an empty struct occupies no bytes in sysl and four in Microsoft's C on 'x86_64-windows', so Tagged is laid out differently on the two sides of the call. Give the empty struct a field, or take 'mark' out of Tagged
```

and built for any other target it compiles. A `*extern(*Tagged) -> unit` is not refused.

**A [vector](/reference/vectors/) is the one shape that does not cross, in either direction.** Which
register a `<4>f32` arrives in differs by target *and* by which instruction-set extensions the other
side was compiled with — the same C source built with and without `-mavx2` does not agree — so there
is no convention to emit against and sysl declines to guess at one. Guessing would not fail to link:
it would produce a call that resolves and corrupts its arguments, which is the failure a boundary
check exists to prevent.

```sysl
extern "process_lanes" process(v: <4>f32) -> unit
```

```error
how a vector reaches a C function differs by target
```

Pass the lanes through memory instead — a `*f32` and a count, which is what C's own SIMD-taking
functions take and what has one meaning on both sides.


**A scalar narrower than a register is not quite free either.** A `u8` is a byte to both languages, so
there is nothing to coerce — but it travels in a register a whole word wide, and most conventions
require whoever hands it over to widen it to fill one first. Sysl writes that widening where the
convention asks for it: on an argument at the call, and on the result of every function it defines,
so that a `bool` answered to a C caller is a `bool` rather than one bit beside thirty-one undefined
ones. Which values are widened, and whether by sign or by zero, is the *target's* answer rather than
the language's — AArch64 outside Darwin widens nothing at all, Windows widens only `bool`, and
RISC-V 64 widens a 32-bit value even when it is unsigned. As with the coercion above, none of it is
visible in a program; it is worth stating because it is the part of the boundary a reader is likeliest
to assume away.

**`extern` implies C's convention and says nothing about any other.** The one case that needs
something else is a function the *processor* enters rather than a caller, and that is a property of
a definition rather than of a foreign declaration — see `interrupt`
below.

**C state that points into itself is declared `@pinned`.** A library handed the address of its state
— littlefs's `lfs_t`, which keeps a pointer to its configuration and a list of open files threaded
through itself — goes on writing through that address after the call returns, so the struct sysl
lays it out in is marked [`@pinned`](/reference/attributes/#pinned-on-a-struct--a-value-c-holds-pointers-into),
kept in module storage or a `&T` box, and passed to C as `&fs`. The compiler then refuses every copy of
it.

### A nullable pointer is a plain `*T`

**A pointer C may make null is a `*T`, compared with `null`.** An `Option[*T]` keeps a tag beside the
address so that `Some(null)` stays apart from `None`
([`memory.md`](/reference/memory/#an-option-of-a-reference-is-one-word)), so it is not the `T *` C declares,
and an `extern` or `@export` that names one is refused rather than read wrong:

```sysl
extern strchr(s: *u8, c: i32) -> Option[*u8]
```

```error
A pointer C may make null is a plain '*byte', compared with 'null'
```

```sysl
import sysl.text.cstring

extern strchr(s: *u8, c: i32) -> *u8

val text = cstring("hello")

for c in ['l', 'z']
    val at = strchr(text.ptr, i32(c))

    if at == null
        println("absent")
    else
        println(at - text.ptr)
```

```output
2
absent
```

The same holds for a `*extern` function pointer: a callback C may leave unset is a plain one,
compared with `null`.

### A pointer C never makes null

**A [`*nonnull T`](/reference/memory/#nonnull-t--a-pointer-that-is-never-null) is a plain `T *` in
every position, and an `Option[*nonnull T]` is the same one word, `NULL` for `None`.** So a binding
can say which kind each C pointer is: never null, or maybe null and matched. The header spells both
`T *`:

```sysl
extern strchr(s: *nonnull u8, c: i32) -> Option[*nonnull u8]

for c in ['l', 'z']
    strchr(c"hello", i32(c)) match
        Some(at) -> println(at[0])
        None -> println("absent")
```

```output
108
absent
```

| position | `*nonnull T` | `Option[*nonnull T]` |
|---|---|---|
| `extern` parameter | sysl proved it; C trusts it | `None` passes `NULL` |
| `extern` result | **checked at the call**: a `NULL` traps, naming the `extern` | matched by the caller |
| `@export` parameter | **checked at entry**: a C caller's `NULL` traps, naming the export | matched by the body |
| `@export` result | sysl proved it | `None` returns `NULL` |

**The two checks sit where C hands sysl a promise sysl cannot verify** — one compare per call, small
beside the call — so a wrong binding stops at the boundary rather than reading as a `None` made out of
a `Some` somewhere later. A call through a `*extern` answering a `*nonnull T` is checked the same way.
`@unchecked`, on a line of its own above the `extern` or the `@export`, takes the promise on trust and
drops the check:

```sysl
@unchecked
extern "strchr" find(s: *nonnull u8, c: i32) -> *nonnull u8

val at = find(c"hello", i32('e'))

println(at[0], at[1])
```

```output
101 108
```

Where sysl proved the pointer — an argument handed to C, a definition's parameter, an answer taken on
trust — the emitted LLVM says `nonnull`, and a plain load of one says `!nonnull`, so the optimizer
gains too. A checked answer or entry says neither, since the check is the point.

**An `Option[*T]` stays refused**: its tag makes it the wrong C type. The refusal offers both
spellings:

```sysl
extern strchr(s: *u8, c: i32) -> Option[*u8]
```

```error
A pointer C may make null is a plain '*byte', compared with 'null', or an 'Option[*nonnull byte]', matched
```

**An `Option[&T]` is one word, with `None` as null**, so an `extern` takes or answers one wherever
it takes or answers a bare `&T` — the very address the bare `&T` hands over, and `NULL` for `None` —
under the same promise a `&T` handed to C already makes: the counted box is a sysl layout C has no
notion of, and a C struct reads an object only through [`into_raw`](#handing-c-an-object-to-hold). An `@export` taking or answering one is refused, as one
taking a bare `&T` is: a counted reference is not something C may hold.

### Handing C an object to hold

A C API that hands out a handle — `db_open` answering a `Db *` that the caller passes back to every
call and finally to `db_close` — is written with **`into_raw`** and **`from_raw`**
([`memory.md`](/reference/memory/#a-counted-reference-given-up-as-a-pointer)). `r.into_raw()` gives up a
`&T` as the address of the object, carrying one count of it to C; `from_raw(p)` adopts the count back,
and the object goes when that reference does. In between, the pointer is a `*T`, so a call C makes
reads and writes the fields directly, and a C program that knows the layout can too:

```sysl
import sysl.raw.from_raw

struct Db
    n: i32
    hits: i32

impl Drop for Db
    drop(self) = println("closed", self.n, self.hits)

@export("db_open")
open(n: i32) -> *Db
    val d: &Db = Db(n, 0)
    d.into_raw()

@export("db_hit")
hit(p: *Db) -> i32
    p.hits += 1
    p.hits

@export("db_close")
close(p: *Db)
    val d: &Db = from_raw(p)

val p = open(5)

hit(p)
println(hit(p))
close(p)
```

```output
2
closed 5 2
```

The C side holds nothing but the pointer, and owes what `from_raw` owes: hand back only a pointer
`db_open` answered, and hand it back once.

```c
Db *d = db_open(5);
db_hit(d);
db_close(d);
```

### A union at the boundary

A [`union`](/reference/types/#unions) crosses to C by value as C's own union does, in either
direction: an `extern` takes and returns one, and an exported function is handed one. Each
convention has its own answer for a union, and the compiler gives clang's on every machine it
builds for. AArch64 counts a union of floats as a homogeneous float aggregate **by its size**, so
`union { float a; float b[2]; }` travels in two float registers. System V asks of each eightbyte
whether every field over it is floating, so a `float` sharing bytes with a `u32` goes in an integer
register. RISC-V never spreads a union, or anything holding one, across float registers, where it
would a struct of the same fields. WebAssembly passes a union of one field as that field, and any
other union in memory.

Here one module calls `u_scale` through an `extern` as C would, and the exported function on the
other side of it is sysl's; each union crosses in the registers C's convention names:

```sysl
union Pair
    f: [2]f32
    bits: u64

@export("u_scale")
scale(p: Pair, by: f32) -> Pair = Pair(f = [p.f[0] * by, p.f[1] * by])

extern "u_scale" c_scale(p: Pair, by: f32) -> Pair

val got = c_scale(Pair(f = [1.5, 2.0]), 2.0)

println(got.f[0], got.f[1])
```

```output
3 4
```

The header `build-c` writes declares a union as a C `union`, and an exported signature may hold
one. `@packed` and `@align(n)` are written into its definition as they are for a struct:

```sysl build=c
module mylib

@export("mylib_key")
union Key
    code: u32
    bytes: [4]u8

@export("mylib_flip")
flip(k: Key) -> Key = Key(bytes = [k.bytes[3], k.bytes[2], k.bytes[1], k.bytes[0]])
```

```c
typedef union mylib_key mylib_key;

union mylib_key {
	uint32_t code;
	uint8_t bytes[4];
};

mylib_key mylib_flip(mylib_key k);
```

### Several `extern`s may share a name

**Two `extern`s of one name are two functions exactly when they name two symbols.** A C library's
naming is not sysl's, and a family C spells `_solid`/`_shaded`/`_blended` is one operation with an
option — which a binding may say directly, rather than inventing a sysl name per C symbol:

```sysl
extern "strlen" size(s: *u8) -> usize
extern "strnlen" size(s: *u8, cap: usize) -> usize
```

Which one a call means is decided by its arguments, exactly as for any other
[overloaded name](/reference/declarations/#overloading). Two declarations naming the **same** symbol
are refused: that is one C function claimed at two signatures, and the symbol is what gets emitted,
so both calls would reach the same code with different arguments. Where that is genuinely wanted — a
`void *` interface used at several types — it is written where a reader can see it, by taking the
address and casting it.

An `extern` and a sysl function do not overload each other, in either order: what tells overloads of
an `extern` apart is the symbol each names, and a sysl function declares none.

### `@keeps` — a C function that holds on to a pointer

A sysl function's body says which of its pointer parameters it keeps past the call, and the
compiler refuses the address of a local there
([memory.md § A borrowed pointer cannot escape](/reference/memory/#a-borrowed-pointer-cannot-escape)).
An `extern` has no body to read, so it is answered by **C's own convention: a pointer handed to a C
function is borrowed for the call**. That is true of nearly all of them — `strlen`, `memcpy`,
`write`, `qsort` — and the address of anything may be passed:

```sysl
extern "strlen" c_strlen(s: *u8) -> usize

run() -> usize
    var bytes: [4]u8 = [104, 105, 33, 0]

    c_strlen(&bytes[0])

println(run())
```

```output
3
```

The exception is a C library that **registers** what it is handed — a context pointer for a callback,
a buffer it fills later — and the binding says so, naming the parameters:

```sysl
@keeps(ctx)
extern "lib_register" register(ctx: *int, events: int)

run()
    var count = 0
    register(&count, 1)
```

```error
'register' keeps its parameter 'ctx' (its declaration says '@keeps(ctx)'), and '&count' is the address of a local of 'run'
```

**A `string` handed to a kept parameter carries one count to C**, as
[`into_raw`](#handing-c-an-object-to-hold) does for an object: what C keeps stays alive for as long as
C holds it, however soon the program lets go of its own copy. C hands the count back by answering the
string from an `extern` — an answered string is the caller's, and goes when the caller's reference
does — and one C never hands back is held for the rest of the program. The rule is the same whatever
the string holds: one whose bytes live in the string itself is copied to the heap for C first, and a
literal, whose bytes live in read-only data, needs no count at all. A string lent to a parameter
`@keeps` does not name crosses for the call only, and carries nothing.

**It marks an `extern` function and nothing else**: a sysl body is read for the answer, and a
variable is never called. It names the function's own parameters, each once, and there is no empty
form — an `extern` that keeps nothing says so by not writing it:

```sysl
@keeps(p)
keeper(p: *int) = ()
```

```error
'@keeps(...)' names the parameters a C function holds on to past the call, so it marks an 'extern'
```

```sysl
@keeps(context)
extern "lib_register" register(ctx: *int, events: int)
```

```error
'@keeps' names 'context', which is not a parameter of 'register' — its parameters are 'ctx', 'events'
```

### `@answers` — a C function whose answer points into an argument

What a call answers is followed as well: a sysl function that hands back the address of something
its argument points at is lent for as long as the argument is
([memory.md § Handing it back is not keeping it](/reference/memory/#handing-it-back-is-not-keeping-it)).
An `extern` again has no body to read, and the default is again C's: **a pointer a C function
answers is fresh** — storage the library made, like `opendir`'s stream or `strdup`'s copy, and made
of nothing it was handed. So it may be kept anywhere, whatever was passed to get it:

```sysl
extern "strdup" c_strdup(s: *u8) -> *u8

static var spare: u8 = 0
static var held: *u8 = &spare

run()
    var name: [3]u8 = [104, 105, 0]

    held = c_strdup(&name[0])

run()
println(held[1])
```

```output
105
```

The exception is the family that answers a pointer **into** what it was handed — `strchr`, `strstr`,
`memchr`, `strtok_r`, `fgets`, `getcwd` with a buffer, `memcpy` and `strcpy` answering their
destination — and the binding names the parameters the answer may point into. Its answer is then
followed as the argument is, so keeping it is keeping the argument:

```sysl
@answers(s)
extern "strchr" c_strchr(s: *u8, c: int) -> *u8

static var spare: u8 = 0
static var held: *u8 = &spare

run()
    var bytes: [4]u8 = [104, 105, 33, 0]

    held = c_strchr(&bytes[0], 105)
```

```error
'c_strchr(&bytes[0], 105)' holds the address of a field of 'bytes', a local of 'run', and it is stored in 'held', which outlives 'run'
```

Used inside the frame, the same answer is an ordinary pointer:

```sysl
@answers(s)
extern "strchr" c_strchr(s: *u8, c: int) -> *u8

run() -> u8
    var bytes: [4]u8 = [104, 105, 33, 0]
    val at = c_strchr(&bytes[0], 105)

    at[1]

println(run())
```

```output
33
```

**It marks an `extern` function and nothing else**, as `@keeps` does, and the two may stand on one
declaration: each is held to its own parameters. It names the function's own pointer parameters,
each once, above a function that answers a pointer; there is no empty form:

```sysl
@answers(p)
find(p: *u8) -> *u8 = p
```

```error
'@answers(...)' names the parameters the pointer a C function answers may point into, so it marks an 'extern'
```

```sysl
@answers(n)
extern "memchr" c_memchr(p: *u8, c: int, n: usize) -> *u8
```

```error
'@answers' names 'n', which is 'usize' — an answer points into only what a pointer parameter reaches, so a parameter it names is a pointer
```

```sysl
@answers(s)
extern "strlen" c_strlen(s: *u8) -> usize
```

```error
'@answers' says what the pointer an 'extern' answers may point into, and 'c_strlen' answers 'usize' — only a pointer points into anything
```

**Leaving it off a function that does answer into an argument is the binding's mistake, and nothing
catches it**: the answer is taken to be fresh, and the address of a local can leave its frame inside
it unseen. The standard library's own `memchr`, `memmove`, `getcwd` and directory reading carry it.

### `@returns_twice` — a C function that returns a second time

`setjmp` returns once when it saves the context and again, with the value given to `longjmp`, when
the context is restored. An optimiser that does not know this may keep a value in a register across
the call, move a store past it, or turn the call into a tail call — and the second return then sees
what the first did not. **`@returns_twice` above an `extern` tells the back end**: the declaration
and every call to it carry LLVM's `returns_twice`, and no call to it is a tail call.

**The C functions clang marks by name are marked without being asked**, by the symbol the `extern`
links to: `setjmp`, `_setjmp`, `_setjmpex`, `sigsetjmp`, `__sigsetjmp`, `savectx`, `vfork` and
`getcontext`. The annotation is for any other function with the same behaviour — a library's own
`save_context`, say — and writing it beside one of those names changes nothing.

```sysl
@needs(os)
extern setjmp(env: *u64) -> int

@abandons
@needs(os)
extern longjmp(env: *u64, v: int) -> never

private var env: [64]u64 = [0; 64]
private var count = 0

main()
    val got = setjmp(&env[0])

    println(s"returned $got after $count jumps")

    if got < 2
        count += 1
        longjmp(&env[0], got + 1)
```

```output
returned 0 after 0 jumps
returned 1 after 1 jumps
returned 2 after 2 jumps
```

**What sysl guarantees across the second return is what C does.** Storage the program owns in memory
— module storage, or what a pointer reaches — holds exactly what the last write left. A plain local
that is modified between `setjmp` and `longjmp` is indeterminate when read after the second return,
as C says of a non-`volatile` local; keep such a value in module storage or behind a pointer. The
function that calls `setjmp` is an ordinary function, and is not marked.

The annotation marks a function that can return twice, which only C code does, so it is for an
`extern` and for nothing else:

```sysl
@returns_twice
f() -> int = 1
```

```error
'@returns_twice' says a call may return a second time, as C's setjmp does, and a body the compiler can read has no such return — it marks an 'extern' function
```

## `@export` — a definition C can call

`@export` is `extern` read the other way. An `extern` names a symbol the linker has and states the
signature the other side published; an `@export` publishes a symbol and states the signature C may
call it at. They are spelled alike because they are one mechanism pointing in two directions:

```sysl
extern exit(code: int) -> never

@export
add(a: i32, b: i32) -> i32 = a + b
```

A sysl definition's own symbol is one C cannot spell — it carries its module path, or `$$sysl` in a
file with no `module` header — so two modules may each declare an `init` without colliding, and
neither collides with C's. `@export` publishes a bare, unmangled name beside it — one a C
declaration can spell and a C linker can resolve.

### Naming the symbol

`@export("mylib_add")` publishes it under that name instead, which is the same rename `extern` offers
on the importing side:

```sysl
module mylib

@export("mylib_add")
add(a: i32, b: i32) -> i32 = a + b
```

**This is the form a real C API wants rather than a convenience.** A C library's symbols share a
prefix so that linking two of them is not a coin toss, and the sysl side has a module path doing that
job already. `add` is the name to write inside sysl and `mylib_add` is the name to publish; requiring
the function to be *called* `mylib_add` everywhere inside would be spelling the module path twice.
**A sysl caller is unaffected** — it goes on naming `mylib.add`, and reaches the definition rather
than the published symbol.

`@export` implies C's convention and says nothing about any other, which is `extern`'s rule read the
other way.

### The published symbol is an entry, not a renamed definition

**A rename is not a convention**, and the difference is the whole of what `@export` is for. The
exported symbol is a function of its own: its signature is what the machine's C convention says, and
it reassembles each argument into the shape sysl's own lowering expects before calling the
definition. The definition keeps its mangled name and its own lowering.

None of that is anything to write, and it is worth knowing for three reasons:

- **an aggregate may cross**, which is the type rule below;
- **`&f` on an exported function is that entry's address**, so a C library may be handed the callback
  it asks for — which is what *A function's address* below turns on;
- **a sysl caller pays nothing for it**, since the conversion is only on the path C takes.

It is the foreign *call* path read backwards: a call out to C classifies each argument by the
convention and puts it in the registers named, and an entry in classifies the same way and reads it
back. One classifier answers both directions, so what a binding calls and what it exports cannot
disagree about the same struct.

### Exporting a C runtime name

**A program that exports a name C's runtime owns — `memset`, `memcpy`, `strlen`, `bzero`, `calloc`,
`sqrt` and the rest of what the optimizer may call on its own — is compiled as C's `-fno-builtin`
compiles a translation unit, on every target.** The optimizer recognises a byte loop as the routine
it implements and replaces it with a call to that routine, and the only thing that stops a function
becoming a call to *itself* is its name. The name the optimizer sees is the definition's, never the
symbol the export publishes, so without the rule this `strlen` would compile to a call to `strlen`,
which is this function:

```sysl
import sysl.slices.as_ptr

@export("strlen")
c_strlen(s: *const u8) -> usize
    var n: usize = 0
    while s[n] != 0 do n += 1
    n

val word: [6]u8 = [104, 101, 108, 108, 111, 0]
println(c_strlen(as_ptr(word[..])))
```

```output
5
```

The whole program loses the builtins, not only the exported function, because the loop may sit in a
helper the export calls. A program exporting no such name keeps them all. A freestanding target
already compiles every definition this way, the image supplying the runtime itself.

### What an exported function may be

The boundary is a **facade**: one file whose job is the export surface, where the signatures are
written to be C-shaped on purpose. That is what makes the list below cost so little — every refusal
fires inside a file somebody wrote for this, where the restriction is the point rather than a
surprise.

| refused | because |
|---|---|
| a **generic** | an exported symbol is one function at one signature, so there is no way to say which instantiation the linker holds |
| a **member** | C has no receiver to hand it. The grammar refuses this before any rule here is reached, and says so in as many words: a member takes no annotation at all ([attributes](/reference/attributes/)), so `@test` and `@pure` are as unavailable on a method |
| a **`@ghost`** | it is erased before there is a symbol at all |
| a **`@test`** | only `sysl test` builds one, and an export has to be in the artifact a C project links |
| a symbol that is not a **C identifier** | there would be nothing a C declaration could spell |

**The types are the interesting rule, and it asks what C can *declare*.** A scalar, a `*T` and a
function pointer cross as themselves. So does a **struct** built out of those, and a **simple enum**,
which is its underlying integer and nothing else — the exported symbol is an entry lowered under the
machine's C convention, so an aggregate is handed over where C looks for it.

What is refused is what C has no declaration for whatever convention is applied: a slice or a
`string`, which is two words with a length in the second; a `&T` or a `weak`, which is a counted box
whose header C would have to know the layout of; a trait object, which is a value and a method table
together; a data enum, which is a tag beside a union sysl laid out rather than the shape a C union
has; and a bare array as a parameter or result, which C decays to a pointer and has no by-value
prototype for.

```sysl
module mylib

@export
sum(xs: []i32) -> i32 = 0
```

```error
'xs' of the exported 'mylib.sum' is []int, which C has no way to spell — an exported function takes an integer, a float, a 'bool', a 'char', a pointer, a function pointer, a simple enum, or a struct built out of those. A slice is an address and a length, so C takes them as two parameters — a pointer and a 'usize' — which is the shape its own string and buffer functions already have
```

**An aggregate is asked about its fields**, which is what keeps those two lists apart: a struct of
scalars is a struct C declares, and a struct with a `&T` in it is a counted box with a coat on. The
refusal names the *field*, since the declaration being read does not mention it:

```sysl
module mylib

struct Node
    x: i32

struct P
    x: i32
    n: &Node

@export
f(p: P) -> i32 = p.x
```

```error
'n' of mylib.P is &mylib.Node, which is what C has no declaration for — the aggregate around it is fine
```

Recurring is also why nothing here says who owns what: every type reaching the boundary is plain
data, so no count crosses it in either direction.

Every refusal names the shape to write instead, because there always is one — a slice becomes the
pointer and length C's own buffer functions already take, an array becomes a struct holding it. That
is what makes the boundary writable rather than merely restricted.

### A trap inside an export

**A check that fails inside an exported function ends the process, and nothing after it runs** —
except an allocation refused inside one marked `@out_of_memory(value)`, which answers the value
([below](#an-export-that-answers-out-of-memory)). A bounds check, an overflow check in a debug build, a `require` or other contract, an index past a
container's count and `trap()` all stop exactly as they do in a sysl program
([errors](/reference/errors/#what-stopping-looks-like)): the line the check reports goes to standard
error, C's open output streams are flushed, and the trap instruction ends the process — status 133
in a shell on AArch64, where the instruction raises SIGTRAP, and 132 on x86-64, where `ud2` raises
SIGILL. Nothing is unwound: the statement of the C caller after the call never runs, no `defer` of
the sysl frames between runs, a C frame sitting between two of them (a callback that calls back in)
is never returned to, and no `atexit` handler runs. Since the stop is the process's, it is the same
whether the C project linked the `build-c` archive statically, made a shared library of it, or
opened the one `sysl build-c --shared` links:

```c
#include <stdio.h>
#include "libmylib.a.h"

int main(void) {
    printf("before\n");          /* printed: the trap flushes stdout first */
    mylib_lookup(5);             /* an index past the end: the process ends here */
    printf("after\n");           /* never runs */
}
```

**A C program that defines `sysl_trap` itself replaces the report, not the stop**
([`sysl_trap`](/reference/errors/#reporting-a-failure-to-an-embedder-sysl_trap)). Its definition is
called with the failure in place of the default line, and when it returns the check traps as it
would have, so an embedder may log a failure its own way but cannot make the export return. The
older `sysl_bounds_fail` does the same for the bounds and overflow forms. A host's definition
replaces the hook of an archive it links, statically or as a shared library it made of the archive,
but never the one inside a library `sysl build-c --shared` linked, which offers the loader only its
module's exports; such a library hears its failures by exporting `sysl_trap` itself. An overflow
wraps rather than trapping in a release build, so there the export returns the wrapped answer like
any other.

`panic` and the forcing members built on it (`unwrap`, `expect`, `assert`) end the process the way
they end a program: their line goes to standard error and the process aborts, SIGABRT, status 134.
`abort` runs no `atexit` handler either, so the caller's handlers, which a panic has no reason to
trust, are never run against the state it reported.

### An export that answers out of memory

**`@out_of_memory(value)` beside an `@export` makes an allocation refused anywhere inside the call
into `value` for its C caller**, where everywhere else a refused allocation traps
([memory](/reference/memory/#an-allocation-that-may-fail)). A C API that promises an out-of-memory
status writes it once, on the export, rather than reaching for a `try_` form at every allocation the
call can reach. That includes the allocations no `try_` form exists for: a string's copy, an
interpolation, a `to_string`, a derived `clone`, a `Map` growing, and building the error value
itself:

```sysl
import sysl.buf.{Buf, buf}

struct Table
    name: string

impl Drop for Table
    drop(self)
        println("dropped", self.name)

@export("table_open")
@out_of_memory(-2001)
table_open(rows: u64) -> i32
    val t: &Table = Table("orders")

    defer println("deferred")

    var b: Buf[u64] = buf()

    b.reserve(usize(rows))
    b.push(rows)
    i32(b.len())

extern "table_open" c_table_open(rows: u64) -> i32

println(c_table_open(4))
println(c_table_open(u64(1) << 61))
```

```output
deferred
dropped orders
1
deferred
dropped orders
-2001
```

The `extern` of the export's own symbol is how a sysl program calls it the way C does. The second
call asks for more than a `usize` can count, so the heap is never asked; a heap that answers null
(libc's `malloc`, or the pair a manifest names) is refused the same way.

**The call is unwound by returning, not by jumping.** Every frame between the refused allocation
and the export ends the way a failing `return` ends it. Its `defer`s run. Its `errdefer`s run, except
one that binds the error (`errdefer e -> …`): the function is not returning an error, so there is
nothing to bind. Its destructors run, and everything it owns is given back, last made first. So
nothing it made stays allocated, and a lock taken with `Mutex.with` is released by that member's own
`defer`. The lock is not poisoned: the next call takes it as if the last one had returned.

What the call wrote before the refusal to storage that outlives it stays written: module storage,
what the caller's pointers reach, a structure updated halfway. That is the guarantee Rust's
`catch_unwind` gives, no leak and no dangling reference, not a transaction. An export that must
leave its state as it found it builds the new state aside and links it in last.

**The value is an expression of the export's result type, over its parameters**, held to
`@no_alloc`, since there is no memory left to make anything with. It may call a `@no_alloc` function,
and that function is where a C API's error out-parameter is filled:

```sysl
@export("open_db")
@out_of_memory(i32((5).to_string().len))
open_db(path: *u8) -> i32 = 0

println(open_db(null))
```

```error
'open_db''s '@out_of_memory' value is answered when an allocation has just been refused, so it may make nothing on the heap
```

A function C's caller cannot read a value from is refused it: one whose result is not written, or is
nothing, and any function that is not an `@export`. A sysl caller of a function that may run out of
memory uses the `try_` forms and reads the `AllocError` itself.

**The boundary is the export's thunk, and it is per thread.** Each thread keeps one word,
`sysl_oom_state`, in the library's C (`sys/oom.c`). The word holds twice the number of answering
exports the thread is inside, plus one while a refusal is being carried out to the nearest of them.
A refusal where none is open traps exactly as it always did. That covers:

- the export's function called from sysl by name rather than through its symbol: a sysl call does
  not go through the thunk;
- a thread started inside the call: every thread starts outside every boundary;
- a fiber started inside it (`sysl.fiber`): its frames are not the caller's;
- a sysl function C calls back from inside it. Around a call into C the count is hidden, since the C
  frames in between could not be unwound by returning. An `@export` that C calls from inside is a
  boundary of its own if it is marked, and traps if it is not;
- an `async` body: its way out is its task's;
- an allocation refused while a way out is already running, as in a `defer` that allocates.

```sysl
import sysl.buf.{Buf, buf}

@export("count_rows")
@out_of_memory(-1)
count_rows(rows: u64) -> i32
    var b: Buf[u64] = buf()

    b.reserve(usize(rows))
    i32(b.len())

println("before")
println(count_rows(u64(1) << 61))
```

```output trap
before
```

**A [variadic export](#a-variadic-export) answers the same way.** It has no thunk, so its definition
counts itself in where C calls it, and each of its returns answers the value where an allocation
was refused. Called from sysl by name it is outside the boundary like any other export's function, in whichever
package it is defined; those are the only two ways in, since a variadic function's address cannot be
taken.

**A build with no such export is lowered exactly as before**, byte for byte. A build with one pays
only in what an answering export can reach. After each call that can reach an allocation there is a
load of the word and a branch. Around each call into C, the word is saved, zeroed and put back. Each
allocation gets one more branch on its refused edge. The standard module is built in its unwinding
form, keyed apart from the ordinary one, since any of its bodies may be reached. On a hosted target
the word is thread-local. On a freestanding one it is one word for the image, so a kernel that
switches tasks inside such an export saves and restores it with the rest of a task's state. Nothing
needs an unwinder, `setjmp` or a landing pad, so `thumb-freestanding` and `wasm32` builds lower it
the same way.

### A variadic export

**An exported function may end in `...`**, which is what a C library written in sysl needs to define
`printf`, `open(path, flags, ...)`, `fcntl` or `execl`. The body reads the tail exactly as any
[variadic sysl definition](#variadic-functions) does, and the header declares it with C's own ellipsis:

```sysl build=c
module mylib

import sysl.c.{va_arg, va_end, va_start}

@export("mylib_sum")
sum(n: i32, ...) -> i32
    var ap: va_list

    va_start(ap)

    var total: i32 = 0

    for i in 0..<n do total += va_arg(ap)

    va_end(ap)

    total
end sum
```

```c
int32_t mylib_sum(int32_t n, ...);
```

**What arrives in the tail is what C's default argument promotions make of it**, and they are the
same under every prototype: an integer narrower than `int` arrives as an `int`, and a `float` as a
`double`. A sysl caller widens its tail the same way, so `va_arg` already reads only promoted types
and refuses a narrow one with the type to read instead:

```sysl
module mylib

import sysl.c.{va_arg, va_end, va_start}

@export
first(n: i32, ...) -> f32
    var ap: va_list

    va_start(ap)

    val x: f32 = va_arg(ap)

    va_end(ap)

    x
end first
```

```error
a variadic argument is promoted to double, so it cannot be read as f32 — read it as 'real' and convert
```

**Its named parameters and its result are scalars, pointers and simple enums.** An ordinary export's
symbol is the entry described above, which gathers each argument out of the registers C put it in and
then calls the definition. A variadic one cannot be such an entry, because no function can hand on a
C tail it was given — so the definition itself is the symbol, and an aggregate, which only the entry
could have gathered, is refused:

```sysl
module mylib

struct Pair
    a: i32
    b: i32

@export
log(p: Pair, ...) -> i32 = p.a
```

```error
'p' of the variadic export 'mylib.log' is mylib.Pair, an aggregate — a variadic export is the definition itself, with no thunk in front of it to gather an aggregate out of the registers C spread it across, because no function can hand on a C tail it was given. Take a pointer to it
```

The `v` twin is the other half, and an export may be that too: a [`va_list`
parameter](#handing-a-walk-on) is received as C passes one, so a C caller hands it its own `va_list`
and the header includes `<stdarg.h>` to spell it:

```sysl build=c
module mylib

import sysl.c.va_arg

@export("mylib_vsum")
vsum(n: i32, ap: va_list) -> i32
    var total: i32 = 0

    for i in 0..<n do total += va_arg(ap)

    total
```

```c
int32_t mylib_vsum(int32_t n, va_list ap);
```

### A private export

`private` is **not** on that list. It is a promise about the sysl *name* — no other file may call
it — and `@export` is one about a *symbol*, so the two say different things and both may be written.
The definition stays file-private; the entry C calls is published **hidden**:

```sysl
@export("twice_c")
private twice(x: i32) -> i32 = x * 2

println(twice(21))
```

```output
42
```

Hidden is exactly what an entry nobody outside the image may call wants. Every object linked into
the image resolves it — [module `asm`](/reference/inline-assembly/#assembly-at-the-top-of-a-file)
calling a kernel's thread entry, a package's own C calling back into it — and a shared library built
from the image does not offer it to a loader, so nothing outside can bind to it or interpose on it.
Two consequences follow:

- **The generated header leaves it out.** A header is the API a C project is handed, and a private
  export is not part of one.
- **A symbol a loader looks up by name has to be public.** `SDL_main`, a JNI entry and anything
  `dlsym` asks for are found in the dynamic symbol table, which is precisely where a hidden symbol is
  not.

### A weak export

`weak` after the symbol — or alone, `@export(weak)`, for the function's own name — publishes the
entry as a **default**: a weak definition (ELF `W`, Mach-O `weak external`) that a strong definition
of the same symbol anywhere in the link replaces, with no duplicate-symbol error. It is how a C
library's operating-system stubs are written — `open`, `write`, `sbrk` answering -1, newlib's model —
so that a board replaces them one at a time, in sysl or in its own C:

```sysl
// What a C library package carries: the default.
@export("board_write", weak)
stub_write(n: i32) -> i32 = -1

// What a board supplies: the definition the link keeps.
@export("board_write")
uart_write(n: i32) -> i32 = n

extern "board_write" c_write(n: i32) -> i32

println(c_write(5))
```

```output
5
```

Where the weak export and the strong one are in the same compilation, as here, only the strong one is
emitted under the symbol; elsewhere — a package's own C, an artifact built separately — both are, and
the linker keeps the strong one. A static linker does not pull an archive member in **to replace** a
weak definition it already has, so a strong definition in a board's C is kept where something else in
that file is already linked — its startup code, a function the board's sysl calls.

`weak` is about a function's definition and nothing else, so three things are refused:

- **The entry.** `main` is where the image starts, and a weak one is a default any other `main` in the
  link replaces — the program would begin somewhere nobody wrote.
- **Two defaults of one symbol** with no strong definition beside them: which one the link keeps is
  the order it reads them in.
- **`weak` on exported storage, a struct or a type**, none of which is a definition a strong one
  replaces.

```sysl
@export("main", weak)
start() -> i32 = 0
```

```error
the entry point cannot be exported 'weak'
```

### Exported storage

[An `extern` reads a variable](#an-extern-also-declares-a-variable) C laid down; `@export` above a
module `var` or `val` lays one down for C. It is the half of a C library's interface that is not
calls — `errno`, `environ`, `stdin`, `optarg` are objects, and a C library written in sysl has to
define them:

```sysl build=c
module mylib

@export
var errno: i32 = 0

@export("mylib_version")
val version: u32 = 0x0102

@export
var scratch: [64]u8

@export("mylib_fail")
fail(code: i32) -> i32
    errno = code
    -1
```

**The symbol is the storage**, a C data object rather than an entry in front of one: a `var` with a
value lands in `.data`, a `var` with none starts at its type's zero in `.bss`, and a `val` is
read-only data. There is no thunk to stand between, since an object has no calling convention, so
`fail` above writes the very `errno` a C caller reads afterwards. The header `build-c` writes
declares each one as C would, a `val` as `const`:

```c
extern int32_t errno;
extern uint32_t const mylib_version;
extern uint8_t scratch[64];

int32_t mylib_fail(int32_t code);
```

**An `extern` naming the symbol elsewhere in the program is the same object.** A module that reads
`errno` through `extern errno: i32` and the module that exports it link to one definition, as
[a module may supply another module's `extern`](#a-module-may-supply-another-modules-extern)
function:

```sysl
@export("tally")
static var count: i32 = 0

extern "tally" seen: i32

count += 3
println(seen)
```

```output
3
```

In the file a program starts in, a top-level binding is the body's local, and `static` hands it
back to the module, as it does for every other binding there. A local has no symbol to publish — it
is a new object on every call:

```sysl
f() -> i32
    @export
    var n: i32 = 0
    n

println(f())
```

```error
'n' is a local, so it cannot be exported
```

**What it may hold is what an exported function may take, and an array too.** C declares an array
*object* as readily as a struct, `extern uint8_t scratch[64];`, though it has no prototype passing
one by value — so the rule a struct's field is held to is the rule here:

```sysl
module mylib

@export
val banner: string = "hello"
```

```error
'mylib.banner' is exported as string, which C has no way to spell — exported storage is an integer, a float, a 'bool', a 'char', a pointer, a function pointer, a simple enum, or an array or struct built out of those
```

**Its value has to be [constant data](#what-constant-data-is), on every build.** A C program may
read the object from a static initializer of its own, or from a constructor that runs before the
archive's, so a value filled by code is one C can find unfilled — and on a bare machine nothing
fills it at all. Leaving the value off starts it at zero, which is constant data:

```sysl
module mylib

var seed: i32 = 7

counter() -> i32 = seed

@export
var start: i32 = counter()
```

```error
'mylib.start' is exported, so C may read it before anything of this program has run
```

The rest is the function's rules over again. The symbol is a C identifier — the declared name, or
the one the attribute names. **A `private` one is published hidden** and left out of the header, as
[a private export](#a-private-export) is. **A `@thread_local` one is a thread-local symbol** — C's
`errno` is one in every real C library — declared `SYSL_THREAD_LOCAL` in the header, a macro the
header defines as `_Thread_local` for C and `thread_local` for C++; a target with no thread-local
storage refuses `@thread_local` whether or not it is exported, and a bare AArch64 machine has it once
its manifest names the thread pointer
([`codegen.thread_pointer`](/reference/attributes/#thread_local)). **A
[`@per_cpu`](/reference/attributes/#per_cpu--one-copy-per-processor-core) one is refused**: a symbol names one object, and per-core
storage is a copy per core, so the only thing the symbol could name is the `.percpu` image no core
reads or writes — a function C calls is how it reaches this core's copy:

```sysl
@export
@per_cpu
static var ticks: u64 = 0
```

```error
'@export' publishes one object under a C symbol, and '@per_cpu' storage is one copy per processor core
```

Two exports of one symbol, whether objects or a function and an object, are refused as two
definitions of one symbol.

### Module storage, and who fills it

Module storage is filled before a program's own statements run, and **a C project supplies its own
`main`** — so nothing an archive holds is going to run on the way in. That is a real problem and it
has a real answer: the archive registers a **constructor** on the platform's own pre-`main` list, and
the storage is filled before any exported function can be called.

```sysl build=c
module mylib

import sysl.buf.{Buf, buf}

val squares: Buf[i32] = fill()

fill() -> Buf[i32]
    var b: Buf[i32] = buf()

    for i in 1..<4
        b.push(i32(i) * i32(i))

    b

@export("mylib_count")
count() -> i32 = i32(squares.len())

@export("mylib_at")
at(i: i32) -> i32 = squares[i]
```

A C project linking that archive sees `3`, `1`, `4`, `9`. Nothing in the sysl says where the filling
happens, and nothing needs to — the constructor is `@llvm.global_ctors`, which becomes `.init_array`
on ELF, `__mod_init_func` on Mach-O and `.CRT$XCU` on COFF. A `.so` loaded with `dlopen` runs it at
load, which is what makes this work on Android.

**Which build fills it is the whole rule, and there are two of them:**

| build | who fills the module storage |
|---|---|
| `sysl build`, `sysl test` | its own entry point, before the first statement — a library's storage included, since a library joins the program as source |
| `sysl build-c` | a constructor the platform runs before the C project's `main` |
| `sysl build-c --shared` | the same constructor, run by the loader when the library is opened |

**A `val` whose initializer is constant data is not in the question at all**, because nothing runs to
fill it — the constant is written straight into the object file, which is the rule C already has for
a static-storage initializer:

```sysl
module mylib

val start: i32 = 7

@export
begin() -> i32 = start
```

A `const` has no storage at all and never arises.

#### What constant data is

**An initializer is constant data when every scalar in it is a constant expression** — the same
expressions a `const` may be written as ([modules § const](/reference/modules/)): a literal, a
`const`, a conversion, a unary `-`, `!` or `~`, or an arithmetic, bitwise, shift, comparison or
logical operator over those — **and the arrays, structs and enum variants that are built from them,
at any depth.** A variant's fields are written into its payload where a construction stores them, so
one carrying a string, or a bitfield struct, stays code. A pointer written as `ptr_cast` of such an integer is one too. The compiler
works the value out and the object file carries it, so nothing runs to fill the storage:

```sysl build=c target=thumbv7em-freestanding
module mylib

const SCALE: i32 = 1 << 4

struct Q31
    raw: i32

val gain: Q31 = Q31(i32(0.6 * 2147483648.0))
val taps: [3]i32 = [SCALE, -(SCALE / 2), ~0]
val rate: f64 = 48000.0 / 3.0

@export
begin() -> i32 = gain.raw + taps[0] + i32(rate)
```

**The address of module storage is constant data too** — of a `var`, a `val` or an `extern`
variable, and of an element or a field inside one at an index the compiler can fold. C's
`FILE *stdout = &files[1]` is not a value anybody computes: it is a relocation, which the linker
fills in, so the object file carries it and nothing runs — on a bare machine as anywhere:

```sysl build=c target=aarch64-freestanding
module mylib

struct File
    fd: i32
    flags: u32

var files: [3]File = [File(0, 0), File(1, 0), File(2, 0)]

@export
val stdout: *File = &files[1]

val stdout_flags: *u32 = &files[1].flags

@export
fd_of_stdout() -> i32 = stdout.fd + i32(*stdout_flags)
```

Three addresses are not constants, and storage holding one stays code, filled before the program's
statements like any other computed initializer: the address of `@thread_local` or `@per_cpu`
storage, which is a different one on every thread or core; an element of a view or through a pointer
whose value is not a constant device address, which is a load before it is an address — an [`embed`](/reference/arrays/#a-files-bytes-embedded)
included, which is a view, though the bytes it views are data; and an index the array does not have,
which would trap where it ran — so it is left to run, and trap, as it would have.

**A `c"…"` literal is constant data**: it is the address of the literal's bytes in read-only data,
a relocation like `&files[1]`. C's `char *tzname[2] = {"UTC", "UTC"};` is therefore written as it
reads, bare, in an array or in a struct constructor, exported or not. It is the same data where a
[`*nonnull u8`](/reference/memory/#nonnull-t--a-pointer-that-is-never-null) is wanted, the type
promising what an address already is:

```sysl build=c target=thumbv7em-freestanding
module mylib

@export("tzname")
var tzname: [2]*u8 = [c"UTC", c"UTC"]

@export("zone")
val zone: *u8 = c"UTC"

val names: [2]*nonnull u8 = [c"UTC", c"GMT"]

@export
second_name() -> *nonnull u8 = names[1]
```

**Four more things are constant data, all at any depth:**

- **A read of a module `val` whose own initializer is constant data** is that value, as a `const`'s
  name is — whatever order the two are declared in. `[ZERO; 4]` over `val ZERO: P = P(0)` is laid
  down exactly as `[P(0); 4]` is.
- **A trait object over the address of module storage** is two addresses, the object's and its type's
  table for the trait, and the linker fills in both.
- **A variant carrying such an address** — `Some(&target)`, or a trait object — has the address
  written into its payload, a relocation like any other. The linker fills a whole word, so an address
  is laid down where it starts a payload unit as wide as a pointer; a payload whose units are wider
  (an `Option` of a struct holding a `u64` beside the pointer, on a 32-bit target) stays code.
- **A function's address, and a `const` function's answer holding these addresses.** `&setup` is a
  relocation like `&bus`, and a [`const` function](/reference/declarations/) handed them, or taking
  them itself, may store them in what it answers: C's `static Display oled = { &bus, setup };`.
  Calling through the stored pointer is what runs when the program does.

```sysl build=c target=thumbv7em-freestanding
module mylib

trait Ring
    ring(self) -> u32

struct Bell
    n: u32

impl Ring for Bell
    ring(self) -> u32 = self.n

struct P
    v: u32

val ZERO: P = P(0)

var table: [4]P = [ZERO; 4]
var bell: Bell = Bell(7)
var target: u32 = 5
var current: *Ring = &bell
var chosen: Option[*u32] = Some(&target)

@export
total() -> u32 = table[1].v + current.ring() + *chosen.unwrap()
```

A display driver's constructor is the usual shape — the bus it talks over and the C setup function
for its chip, both stored, neither called until the program runs:

```sysl build=c target=thumbv7em-freestanding
module mylib

type Setup = *extern(*u32, u32) -> unit

extern "chip_setup" chip_setup(state: *u32, n: u32)

struct Bus
    address: u8

struct Display
    state: [4]u32
    bus: *Bus
    setup: Setup

    begin(*self) = (self.setup)(&self.state[0], u32(self.bus.address))

const display(bus: *Bus, setup: Setup) -> Display = Display([0; 4], bus, setup)

var bus: Bus = Bus(0x3c)
var oled: Display = display(&bus, &chip_setup)

@export
start() = oled.begin()
```

**A `val` holding a device address is that address, too**, where another initializer names it, and
so is a place reached through it: `&PAIR.b` is `PAIR`'s address plus the field's offset, and an
element at an index the compiler can fold is that many elements further on. A board names its
fixed-address hardware once and builds the rest from the name:

```sysl build=c target=thumbv7em-freestanding
module mylib

import sysl.raw.ptr_cast

struct Ring
    head: u32
    tail: u32
    slots: [8]u32

const AT: usize = 0x3000_0000

val RING: *Ring = ptr_cast(AT)

var current: *Ring = RING
var tail: *u32 = &RING.tail
var third: *u32 = &RING.slots[2]

@export
peek() -> u32 = current.head + *tail + *third
```

A `val` that reads another reading it back is no constant at all, and is refused where the cycle
closes, as computed storage is:

```sysl
struct P
    v: u32

static val A: P = B
static val B: P = A

println(A.v)
```

```error
'A' cannot be initialized: its value needs 'B', whose value needs 'A' — computed module storage runs once before anything else does, so what it needs has to be settled first
```

**A call is constant data when the compiler can run it while compiling**: its arguments are
constant, and its body — and everything it calls — holds only what exists while compiling. No mark
is needed; a [`const` function](/reference/declarations/#a-const-function-runs-while-compiling) is
one that promises it. A call that reaches storage filled at run time, I/O or the heap is module
storage — `val start: i32 = counter()` below is storage because `counter` reads a `var`.

**A member is called while compiling exactly as a free function is**, whether its type is generic or
not and whether it is written in the struct's body or in an `impl`. A constructor a type supplies is
the usual case, and on a freestanding target the storage it fills is laid down like any other:

```sysl build=c target=thumbv7em-freestanding
module mylib

struct Uart
    base: usize
    baud: u32
    const new(base: usize, baud: u32) -> Uart = Uart(base, baud)

impl Uart
    const divisor(self, clock: u32) -> u32 = clock / (16 * self.baud)

var console: Uart = Uart.new(0x4000_c000, 115200)
val divisor: u32 = Uart.new(0x4000_c000, 115200).divisor(48_000_000)

@export
baud() -> u32 = console.baud + divisor
```

**The value laid down is the value the same initializer computes at run time, and where the two
could differ it is not laid down.** An integer operation whose result its type does not hold, a
division by zero, a shift by the operand's width or more: each of these leaves the initializer as code, run before the program's
statements like any other computed one — so on a freestanding archive it is refused below rather
than given a value the program would never have computed. (Arithmetic written out of literals alone
never gets this far: [it is exact](/reference/types/#arithmetic-over-literals-is-exact), and one
whose value does not fit, or that divides by a literal zero, is refused.) A `f32` is rounded after every operation,
as the machine rounds it, so `val g: f32 = 16777216.0 + 1.0 + 1.0` holds `16777216`.

**A conversion to a constrained type is constant data when what it converts is.** A `new` type, or
any subtype with no range, checks nothing, so `PhysAddr(0)` over `type PhysAddr = new u64` is the
constant `0` — alone, or as the fields of a struct built from such conversions. A range is checked
while compiling: a value it admits is laid down, and one it does not is refused before anything runs
(*"200 is not a value 'Age' admits"*). A `where` predicate is a function, so storage behind one stays
code, filled and checked before the program's statements.

**A struct with an `invariant` is constant data when its fields are and its clauses hold.** The
clauses are run while compiling over the fields the construction names, so `var sink = Sink([0; 16],
0, 16)` over a `Sink` with `invariant len <= cap` is laid down with no check left for startup; a
construction the clauses do not hold for is refused, and clauses that cannot be run — they read a
module `var` — leave the storage code. Storage that starts at a zero its clauses hold for is zeroed
storage. [Struct invariants](/reference/errors/#a-module-value-built-from-constants-is-checked-while-compiling)
has the rules.

#### The one case with nowhere to fill

**A freestanding target has no loader.** Nothing walks `.init_array` on bare metal unless the image's
own start-up calls `__libc_init_array` — newlib's does, and a hand-written reset vector may not — so
a constructor emitted there would be a function nobody calls, and the storage would read whatever the
image left. That is a silent wrong answer rather than a link error, so it is refused instead, and the
walk is transitive:

```sysl build=c target=thumbv7em-freestanding
module mylib

var seed: i32 = 7

counter() -> i32 = seed

val start: i32 = counter()

@export
begin() -> i32 = start
```

```error
'mylib.begin' is exported and reaches 'mylib.start', which is module storage an initializer fills before the program's own statements run. This artifact has no entry point to fill it in, and 'thumbv7em-freestanding' is freestanding — there is no loader to run a constructor either, so the function would read whatever the image left. Build for a hosted target, where the storage is filled before any export can run, or make the initializer constant data, which is laid straight into the object file
```

`build=c` on that block is not decoration: the refusal is a property of the artifact a **C project**
links, and the same program built for the same machine as an ordinary program compiles, because a
program has an entry point to fill the storage in. The refusal goes on to say why each piece of
storage it names is not constant data — here, that `counter()` reads `seed`, a `var` whose value is
whatever the program last wrote to it.

**A hosted build says the same thing as a warning**, so that `sysl test .` on a laptop finds what only
a board build would otherwise refuse. It warns exactly where a bare-metal build of the same package
would refuse, at the same function and naming the same storage and reasons:

- an export reaching computed storage, which a freestanding C archive of the package refuses — except
  a C runtime whose start file calls `sysl_init_modules`;
- each way into a bare image whose block names an entry other than `main` (`targets.<machine>.entry`),
  which that image refuses;
- nothing in a program with a `main` of its own, since a bare image runs `main` and `main` fills the
  storage first.

It is not said for a package that cannot reach a bare machine: a manifest whose `requires` names `os`
or `posix`, one that names its targets (`default` and the blocks) and names only hosted ones, and a
loose file with no `package` block. An export in a module marked `@requires(os)` is passed over too.

### What the compiler hands the C project

`sysl build-c` writes a **static archive** and a **C header** beside it:

```text
$ sysl build-c mylib -o libmylib.a
wrote libmylib.a
wrote libmylib.a.h
```

The header is a translation of the exported signatures and holds no decisions of its own:

```c
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

int32_t mylib_add(int32_t a, int32_t b);

#ifdef __cplusplus
}
#endif
```

It uses `<stdint.h>`'s fixed-width names because sysl's integers say what they *are* where C's say
what they are *at least*: an `i32` is `int32_t`, and writing it `int` would be right on every machine
anyone is likely to use and wrong as a claim. A `char` is a Unicode scalar value and becomes
`uint32_t`, never C's `char`, which would be wrong by a factor of four. The header assumes **C99, or
any C++**, which is what those three includes already needed.

The one fact a type name cannot carry across is divergence, since `never` and `unit` both spell as
`void`. A function returning `never` is therefore annotated:

```c
#ifndef SYSL_NORETURN
#if defined(__cplusplus) && __cplusplus >= 201103L
#define SYSL_NORETURN [[noreturn]]
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define SYSL_NORETURN _Noreturn
#else
#define SYSL_NORETURN
#endif
#endif

SYSL_NORETURN void mylib_spin(void);
```

A macro rather than the keyword, because the header serves both languages and `_Noreturn` is not
valid C++; an older compiler gets the empty definition, which is a weaker declaration rather than one
it refuses. The block appears only in a header that has something diverging in it. What it buys the
caller is real: code after the call is dead, and a path ending in it needs no return value.

### Naming a struct in the header

A struct an exported signature reaches is **defined** in the header as well as named, since a
prototype mentioning an `Id` is useless to a consumer that has not been told what one is. Left alone
its name is derived from the module path — `mylib_Id` here, and `sh_sysl_box2d_c_Id` in a package —
which makes it the one name in the file nobody chose. `@export` above the struct chooses it, exactly
as it names a function's symbol:

```sysl
module mylib

@export("mylib_vec2")
struct Vec2
    x: i32
    y: i32

@export("mylib_add_vec")
add(a: Vec2, b: Vec2) -> Vec2 = Vec2(a.x + b.x, a.y + b.y)

val v = add(Vec2(1, 2), Vec2(10, 20))

println(v.x, v.y)
```

```output
11 22
```

A sysl caller is unaffected by either name, exactly as it is by a function's symbol — it goes on
writing `Vec2` and `add`. What the two attributes decide is what the header says:

```c
typedef struct mylib_vec2 mylib_vec2;

struct mylib_vec2 {
	int32_t x;
	int32_t y;
};

mylib_vec2 mylib_add_vec(mylib_vec2 a, mylib_vec2 b);
```

The header names every struct and union this way before it defines any, so a struct may point to itself, or
two to each other: a `next: *Node` in `Node` is `mylib_Node * next;`. The definitions follow, a struct after
those it holds. C has no array of a struct it has not finished reading, so a `*[4]Node` in `Node` is a
pointer to the first element, `mylib_Node /* [4]mylib.Node */ * kids;`. A tuple's parts, which sysl numbers,
are `_0`, `_1` and so on.

Written bare, `@export` gives the `typedef` the **declared** name — `Vec2` — which is the reading it
already has on a function. It composes with [`@packed` and `@align(n)`](/reference/attributes/),
which are three facts about one struct, and it is what a binding mirroring a C library wants: that
library's own type names rather than tidier derived ones.

**The derived name was buying uniqueness and a chosen one is a claim**, so the claim is checked. Two
things in one header answering to one name are refused — and **a function's symbol counts**, because
at file scope C puts a `typedef` name and a function name in one namespace where sysl has two:

```sysl
module mylib

@export("handle")
struct H
    x: i32

@export("handle")
make(n: i32) -> H = H(n)
```

```error
'handle' is the C name of the function 'mylib.make' and the type 'mylib.H' — a header declares both in one namespace
```

A **generic** struct is refused for the reason a generic function is, one step shorter: every
instantiation is a struct of its own, so one written name would be claimed by all of them at once.

```sysl
module mylib

@export("Box")
struct Box[T]
    v: T
```

```error
a header names one type at one shape, so 'mylib.Box' cannot be generic
```

A **`private`** struct is refused. A `typedef` has no linkage, so the only thing its name could do
is stand in a header — and a header declares only public exports, and a public declaration may not
name a type less visible than itself. A private struct appears in no signature a header carries, so
there is no name in one for it to take.

```sysl
module mylib

@export("mylib_id")
private struct Id
    index1: i32
```

```error
'mylib.Id' is private, and a header declares only public exports, none of which may name it
```

**The chosen name reaches the header and nothing else.** The emitted aggregate keeps its mangled
name, and C links nothing on a type name — which is what makes this a spelling an author may decide
rather than a fact anything else depends on.

### A struct's layout in the header

A `@packed` or `@align(n)` struct is declared with its layout, since without it C would lay the type
out its own way — a packed `u8` and `u32` is five bytes in sysl and eight in plain C, and every field
after the first would be read from the wrong place:

```sysl
module mylib

@packed
@export("wire_hdr")
struct WireHdr
    tag: u8
    len: u32

@align(16)
@export("slot")
struct Slot
    x: u8

@export("mylib_send")
send(h: WireHdr, s: *Slot) -> u32 = h.len

println(sizeof(WireHdr), alignof(WireHdr), offsetof(WireHdr, len), sizeof(Slot), alignof(Slot))
```

```output
5 1 1 16 16
```

```c
typedef struct wire_hdr wire_hdr;
typedef struct slot slot;

SYSL_PACK_PUSH
struct SYSL_PACKED wire_hdr {
	uint8_t tag;
	uint32_t len;
};
SYSL_PACK_POP

struct SYSL_ALIGNED(16) slot {
	uint8_t x;
};
```

The three macros are defined once at the top of a header that needs them: clang and gcc get
`__attribute__((packed))` and `__attribute__((aligned(n)))` and an empty pragma pair, MSVC gets
`#pragma pack(push, 1)` / `pop` around the definition and `__declspec(align(n))`. A struct holding one
of these as a field, or an array of them, needs nothing more — its layout follows from the member's.

Six cases need a word each:

- **An integer a `@packed` struct holds in fewer bytes than C would is written as those bytes.** sysl
  packs a `u24` into three bytes; C's `unsigned _BitInt(24)` takes four in a packed struct as anywhere
  else. So `b: u24` is `/* u24 */ uint8_t b[3];`, in the machine's byte order, and every field after it is
  where sysl put it. An element of an array takes its whole room in both, so `[2]u24` stays
  `unsigned _BitInt(24) b[2]`, and so does the integer in a struct that is not packed.
- **A bitfield struct is the one integer it is stored as**, a `uint8_t` array where that width has no
  C name, under a comment per field saying which bits it holds (`/* b: bits 3..7 */`). It is never a
  C bitfield struct, whose allocation unit is the C compiler's choice. A struct whose fields are
  written as C's — `mode: u3 in u32` — is laid out by that choice instead
  ([attributes](/reference/attributes/)); this release writes it into the header as an incomplete
  type, reached through a pointer.
- **`@byte_order` has no C spelling.** The layout is the same, but each integer's bytes are in the
  declared order rather than the machine's, so the header says so in a comment above the struct
  and the C side swaps a field where the orders differ.
- **A `@packed` struct holding a field of an `@align(n)` type has no MSVC declaration.** clang and gcc
  pack that field to one byte, as sysl does; MSVC's layout — clang-cl's included — keeps its
  alignment. The header carries an `#error` for that struct under `_MSC_VER`, so the mismatch stops
  the C build rather than corrupting memory across the boundary.
- **On Windows x64, the header declares no empty struct C could store.** A field that occupies
  nothing is left out of its struct's declaration, so a struct holding an empty struct is laid out
  alike on both sides (`a: i32, e: Empty, b: i32` is `{ int32_t a; int32_t b; }`). But the empty
  struct's own `struct Empty { };` is four bytes to Microsoft's C and none to sysl, so C
  storing one writes over whatever sysl placed after it. Built for `x86_64-windows`, an export taking
  or answering a pointer that reaches an empty struct — directly, through a field, through a function
  pointer's parameter, or to an array or union made only of empty structs — and exported storage
  of one, are refused — `@export("mark") var mark = Empty()` with

  ```text
  error: the exported storage 'mark' is Empty, which occupies no bytes in sysl and 4 in Microsoft's C on 'x86_64-windows': the header's declaration of Empty gives it a size sysl does not, so C storing one writes over what sysl placed after it. Give the empty struct a field, or keep Empty out of what the header declares
  ```

  An empty struct by value in an exported signature still crosses in its C slot, a private export is
  declared in no header, and every other target's C gives an empty struct no bytes either.
- **An `@align(n)` struct with no fields is declared only where C gives it sysl's size.** The header
  writes it as `struct SYSL_ALIGNED(n) Pad { };` and keeps it as a field, since sysl gives it
  `n` bytes — but clang's and gcc's C give that declaration none, and Microsoft's four at `@align(2)`.
  So on every target where the sizes differ (all but Windows x64, and that one at `@align(2)`), an
  export taking or answering a pointer that reaches one — directly, through a field, through a
  function pointer's parameter — and exported storage holding one, are refused as the empty struct is
  above, in the words *holds no data but occupies 16 bytes in sysl, for its alignment, and none in C
  on '…': the header's declaration of Pad gives it a size sysl does not*. By value it was already
  refused, once (*What crosses the boundary*, above).

### Naming a type in the header

A [`type`](/reference/declarations/#type-declarations) is a second name for something that already
exists, and left alone the header writes what it stands for — a `Handle` over `u64` is `uint64_t`
there, and the C author sees a number where the sysl author wrote a handle. `@export` above the `type`
declares it as a `typedef` and spells it by that name wherever the type appears — a parameter, a
result, a struct's field, a function pointer's own signature:

```sysl build=c
module slate

@export("slate_value")
type Handle = u64

@export("slate_vm")
opaque struct Vm
    base: u64

@export("slate_int")
int_of(vm: *Vm, n: i64) -> Handle = vm.base + u64(n)
```

```c
typedef struct slate_vm slate_vm;

typedef uint64_t slate_value;

slate_value slate_int(slate_vm * vm, int64_t n);
```

Written bare, `@export` gives the `typedef` the declared name, as it does a struct's, and the name is
checked by the same rules — a C identifier, public, and one claimant per name in the header. A `type`
that is not exported keeps the old spelling, and so does a position written with the base itself: a
`u64` beside a `Handle` is still `uint64_t`, and two exported names over one base are two `typedef`s.
A `type` narrowed with `new`, `within` or `where` is exported the same way, as its base — C has no way
to state the bound, and the header says what the value is made of.

**A sysl caller is unaffected**, exactly as it is by a struct's C name: the exported `Handle` flows to
and from `u64` with no conversion, as it did before it was exported. Everything else is the base's
too — its methods, the `impl`s written for it (an `impl` for `Handle` is one for `u64`, so writing both
is one type implemented twice), how a `match` over it is exhausted, and every check made of a value
of it. The name is the header's alone.

**What it may stand for is a scalar or a pointer**, which is what C writes a `typedef` of without a
layout — an integer, a float, `bool`, `char`, a pointer, or a function pointer, whose declarator goes
inside the `typedef` (`typedef int32_t (*on_event)(int32_t);`). A struct has a name of its own in the
header already, and a slice or a counted reference has no C spelling at all, so each is refused with
what to write instead:

```sysl
module mylib

struct Point
    x: i32

@export("point_t")
type P = Point
```

```error
'mylib.P' is exported to a C header as mylib.Point, which C has no way to spell as a typedef — a header names an integer, a float, 'bool', 'char' or a pointer this way
```

From there it is an ordinary C build:

```text
$ clang main.c libmylib.a -o app
```

**The archive is self-contained.** Whatever of the standard library the module reaches is compiled
into it, because the compiler's cached standard module is not something a C link line can be handed
— an archive referring to it would fail at that link naming a `sysl$` symbol its author has no way to
place. So `--std-lib` is
refused here and `--no-std-lib` asks for what already happens. The cost, which is accepted: two
`build-c` archives linked into one program each carry the part of the library they reach.

**What an archive offers the link is its C names and nothing else.** Every sysl function is named
under a spelling no C declaration can use (`sysl$prints`, `helper$$sysl`, `sysl.buf$Buf.push.P`), and
in an archive every such definition is internal to it: only the `@export` names the header declares,
and the runtime's own C-named hooks, are global. So two archives — or an archive and a sysl program —
link into one image without colliding, and neither can reach into the other: a root function
`helper` in each, or a `Buf[P]` over two different root types `P`, stay two. Merging same-named
definitions instead would not be safe, since a name does not fix what it names across two
compilations.

**Which state is shared follows from that.** The heap is one: every archive allocates through the
program's pair — libc's `malloc` and `free`, or the pair an `allocator` block names — so a string one
archive builds may be freed by another. Standard output is one: `println` writes through C's `stdout`, so
lines from both archives and from the C program come out in the order they were written. **The
library's module storage is one copy per archive** — the `sysl.log` level and sink, the
`sysl.signal` watchers, the `sysl.tty` mode — so a level one archive sets is not the other's, and each
archive answers for its own.

An archive's members
are native objects whatever the manifest's `lto` key says — bitcode would link only under
`clang -fuse-ld=lld`, never under GNU ld or gcc — unless `--lto thin` or `full` on the `build-c`
command line asks for a bitcode archive, for a host that links with clang and lld and wants its link
to optimize across the boundary; `-O` applies as it does anywhere.

**What the archive does not hold is what the sysl side's own libraries supply** — `libm`, whatever
`@link` named, and whatever the packages in the build require under `pkg_config` — and `build-c`
says which those are rather than leaving them to be found at that link. Those are libraries the
author chose and can hand to a linker, which is exactly the distinction the standard module fails.
The two lists are said separately because they are answered differently: a `@link` name goes on the
line as `-l<name>`, while a `pkg_config` module is named so the C project can ask *its* `pkg-config`
for the flags — `pkg-config --libs libbrotlienc` — since a package binds an installed library through
its manifest and may say `@link` nowhere. An archive for another machine, an iPhone's or a board's, names
the modules and no command, since this machine's `pkg-config` would answer with this machine's libraries.

`sysl emit-header` prints the same declarations without building anything, for a project that
generates its headers as a build step.

### The spellings a C API is written in

The header spells each type the way a C API's own documentation would, because a callback or a
buffer declared one C type away from what its caller wrote is a hard error in the caller's compiler,
not a warning:

| sysl | in the header |
|---|---|
| `usize`, `isize` | `size_t`, `ptrdiff_t` — not `uint64_t`, which is a different C type of the same width where `size_t` is `unsigned long` |
| `*const T` | `const T *`, and `uint8_t * const *` for a `*const *u8` |
| `*unit` | `void *` — the opaque pointer an allocator or a context argument is |
| a `*[N]T` parameter | `T name[N]`, the array C's caller passes by name; `const T name[N]` for `*const [N]T` |
| an integer wider than the target's C has, behind a pointer | `void`, with the sysl type in a comment: `const void /* u256 */ *` for a `*const u256` on AArch64, and the same for a pointer to an array of them. Where C lays the integer out — a field, an exported variable, an exported `type` — it is `SYSL_ALIGNED(16) uint8_t name[32]`, its size and boundary in sysl |
| a [`c type`](#c-type--a-width-only-the-c-compiler-can-work-out) | its C name, with the headers its file `@include`s included |

```sysl build=c
module terndb

@export("terndb_alloc_fn")
type AllocFn = *extern(usize) -> *unit

@export("terndb_digest")
digest(alloc: AllocFn, text: *const u8, len: usize, out: *[32]u8) -> isize = 0
```

```c
typedef void * (*terndb_alloc_fn)(size_t);

ptrdiff_t terndb_digest(terndb_alloc_fn alloc, const uint8_t * text, size_t len, uint8_t out[32]);
```

A pointer to an array stays one everywhere but a parameter — a field, a result, exported storage —
since only a parameter is where C reads an array as the pointer it decays to.

### Constants in the header

**`@export` above a `const` defines it as a macro**, which is how C states a fixed number. A
constant has no storage, so a macro is the one thing it can be exported as; the value is the one
every use folds to, written as its type's C literal — `32`, `(-5)`, `UINT64_C(…)` past a C `int`,
`1.5f`, `true`, a string with its bytes escaped. **Above a simple enum it defines one per variant**,
`PREFIX_VARIANT` with the variant's name in capitals and an underscore between its words, the
prefix being what `@export` named (the enum's own name in capitals where it named nothing). The
enum itself is still spelled as its integer, so the constants are the values a parameter of that
type takes:

```sysl build=c
module terndb

@export("TERNDB_DIGEST_LEN")
const DIGEST_LEN: usize = 32

@export("TERNDB_ISOLATION")
enum Isolation
    Serializable
    Snapshot
    ReadCommitted

@export("terndb_begin")
begin(level: Isolation) -> bool = true
```

```c
#define TERNDB_DIGEST_LEN 32

#define TERNDB_ISOLATION_SERIALIZABLE 0
#define TERNDB_ISOLATION_SNAPSHOT 1
#define TERNDB_ISOLATION_READ_COMMITTED 2

bool terndb_begin(int32_t level);
```

The macros sit under the includes, constants sorted by name and each enum's variants in the order
they were declared. A constant C has no literal for is refused at its `@export`, and so is an enum
whose variants carry fields:

```sysl
module mylib

@export("HALF")
const HALF: f16 = 1.5
```

```error
'HALF' is exported as a macro, and it is f16, which has no C literal
```

### Naming the include guard

The guard is built from the project's name — `SYSL_TERNDB_H` for a package called `terndb`. A C API
that already has a header has a guard its users' code may test, and **`--header-guard <NAME>`**, to
`build-c` or `emit-header`, names it instead:

```text
$ sysl build-c terndb -o libterndb.a --header terndb.h --header-guard TERNDB_H
```

A name that is not a C identifier is refused, since it would make the header's first line a syntax
error in every file that includes it.

### What a dependency's module contributes

**A module a dependency supplied contributes to your build only where your program reaches that
module.** In your own tree the four attributes below mean what they say and nothing qualifies them:
each is a root of the reachability walk, which is what lets a `build-c` compilation — with no entry
point at all — keep anything.

A dependency is different because a package's source root is compiled **whole** rather than by what
you import, so every module of every `--lib` root and every fetched package is in the compilation
whether or not you named it. For an ordinary declaration that costs nothing, since pruning drops what
no body reaches. **These four are the declarations no body reaches**, so without this rule an
unimported module's contribution landed in your build anyway:

| in a module you never reach | what it used to cost you |
|---|---|
| an `@export` | its symbol in your archive |
| an `interrupt` handler | a handler in your vector table |
| a [`@section`](/reference/attributes/) definition | bytes in your image, marked so that nothing removes them |
| a [destructor](/reference/memory/) | a function nothing can call |

**The rule is about where the declaration came from rather than about which attribute it carries**,
and that is what makes it hold. A kind left unconditional would keep whatever *else* the same
function carries — an export that is also placed, or that is also a handler, would survive for the
second reason and land its symbol anyway.

What that cost was a package **carrying its own program**. A binding whose tests have to run on real
hardware writes them as an application with an `@export("main")`, and inside the package that handed
every consumer a second `main`:

```text
$ nm -g probe.a
0000000000000008 T _main              <- yours
0000000000000000 T _main              <- the package's test application
```

Reaching is asked of the module graph, so an `import` counts as readily as a call, and it follows the
graph out — a package you reach through another package is reached. It is deliberately coarser than
the walk over function bodies: a module holding nothing but an exported C entry point has no function
anything calls, and a rule asking whether you *called* something there would drop exactly the case an
export exists for.

**If a package wants a symbol, a handler or a placed definition published regardless, it puts it in a
module its consumers import** — with the one exception the next section is about. Each is a claim
about what *your* image contains, and an image that never reaches the module has not asked for it.
That reading is at its strongest where the attributes matter most: a vector table slot and a
RAM-resident `.ramfunc` region are the scarcest things on the parts they exist for, so gaining every
unimported module's silently is the worse way to be wrong.

### A shared library, and what crosses between two

`sysl build-c --shared` links a module into a `.dylib` or `.so` instead of an archive
([the CLI](/getting-started/cli/#a-shared-library) has the flags). **What the library exports is
exactly what its header declares**: the public `@export` functions and storage. A private export
stays inside the library, as it stays inside an archive's image, and every other symbol the runtime
defines is local to it.

**Each library carries its own copy of the runtime**, and that sets the rule for two of them in one
process: **a sysl object crosses between two sysl shared libraries only through their C API.** A
reference count, a `Buf`'s storage, a closure's environment and a trait object's table all belong to
the library that made them; the other library's code would read them with a runtime that is not
theirs. What crosses is what crosses between two C libraries: scalars, pointers, structs of those, and
handles each library creates, hands out and takes back through its own exports. Both libraries
allocate through the C heap, so memory is not the problem — ownership is. A runtime shared between
libraries is not built.

## A module may supply another module's `extern`

The rule above has one exception, and it is not a relaxation of it: **an `@export` whose symbol
answers an `extern` your program actually calls is kept, whether or not you reach its module.**

That is the accounting a linker already applies to an archive member, arrived at from the other side.
A definition is taken because something is going to ask for that name and left out otherwise — so
nothing is published because a package felt like publishing it, which is what the previous section
refuses.

### What it is for is a seam

A module declares a symbol and defines nothing:

```sysl
module clock

private extern "app_wall_us" c_wall_us() -> long

now() -> long = c_wall_us()
```

Whoever is linked defines it. A program importing `clock` calls `now()` and never names the supplier
— which is the point, since on an embedded target naming one is naming the chip:

```sysl
import clock.now

println(now() > 0)
```

The supplier is an ordinary `@export` in a module of its own, and the program does not import it:

```sysl
module rtc

@export("app_wall_us")
wall_us() -> long = 1700000000000000
```

**Those three blocks are three files and are shown rather than run**, which every multi-module example
on this page is: a block here is compiled as a whole program, so a seam — which needs a declaring
module, a supplier and a consumer that names only the first — has no single-file form. What *is* run
on this site is the standard library's own instance of it, on the
[time page](/library/time/#reading-a-clock--syslposixtime).

Without this rule that definition is pruned — nothing imports `rtc`, so by the previous section it
contributes nothing — and the build then fails at the link, naming a symbol no line of the program
contains. Which is the exact friction the seam exists to remove.

### It is narrow, and the narrowness is what keeps the previous section true

Three things it does **not** do:

- **It does not keep an export nothing asks for.** A package carrying its own test application
  exports `main`, and nothing anywhere declares `extern "main"` — so no symbol the program calls
  answers to it, and the rule never fires. That is the collision the previous section exists to
  prevent, still prevented.
- **It does not keep a supplier the program has no use for.** If your program never calls `now()`,
  the `extern` is not live, and `rtc` contributes nothing.
- **It does not choose between two suppliers.** Two modules exporting one symbol is refused, naming
  both — you get exactly one clock, and finding out which at the link is not a thing anybody should
  have to do.

**A supplier's own body is followed**, so a supplier that itself calls an `extern` some third module
answers pulls that one in as well.

**The heap a manifest names is asked for the same way.** Every allocation calls the two functions of its
`allocator` block, and no `extern` in the program says so, so the module exporting either of them is
kept as a supplier is, with nothing importing it
([one heap](/reference/packages/#one-heap-and-the-package-that-names-it)).

### The supplier is held to the declaration's signature

The linker joins a declaration and a definition by the symbol and nothing else, so a supplier
written against last release's signature — a hook that has since gained a parameter — would link
and then read an argument nobody passed. The compiler has both signatures in hand, so **wherever one
compilation holds an `extern` and an `@export` of the same symbol, the export must take what the
extern declares**: the same number of parameters, each of the same type, the same result, and
variadic on both sides or neither. A second name for a type — an alias, a measured `c type` — counts
as the type it names, as it does everywhere else. It is asked of every export, reached or not, and
the refusal sits at the export, naming the declaration and the first difference:

```sysl
extern "app_wall_us" wall_us() -> long

@export("app_wall_us")
rtc_wall_us() -> int = 0

println(wall_us())
```

```error
They have to agree: this one returns int, where 'wall_us' returns long
```

An export whose symbol no `extern` names is compared with nothing — it is a definition C calls, and
its signature is whatever it says. Where several `extern`s name the symbol — two modules each
declaring `strlen` — the export is held to every one of them.

**Whether a pointer may be null is the one thing the two need not say alike.** A declaration may be
*looser* than the definition about what it passes, and may promise *less* than the definition about
what it gets back — never the reverse:

| position | `extern` says `*T`, `@export` says `*nonnull T` | `extern` says `*nonnull T`, `@export` says `*T` |
|---|---|---|
| parameter | accepted — a null passed through the declaration meets the export's entry check | accepted — the declaration passes less than the export takes |
| result | accepted — the declaration expects a null the export never gives | **refused** — the declaration promises a pointer the export does not |

So a definition of a C library's function can say what it requires — `strlen(s: *nonnull u8)` —
while an older declaration of the same symbol elsewhere in the program, the standard library's
included, still says `*u8`. The parameter is safe to loosen because of
[the entry check](#a-pointer-c-never-makes-null): a call through the looser declaration is a call of
the symbol, as a C caller's is, and a null stops there, in a debug build and a release build alike.
The report names the export and not the caller, whichever language made the call — here
`'app_first' was handed null for a '*nonnull' parameter`:

```sysl
extern "app_first" first_of(p: *int) -> int

@export("app_first")
first(p: *nonnull int) -> int = *p

var seven = 7
var absent: *int = null

println(first_of(&seven))
println(first_of(absent))
```

```output trap
7
```

An export marked [`@unchecked`](#a-pointer-c-never-makes-null) has dropped that check for every
caller of the symbol, a looser declaration's among them, and the null reaches its body as a C
caller's would.

The one refused cell is a declaration answering `*nonnull T` — which the caller then reads without a
test — over a definition that may answer null:

```sysl
extern "app_find" find(p: *int) -> *nonnull int

@export("app_find")
find_or_null(p: *int) -> *int = p

var seven = 7

println(*find(&seven))
```

```error
They have to agree: this one returns *int, which may be null, where 'find' returns *nonnull int, which never is — the declaration promises its callers more than this definition gives. A declaration may promise less than its definition, never more: return *nonnull int here, or declare 'find' as returning *int
```

The same table holds for `*const T` beside `*const nonnull T` and for a `*extern` function pointer
beside its `*nonnull` form. **Only the pointer handed over is loosened.** What it points at is
compared exactly, as every other difference is: `**T` beside `**nonnull T`, a struct whose field is
a `*nonnull T` beside one whose field is a `*T`, `*const T` beside `*T`, and an
`Option[*nonnull T]` beside a `*T` are each two types here, and refused. The header the export
publishes spells the pointer `T *` whichever way the declarations say it.

### Where the declaration is compiled is where the seam is decided

The standard library ships as a prebuilt artifact on a hosted target, and it was compiled whole — so
a module in it that both declares a seam and supplies it has already been bound, and a package
supplying the same symbol later cannot displace it. `sysl.time`'s clock is the worked example: on a
host, [`sysl.posix.time`](/library/time/#reading-a-clock--syslposixtime) answers it out of the
artifact and you get the host clock without asking.

Where a board is served there is no such artifact: `sysl build-c` and every freestanding target
compile the library from source into your program, so the declaration and the supplier meet in one
compilation and the package's definition is the one that answers. **Overriding a seam is therefore
something a board does and not something a host does** — a host program that wants a different clock
is not asking for a seam, it is asking to call something else.

## `@link` — which library resolves the externs

`@link("z")` in a file's header names a library the linker must be given, and it sits beside the
`extern`s it supports because that is the only place that knows. An `extern` states the symbol it
wants and never where the symbol lives; a binding to `libpng` is written by whoever writes the
module, and the driver cannot carry a list of libraries it has never heard of.

```sysl
module image.png
@link("png")
@link("z")

extern "png_create_read_struct" create(ver: *u8, err: *u8, fn: *u8) -> *u8
```

**A directive names a library, or a framework, and never a flag.** That is the whole of the design. Where a library
*lives* is a property of the machine being built for: the mathematics is a file of its own on ELF,
part of `libSystem` on Darwin, inside the CRT on Windows, and absent from a freestanding target that
has no libc for it to be in. A directive spelling `-lm` would be right on one of those and wrong on
the other three — and the author could not be told so by any compiler running on the machine that
wrote it, because the link that fails is somewhere else. So the file names `m`, and the driver
decides what that becomes:

| the target | what a name becomes | why |
|---|---|---|
| has the library separately | `-lname` | the ordinary case, and what every unrecognized name gets |
| already links what holds it | nothing | Darwin's `libSystem`, Windows' CRT — the driver passes those unasked |
| does not have it at all | nothing | a freestanding build has no libc, so nothing can be passed for one |

The last two both put nothing on the command line and are still written apart, because they are
different facts and a target added to the registry has to answer them separately. What a
freestanding program cannot then do is call libm, and it is told so before any link: every libm
function `sysl.math` binds is `@needs(libc)`, so `x.sin()` on a bare machine is
[refused at the reference](/reference/packages/#libc-the-one-a-freestanding-target-starts-without).
A board whose manifest grants `libc` — newlib, picolibc — has its mathematics beside it, and there
`sysl build-c` names `m` among the libraries to link.

**The set the compiler knows is deliberately small** — the C runtime and the mathematics, the two
whose placement actually differs. An unrecognized name is passed straight through rather than
guessed about. Being wrong in that direction produces a link error naming the *library*; being wrong
in the other produces one naming a *function*, on a platform the author does not have.

**A framework is the one other thing a directive may name.** On macOS and iOS a system API such as Metal
or Foundation ships as a framework, which is not a `-l` library and has a flag of its own, so it has
its own spelling:

```sysl
module gpu.metal
#if macos || ios
@link(framework: "Metal")
#endif

extern "MTLCreateSystemDefaultDevice" create_device() -> *u8
```

`@link(framework: "Metal")` becomes `-framework Metal` on a macOS or iOS target, in the same place in the
command line, in the same order, and through every path that links: `build`, `test`, `build-lib`
(which only checks), `build-c` (which names the framework among the things the C project must
link) and `build-c --shared` (which links it into the library). A framework and a library may share a
name, and are different requirements. The name is checked as a library's is: not empty, no space, no
leading dash.

**A target with no frameworks refuses the directive, and does not drop it.** On Linux, Windows, WASI
or a freestanding target `@link(framework: "Metal")` is an error — *names a macOS or iOS framework, and
this target has none — gate it with '#if macos || ios'*. Refusing loses nothing, since the gate around the
line says exactly what a portable binding means, and it keeps a build that silently lacked the
framework from reaching a link error naming a function. There is no manifest form: a manifest's
`pkg_config` names installed libraries, and a framework is a property of a file's `extern`s like any
other `@link`.

Four more rules:

- **The requirement travels with the library.** The clauses are part of its source, so a program
  depending on a library learns to pass `-lz` without its author writing that down anywhere else.
  Leaving them out would mean a binding that works in its own repository and stops working the
  moment it ships — the worst available shape, since the build that breaks is one its author never
  ran.
- **A module's requirement is the union of its files', and its files are not held to agreeing.**
  This is where the directive differs from a [capability clause](/reference/modules/), which it is
  otherwise shaped like: a capability describes what the whole module may do, so files that
  disagreed would be describing different modules, where a link requirement describes what *one
  file's* externs need.
- **Order is kept rather than sorted.** A static archive is scanned once, left to right, and a
  member is pulled in only to resolve a symbol already undefined — so a library that calls into
  another has to come first: `-lpng -lz`, never the reverse. Sorting would decide it by spelling,
  which is right by accident for those two and wrong for the next pair.
- **`@link` is an annotation, not grammar** — so `link` is an ordinary identifier and a program may
  still declare a function or a field called it. That is the general rule for everything the file
  header carries: an annotation's name is read as an identifier, which is what keeps `alloc`, `no`,
  `requires` and `link` out of the reserved list. See [attributes](/reference/attributes/).

### Where the library is, where its headers are, and what they are configured with

`@link` says *which* library. Where it lives on a particular machine is not the module's to know, and
neither is what the surrounding project builds its headers with, so those are three flags on the
command line rather than three more directives:

| | |
|---|---|
| `--include-path <dir>` | where to look for a header the C beside a module includes |
| `--include-path <name>=<dir>` | the same, and it answers the header requirement a package declared under that name |
| `-D NAME` or `-D NAME=value` | a macro that C is compiled with |
| `--link-path <dir>` | where to look for the library `@link` named — at the link, **and at run time** |

**`--link-path` answers two questions rather than one**, and it is worth saying because the second is
invisible until a program has already linked. A directory named there is where the linker looks *now*
— and, on a hosted target, where the **loader** looks when the program is run, since `-Wl,-rpath` is
emitted beside the `-L`. Without that, a library whose install name is `@rpath/…` links cleanly and
then dies at startup with `Library not loaded`, naming a library sitting exactly where the flag said
it was. A directory a `pkg-config` probe answered with is left alone, because a `.pc` file supplies
its own run-time path where the library wants one; and a freestanding target gets none, having no
loader to read it.

They fail in that order, and the first two fail *before* anything reaches a linker. A binding to a
library a package manager put outside the toolchain's prefix needs the paths; a module joining an
existing C project — an SDK, a firmware build — needs the macros as well, because a header found is
not a header that compiles. pico-sdk's `pico/cyw43_arch.h` `#error`s on a build that has not said
which architecture variant it means, which is the shape to expect rather than a curiosity.

**Nothing is guessed at.** sysl does not add `/opt/homebrew/lib` and does not invent a macro: a
compiler ruling on where a platform keeps its libraries, or on how a project configures its headers,
would be wrong on a machine its author cannot reach, and the cost of being wrong is a build that
fails somewhere else. A build system that already knows these has them — from CMake, the target's
`INCLUDE_DIRECTORIES` and `COMPILE_DEFINITIONS`.

**A package may say which headers it needs, though never where they are.** A `--include-path` written
as `<name>=<dir>` answers a requirement the package declared under that name, so a build missing one
stops before clang runs and names the package rather than a header the reader has never heard of. The
declaration goes in `sysl.hocon` — see
[packages](/reference/packages/#headers-a-package-needs-and-does-not-carry).

## A function's address — `*extern(A, B) -> R`

[`Fn`](/reference/expressions/) is sysl's answer to "what is the type of a callable", and it is the
right one for sysl: a bound where the callable is passed down, a boxed object where it is kept, and
in both cases something with an environment beside it. **C has no notion of an environment.** What a
C interface means by a function pointer is one word holding the address of code.

That matters for more than a corner: `qsort` and `bsearch` take a comparison, `signal` and
`sigaction` take a handler, `atexit` takes a hook, `pthread_create` takes a thread body, `scandir`
takes a filter, and every library with a `_set_callback` in it takes one of these.

```sysl
import sysl.raw.ptr_cast

extern qsort(base: *u8, n: usize, size: usize, cmp: *extern(*u8, *u8) -> i32)

compare(a: *u8, b: *u8) -> i32
    var pa: *i32 = ptr_cast(a)
    var pb: *i32 = ptr_cast(b)

    *pa - *pb

var xs = [30, 10, 20]

qsort(ptr_cast(&xs[0]), 3, 4, &compare)

println(xs[0], xs[1], xs[2])
```

```output
10 20 30
```

**A function type with no `->` yields `unit`**, as a declaration with no `->` does: `*extern(*u8)` is
`*extern(*u8) -> unit`, and `Fn(int)` is `Fn(int) -> unit`. The two spellings are one type, so a value
of either is assigned to the other, and a diagnostic prints the long form.

```sysl
extern malloc(n: usize) -> *u8
extern free(p: *u8)

val release: *extern(*u8) = &free
val same: *extern(*u8) -> unit = release

val p = malloc(8)

same(p)
println("freed")
```

```output
freed
```

**A parameter may carry a name**, as in Rust, C and Swift: `*extern(ud: *u8, len: usize) -> int` and
`Fn(x: int) -> int`. The names are documentation, so they are ignored by the type —
`*extern(a: i32)`, `*extern(b: i32)` and `*extern(i32)` are one type, assigned to each other freely,
and a diagnostic prints the type without its names. Named and unnamed parameters may be mixed, and a
name written twice in one type is refused.

```sysl
@export
add(a: i32, b: i32) -> i32 = a + b

val f: *extern(left: i32, right: i32) -> i32 = &add
val g: *extern(i32, i32) -> i32 = f

println(g(2, 3))
```

```output
5
```

**`&f` is the address**, and the `&` is the same one the [memory model](/reference/memory/) gives
every other address. A bare `f` keeps its ordinary meaning — the capture-free closure — because a
spelling that meant a sysl callable in one slot and a C address in another would be choosing
silently between two representations that share nothing.

**The function may be named through its module**, and `&f[T]` may be qualified too. Under
`import shapes`, `&shapes.less` is the same address `&less` gives under `import shapes.less` — a name
means the *declaration* rather than a spelling of it, which is the rule a
[constant](/reference/declarations/) follows as well. A **local binding shadows a module name**, so
where the head of the path is bound to a value the chain is an ordinary field read and the `&`
addresses that field.

**It is its own type rather than a mode over the call trait.** `*Fn(A) -> R` was already taken, and
by the right thing: an unowned trait object over a callable, two words, a method table beside the
value. Spelling both the same would put a fat pointer where C reads one word, and the mistake would
be invisible. So the three are three:

| written | what it is | width |
|---|---|---|
| `A -> R` at a parameter | a bound over `Fn`, monomorphized and inlined | nothing |
| `&Fn(A) -> R` | a heap-boxed callable, counted | two words |
| `*Fn(A) -> R` | a closure stored somewhere else, and its call table | two words |
| `*extern(A) -> R` | the address of code compiled to C's convention | one word |

It is also **not `*T` of anything**. A raw pointer addresses a *value* — one that can be read
through, written through, and measured — and there is no value at the end of this one, so every
operation `*T` carries would have needed an exception. What an address of code can do is the one
thing it is for: be called, and be handed to whoever asked for it.

Three consequences:

- **A call through one goes out under C's convention**, because that is what the type said was at
  the other end. Nothing checks that the signature is the one the code at that address was compiled
  with; that is the promise the `*` announces, and it is the same promise every raw pointer makes.
- **`ptr_cast` reaches between an address of code and an address of bytes**, which is how a `*u8`
  from `dlsym` becomes callable and how one goes back to a C interface that stores callbacks as
  `void *`.
- **`null` is a `*extern`**, since "there is no callback, use the default" is a state several C
  interfaces have, and two compare by address so a program can ask whether one is installed:

```sysl
compare(a: *u8, b: *u8) -> i32 = 0

var installed: *extern(*u8, *u8) -> i32 = null

println(installed == null, &compare == null)
```

```output
true false
```

### A sysl callable is not a C function pointer

**A `*Fn` reads like a callback and is not one**: it is a closure's address beside its call table
([closures](/reference/expressions/#a-fn-points-at-a-closure-stored-anywhere)), and a call through it
hands the closure its own storage. C calls one word of code. So an `extern` or an `@export` whose
parameter or result is a `*Fn` is refused, and the refusal names the `*extern` C calls — with what the
callback reads besides its arguments handed over beside it, as C's own interfaces take a context
pointer:

```sysl
extern on_tick(cb: *Fn(u32) -> unit)
```

```error
'cb' of the 'extern' 'on_tick' is *Fn(uint) -> unit, which C has no way to spell. A '*Fn(uint) -> unit' is a sysl callable: the closure's address beside its call table, two words where C's function pointer is one, and a call through it hands the closure its own storage. C calls a '*extern(uint) -> unit'
```

### A generic function's address — the instantiation is read off the type

A generic function is a body per set of type arguments, so an address needs them settled. **The
expected type settles them**, by the same unification a call site uses on its arguments:

```sysl
import sysl.raw.ptr_cast

extern qsort(base: *u8, n: usize, size: usize, cmp: *extern(*u8, *u8) -> i32)

ascending[T](a: *T, b: *T) -> i32
    var pa: *i32 = ptr_cast(a)
    var pb: *i32 = ptr_cast(b)
    *pa - *pb

var xs = [30, 10, 20]

qsort(ptr_cast(&xs[0]), 3, 4, &ascending)
println(xs[0], xs[1], xs[2])
```

```output
10 20 30
```

A comparison written once over `*T` is now usable at every element type, where before a program
needed a concrete copy of it per type.

### The `void *userdata` pattern — the arguments are written

A C interface that calls back pairs the pointer with an untyped `void *`, so a trampoline for one has
the signature C fixed — `(*u8, Event) -> bool`. The state type appears nowhere in it, so nothing in
the expected type can settle it, and no annotation written anywhere else could supply it either. The
arguments are written where the address is taken, and **this is the one position in the language that
takes them**:

```sysl
import sysl.raw.ptr_cast

extern qsort(base: *u8, n: usize, size: usize, cmp: *extern(*u8, *u8) -> i32)

compare[T: Ord](a: *u8, b: *u8) -> i32
    var x: *T = ptr_cast(a)
    var y: *T = ptr_cast(b)

    if *x < *y then -1 else if *y < *x then 1 else 0

var xs: [3]i32 = [30, 10, 20]

qsort(ptr_cast(&xs[0]), 3, 4, &compare[i32])
println(xs[0], xs[1], xs[2])
```

```output
10 20 30
```

Recovering the state is still a `ptr_cast` from `*u8`, which is a promise rather than a deduction —
that is C's shape and nothing here changes it. What is no longer needed is the shape the *language*
was forcing: a trampoline written over `*T` because it could not be written over `*u8`, a second
`ptr_cast` of the function pointer, and a `val` whose only job was to be somewhere to put the type.
Every one of those is gone, and the program above is the whole binding.

More than one argument is written the same way, `&f[A, B]`, and a value parameter takes its place in
the list like any other.

**`&f[T]` and `&xs[i]` are the same shape, and the analyzer is what separates them**: the name has to
resolve to a function declaration with no local shadowing it. A local shadowing the name keeps the
ordinary indexed reading, so a subscript is never re-read as a feature its author did not reach for.

What the brackets can hold is the *expression* grammar's reading of a type — a name, a qualified
name, a name applied to arguments, `*T`, `&T`, a tuple, and an integer for a value parameter. A
slice, a `weak`, a `volatile` and a callable have no spelling there; the annotated `val` reaches
every one of them, and the diagnostic says so.

### An associated function's address — `&T.f`

**A type's own functions have addresses too, written through the type**, exactly as a module's are
written through the module. A method's receiver is its first parameter — which is what it is in the
code the member compiled to — so `&Counter.bump` over `bump(*self, by: int)` is a
`*extern(*Counter, int) -> int`, and a static function's address is an ordinary one:

```sysl
import sysl.raw.ptr_cast

extern qsort(base: *u8, n: usize, size: usize, cmp: *extern(*u8, *u8) -> i32)

struct Counter
    n: int

impl Counter
    bump(*self, by: int) -> int
        self.n += by
        self.n

    descending(a: *u8, b: *u8) -> i32
        var pa: *i32 = ptr_cast(a)
        var pb: *i32 = ptr_cast(b)
        *pb - *pa

struct Box[T]
    v: T

impl[T] Box[T]
    get(*self) -> T = self.v

var c = Counter(n = 1)
val bump = &Counter.bump

println(bump(&c, 4), c.n)

var xs: [3]i32 = [10, 30, 20]

qsort(ptr_cast(&xs[0]), 3, 4, &Counter.descending)
println(xs[0], xs[1], xs[2])

var b = Box(v = 7)
val get: *extern(*Box[int]) -> int = &Box.get

println((&Box[int].get)(&b), get(&b))
```

```output
5 5
30 20 10
7 7
```

The rules are `&f`'s, member for member:

- **A generic type's member is addressed at an instantiation** — written, `&Box[int].get`, or read off
  the type the address is wanted at: a method's receiver names the type outright, and a static
  member's result does where it mentions every parameter, as it does for the call `Box.of(…)`. With
  neither, the refusal names the written form.
- **An overloaded member** is chosen by the parameters the context's type states, and refused without
  one.
- **The same signature rule**: a `(self)` method of a struct takes an aggregate, and is refused as a
  function taking one is. A `(*self)` one, or a simple enum's `(self)`, crosses as itself.
- **A `private` member** has its address only where it could be called.
- **A module function of the member's name is a different function**, so `&bump` and `&Counter.bump`
  are two addresses.

A trait's member **through the trait** has no address: what `&Shape.area` would have to name is a body
per implementing type, and none of the trait's own. One type's is the address, and inside a generic
body `&T.area` is that — read at each instantiation, as the call `T.area()` is:

```sysl
trait Shape
    area(*self) -> int

val a = &Shape.area

println(1)
```

```error
'Shape' is a trait, and '&Shape.area' would be the address of whichever 'area' a value's type implements
```

**A member with type parameters of its own** is addressed at the arguments written, as a module
function is: `&Sq.pick[int]`, and `&Box[int].mix[bool]` for a generic type's generic member. Where
nothing is written, the type the address is wanted at settles them from the member's signature, as
it does for `&pick`; the form is taken only where the member has parameters of its own, so
`&p.xs[1]` stays an element's address. The instantiation is judged as any address is: its bounds,
and whether its signature crosses as itself.

```sysl
struct Sq
    s: int

impl Sq
    pick[U](u: U) -> U = u

val a = &Sq.pick[int]
val b: *extern(bool) -> bool = &Sq.pick

println(a(7), b(true))
```

```output
7 true
```

With neither, the address is refused in the written form:

```sysl
struct Sq
    s: int

impl Sq
    pick[U](u: U) -> U = u

val d = &Sq.pick

println(1)
```

```error
'pick' has type parameters of its own, so '&Sq.pick' does not say which copy of it is meant — write them, as '&Sq.pick[U]'
```

### `@abandons *extern` — a callback that may jump past C

Lua's `lua_error`, a libpng or libjpeg error handler: C that reports a failure by jumping back to a
context its caller saved — `lua_pcall`, `setjmp(png_jmpbuf(png))` — past every frame in between.
Declared [`@abandons`](/reference/declarations/), such a function gives its caller's frame back before
the call. A callback that calls it is a function that **can reach** an abandoning call, and an
ordinary `*extern` of one is refused, since a call through a plain pointer is not known to leave.

**`@abandons *extern(A) -> R` is the type it is addressed at**: a pointer a call through which may
never come back. A C function taking one is the catch point — the jump lands in C, which saved the
context — so the declaration is all a binding writes:

```sysl build=c
module halving

@abandons
extern lua_error(L: *u8) -> never

extern lua_tointegerx(L: *u8, index: i32, isnum: *i32) -> i64
extern lua_pushinteger(L: *u8, n: i64)
extern lua_pushcclosure(L: *u8, f: @abandons *extern(*u8) -> i32, upvalues: i32)

halve(L: *u8) -> i32
    var whole: i32 = 0
    val n = lua_tointegerx(L, 1, &whole)

    if whole == 0 || n % 2 != 0 then lua_error(L)

    lua_pushinteger(L, n / 2)
    1

@export("luaopen_halving")
open(L: *u8) -> i32
    lua_pushcclosure(L, &halve, 0)
    1
```

`halve`'s own frame is given back before `lua_error`, as at any `@abandons` call, so a `Buf` or a
`&T` it held is released before the jump. What stays refused is a frame **between** the catch point
and the jump holding something across it — a helper `halve` calls that raises, with `halve` holding a
string across the call — because that frame may also come back.

At a plain `*extern`, the refusal names the marked type:

```sysl
@abandons
leave(code: int) -> never
    exit(code)

run(f: *extern(int) -> never)
    f(1)

run(&leave)
```

```error
call it by name, or take its address as '@abandons *extern(int) -> never'
```

Taken at the marked type, the same address is a value like any other, and a function that never
abandons stands there too:

```sysl
@abandons
leave(code: int) -> never
    exit(code)

run(f: @abandons *extern(int) -> never)
    println("leaving")
    f(0)

run(&leave)
```

```output
leaving
```

**A call through one from sysl is held to what a call to an abandoning function is**: what it calls
may come back, so the frame making it is not given back first, and is refused if it holds anything
across the call. The function making it can reach an abandoning call itself, so its own callers are
held to the same:

```sysl
twice(n: int) -> int = n * 2

run(f: @abandons *extern(int) -> int)
    val s = 1.to_string() + "x"

    println(f(1))
    println(s)

run(&twice)
```

```error
a call through an '@abandons *extern' pointer can reach a call that abandons every frame below it and never comes back, and this frame holds 's' across the call
```

The mark is never dropped: an `@abandons *extern` value does not go where a plain `*extern` is asked
for. It marks nothing but a C function pointer — a callable object that can reach an abandoning call
is refused as before.

### An `extern` that may abandon, and also come back

Lua's `lua_call` and `lua_callk` are unprotected: they run a function and come back, or, when that
function raises, pass the `lua_error` up past their caller to whatever `lua_pcall` caught it. That is
**`@abandons` on an `extern` whose result is not `never`**: a call to it may abandon. Since it may also
come back, the caller's frame is not given back first; it is held to what a call through an
`@abandons *extern` is — nothing counted across the call — and every function that calls it can reach
an abandoning call in turn:

```sysl build=c
module relaying

@abandons
extern lua_call(L: *u8, nargs: i32, nresults: i32)

extern lua_pushvalue(L: *u8, index: i32)
extern lua_tointegerx(L: *u8, index: i32, isnum: *i32) -> i64
extern lua_pushinteger(L: *u8, n: i64)
extern lua_pushcclosure(L: *u8, f: @abandons *extern(*u8) -> i32, upvalues: i32)

// relay(f, x): calls f(x) and answers twice what f answers.
relay(L: *u8) -> i32
    lua_pushvalue(L, 1)
    lua_pushvalue(L, 2)
    lua_call(L, 1, 1)

    var whole: i32 = 0
    val n = lua_tointegerx(L, -1, &whole)

    lua_pushinteger(L, n * 2)
    1

@export("luaopen_relaying")
open(L: *u8) -> i32
    lua_pushcclosure(L, &relay, 0)
    1
```

`relay` calls `lua_call` directly, so it can reach an abandoning call, and its address is taken as
`@abandons *extern` as a raising callback's is. A frame holding something counted across the call is
refused:

```sysl
@abandons
extern lua_call(L: *u8, nargs: i32, nresults: i32)

relay(L: *u8)
    val s = 1.to_string() + "x"

    lua_call(L, 0, 0)
    println(s)

relay(null)
```

```error
'lua_call' is '@abandons', so a call to it may abandon every frame below it and never come back, and this frame holds 's' across the call
```

The address of such an `extern` is taken as `@abandons *extern` too, never as a plain one. On a sysl
function, `@abandons` still means the call never comes back and the result must be `never`: whether
a sysl function may abandon is read from its body, so there is nothing for a mark to add.

### What has no address, and why

Each of these is refused because the address would not be an address of what its type says, and
nothing downstream could notice.

**A generic function with nothing to say which copy** — the arguments have to come from somewhere,
and a bare `var` says nothing:

```sysl
id[T](x: T) -> T = x

var a = &id

println(1)
```

```error
nothing here says what they are
```

**A type parameter the signature never mentions, left to be inferred** — nothing in the expected type
can settle it, and the message names the form that can:

```sysl
tagged[T](n: i32) -> i32 = n

val f: *extern(i32) -> i32 = &tagged

println(1)
```

```error
does not say what 'T' should be
```

Written out, `&tagged[i32]`, it is an ordinary address — that is the case the written form exists
for.

**A variadic function** — C reads a tail relative to the last named argument, and a `*extern` states
the arguments a call passes:

```sysl
varia(n: int, ...) -> int = n

var b = &varia

println(1)
```

```error
'varia' is variadic, and a '*extern' fixes the arguments a call passes — a tail has no width a signature could state, so a variadic function is reached by calling it
```

**A nested function** — its environment is the frame it was declared in, and what would have to
travel beside the address is that frame. **A closure** is the same reason with the name taken off. A
**`@test` function** is dropped by every build but `sysl test`, so its address would be of a
definition the program does not have:

```sysl
outer() -> int
    inner(x: int) -> int = x + 1

    var q = &inner

    inner(1)

println(outer())
```

```error
'inner' is a nested function, so it has no address to take — what would have to travel beside the address is the frame it reads, and a '*extern' is one word. A top-level function is what has an address
```

**An intrinsic** — there is no body for an address to name:

```sysl
extern "llvm.sqrt" root(x: f64) -> f64

var p = &root

println(1)
```

```error
'root' is an intrinsic, which the back end lowers to an instruction rather than a function anything calls — there is no body for an address to name. A sysl function that calls it is what has one
```

**A plain sysl function whose signature carries an aggregate** — a struct, a tuple, a data enum, a
view, a `string`:

```sysl
struct Pair
    a: int
    b: int

agg(p: Pair) -> int = p.a

var c = &agg

println(1)
```

```error
the 1st parameter of 'agg' is Pair, an aggregate, and an aggregate crosses to C in whichever registers that machine's convention names rather than the ones a sysl call uses
```

The test is made by **shape** rather than by asking the target's classification, so a program
accepted for one machine is accepted for every machine.

### Two kinds of function are past the aggregate question

They were once refused by it, and that cost a binding every callback a C library asks it to register
— those signatures are written in aggregates almost without exception.

**An `extern` is C.** sysl neither compiled it nor chose its convention, and its type is what the
declaration transcribed from the header, so there is no lowering here to be wrong about:

```sysl
struct Pair
    a: int
    b: int

extern "c_sum" c_sum(p: Pair) -> int
extern "c_take" c_take(f: *extern(Pair) -> int) -> int

println(c_take(&c_sum))
```

**A function carrying `@export` has a C-convention entry**, and its address is that entry's. So the
answer to the refusal above is to mark the function rather than to hand-write a wrapper around it:

```sysl
struct Pair
    a: int
    b: int

@export("c_sum")
sum(p: Pair) -> int = p.a + p.b

extern "c_take" c_take(f: *extern(Pair) -> int) -> int

println(c_take(&sum))
```

A plain sysl function is what is left, and there the refusal stands: it has no C-convention entry to
point at, and an address that is quietly wrong is worse than no address.

### Naming a signature once

A real binding mentions one callback several times — `signal` takes a handler and returns the
previous one, so its declaration says the same tokens twice, and every function that passes one
along says them again. A [type alias](/reference/declarations/#type-declarations) is what says it
once:

```sysl
type Comparison = *extern(*u8, *u8) -> i32

compare(a: *u8, b: *u8) -> i32 = i32(a[0]) - i32(b[0])

call(f: Comparison, a: *u8, b: *u8) -> i32 = f(a, b)

var xs: [2]u8 = [9, 4]

println(call(&compare, &xs[0], &xs[1]))
```

```output
5
```

The alias declares no type: `Comparison` and the signature written out are one type, so a value
crosses between the two spellings with nothing emitted and no conversion to write. That is the
difference between it and a [constrained subtype](/reference/errors/), which `type` also
introduces — a subtype's base must be a scalar, and an alias's base may be anything at all,
including the pointer and struct types a binding is made of.

## Variadic functions

C's ellipsis is the one arity in the language a declaration does not fix, and it exists for one
reason: `printf`, `snprintf`, `execl`, `open` — the calls every C library reserves for a variable
tail — cannot be declared at all without it.

```sysl
extern printf(fmt: *u8, ...) -> int
extern snprintf(buf: *u8, n: usize, fmt: *u8, ...) -> int

println(1)
```

```output
1
```

**A sysl function may have one too**, and the rules for what may go in the tail are shared, so a
caller need not know whether the callee it is reaching is foreign:

```sysl
import sysl.c.{va_arg, va_end, va_start}

sum(n: int, ...) -> int
    var ap: va_list

    va_start(ap)

    var total = 0

    for i in 0..<n do total += va_arg(ap)

    va_end(ap)

    total

println(sum(3, 10, 20, 30))
```

```output
60
```

**Why it is here at all.** C can do this, so sysl must: a capability C has and sysl lacks is a place
sysl cannot be used, and sysl exists to be used where C is. The concrete cases are the ones every C
codebase has — a logging or formatting function whose arity is the caller's business, and a function
that must be *callable from* C at a variadic signature, or hand a tail onward to one.

### The calling side

**The ellipsis follows the named parameters, and there must be at least one**, because C reads a
variadic call's tail relative to the last named argument. `f(...)` is not a callable declaration in
any C either:

```sysl
extern nothing(...) -> int

println(1)
```

```error
'nothing' needs at least one named parameter before '...'
```

A call is checked against the declared parameters exactly as any other call is — the ellipsis
excuses nothing that comes before it, arity included, and the escape analysis still assumes the
callee keeps every argument. What the ellipsis governs is only what follows:

**Only what C varargs can carry may go in the tail** — an integer, a float, a `char`, a raw pointer,
or the **address of a function**. What is refused there and not at a declared parameter is a `bool`:
C would promote it to `int`, and sysl has no conversion that says so, so there is nothing to promote
it *with*:

```sysl
extern printf(fmt: *u8, ...) -> int

println(printf(null, true))
```

```error
a bool cannot be passed to '...' — a variadic argument must be an integer, a float, a char, a raw pointer, or the address of a function
```

The function address is there because a variadic setter is how a C library takes a callback —
`curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, f)` is the shape, and every option that registers one
goes through it. A code pointer is the width of a data pointer and travels in the same register, so
C's own rules take it exactly as they take a `void *`:

**What may be written into a tail is what may be read back out of one**, so a callee names the
signature rather than reading an address and casting it:

```sysl
import sysl.c.{va_arg, va_end, va_start}

doubler(n: int) -> int = n * 2

apply(x: int, ...) -> int
    var ap: va_list

    va_start(ap)

    var f: *extern(int) -> int = va_arg(ap)

    va_end(ap)

    f(x)

println(apply(21, &doubler))
```

```output
42
```

The alternative was `ptr_cast(&f)` to a `*u8`, which travels identically and throws the signature
away — so a callback registered at the wrong arity stopped being a compile error anywhere, on the
one option class where getting it wrong corrupts the stack at run time rather than failing to link.

**A tail argument is passed already widened**, by C's default argument promotions: an integer
narrower than 32 bits becomes `i32` or `u32` following its own signedness, and any float narrower
than 64 — `f16`, `bf16` or `f32` — becomes `f64`. This is not something the ABI can be left to do — LLVM promotes nothing on its own,
and a narrow value handed over as written is read back out of the wrong number of bytes. The
widening is part of the call.

**An aggregate is the one place a sysl tail is narrower than a foreign one.** A struct, an enum, a
tuple or a view crosses to a *foreign* callee under exactly the classification a declared parameter
of that type gets, which is what C does with one as well. It does not cross to a *sysl* one, because
there it is the callee's own walk that reads the tail back, and the walk reads one register at a
time:

```sysl
struct Pair
    a: int
    b: int

take(n: int, ...) -> int = n

println(take(1, Pair(1, 2)))
```

```error
a Pair cannot be passed to a sysl function's '...' — a walk over the tail reads back one register at a time and an aggregate is not one, where a foreign callee takes it because C says which registers it arrives in
```

The refusal says which callee it is about rather than calling the argument unsuitable, since the
same argument is fine one call away.

### The receiving side — C's, spelled sysl's way

| form | is |
|---|---|
| `va_list` | a **predeclared type**, like `int` and `never` — not a struct a program could have written, because its layout is the target ABI's |
| `va_start(ap)` | readies it. C also names the last fixed parameter here; sysl does not, because the function already knows which parameter that is and repeating it is a chance to get it wrong |
| `va_arg(ap)` | takes the next argument and advances |
| `va_end(ap)` | finishes with it |
| `va_copy(dst, src)` | starts `dst` where `src` has reached, so a tail can be walked twice |

These five are **language forms, not library functions**, in the same category as `sizeof`: each is
an ABI primitive that no sysl body could implement, so there is nothing to put in the library. That
is the line the "no functions built into the compiler" rule actually draws — no program could write
`va_arg`.

**The four `va_` forms are imported, from `sysl.c`** — `import sysl.c.{va_start, va_arg, va_end}` —
while `va_list` stays a predeclared type. The compiler answers them, but a file names the C variadic
forms it uses, as it names anything else it did not declare; an alias, a wildcard (`import sysl.c.*`)
and a path through the module reach them too. **The import is required.** Written bare without one,
the form is refused, and the error names the line to add:

```sysl
sum(n: int, ...) -> int
    var ap: va_list

    va_start(ap)

    var total = 0

    for i in 0..<n do total += va_arg(ap)

    va_end(ap)

    total

println(sum(3, 10, 20, 30))
```

```error
'va_start' is in sysl.c: add 'import sysl.c.va_start'
```

**The walk is the target's C walk, every class of argument included.** On most machines a `va_list`
is one pointer bumped past each slot; on AArch64 outside Apple's platforms it is a five-field
structure keeping the general registers, the vector registers and the stack apart, and on x86-64
System V a 128-bit integer travels as a register pair or not at all, and on 32-bit RISC-V by address.
`va_arg` reads each one where
the machine's C compiler would, so a function reads the same arguments at `aarch64-linux` or
`aarch64-freestanding` as it does here.

**To a sysl function, an integer past 64 bits travels at one width, 128.** That is the widest a register
pair holds, so an integer between the two is widened to it at the call — as a narrow one is widened to 32 — and read
back as an `i128` or a `u128`:

```sysl
import sysl.c.{va_arg, va_end, va_start}

top(n: int, ...) -> long
    var ap: va_list

    va_start(ap)

    val w: i128 = va_arg(ap)

    va_end(ap)
    long(w >> 64)
end top

val big: i96 = i96(3) << 64

println(top(1, big))
```

```output
3
```

Reading it at its own width is refused, since that is not the width it arrived at:

```sysl
import sysl.c.{va_arg, va_end, va_start}

first(n: int, ...) -> long
    var ap: va_list

    va_start(ap)

    val w: i96 = va_arg(ap)

    va_end(ap)
    long(w)
end first

println(first(0))
```

```error
a variadic argument wider than 64 bits is promoted to 128, so it cannot be read as
```

and an integer wider than 128 bits cannot go in a sysl function's tail at all:

```sysl
count(n: int, ...) -> int = n

println(count(1, i256(1)))
```

```error
a i256 cannot be passed to a sysl function's '...' — C passes an integer wider than 128 bits by address
```

A C function's tail is C's own: `va_arg(ap, _BitInt(96))` there reads a `_BitInt(96)`, so that is what an
`i96` arrives as. **The other way round, C promotes no `_BitInt`**, and a `_BitInt(96)` it hands an exported
variadic function does not travel as an `__int128` does — on x86-64 it may straddle no register pair and
sits on eight bytes of stack rather than sixteen. Such a caller casts to `__int128`, which `va_arg` reads
as an `i128`.

**A [`c type`](#c-type--a-width-only-the-c-compiler-can-work-out) is read as what C measured it
as**, the same way it is passed. `long` is four bytes on a 32-bit Arm machine and eight on an LP64
one, so `va_arg` into a `Long` reads whichever the target says, which is what a `printf` taking `%ld`,
`%lu` or `%zu` needs:

```sysl
@include("<stddef.h>")

import sysl.c.{va_arg, va_end, va_start}

c type
    Long = "long"
    Size = "size_t"

pair(n: int, ...) -> string
    var ap: va_list

    va_start(ap)

    val a: Long = va_arg(ap)
    val b: Size = va_arg(ap)

    va_end(ap)
    s"$a $b"
end pair

val a: Long = -5
val b: Size = 42

println(pair(2, a, b))
```

```output
-5 42
```

Any other name for a type that checks nothing — `new int`, say — is read as its base too. A measured
type whose base would be refused is refused under its own name (a `short` is promoted, a `float`
becomes a `double`), and so is a subtype with a range or a predicate, since C hands back a bare value
the check would never see.

**`va_arg` reads its type from context, or from the brackets.** C writes the type as a second
argument, which is not a thing a sysl expression can hold; here it comes from the place the value is
read into — `var v: int = va_arg(ap)`, `total += va_arg(ap)`, `take(va_arg(ap))` — the same place
`None` and `Ok(5)` get theirs. Where a reader would rather say it at the form, `va_arg[int](ap)` is
[the written type-argument list](/reference/generics/) at a special form, and it is what a bare
`println(va_arg[int](ap))` needs. Where neither says, the form is refused rather than guessed at:

```sysl
import sysl.c.{va_arg, va_end, va_start}

walk(n: int, ...) -> int
    var ap: va_list

    va_start(ap)

    println(va_arg(ap))

    va_end(ap)

    n

println(walk(1, 2))
```

```error
'va_arg' reads the next argument as some type, and nothing here says which — annotate the variable it is read into
```

### Handing a walk on

C's other half of this is `vprintf`: a function receives the tail, does not read it itself, and
passes it to somebody who does. The parameter is a **`va_list`**, as C's is, and the call writes
`&ap`:

```sysl
import sysl.c.{va_arg, va_end, va_start}

total(n: int, ap: va_list) -> int
    var sum = 0

    for i in 0..<n do sum += va_arg(ap)

    sum

relay(n: int, ...) -> int
    var ap: va_list

    va_start(ap)

    val t = total(n, &ap)

    va_end(ap)

    t
end relay

println(relay(3, 4, 5, 6))
```

```output
15
```

The callee walks on from wherever the caller had reached, and inside it `ap` is a walk like any
other — `va_arg(ap)` reads it, `&ap` hands it on again, `va_copy` starts a second one from it. What
`va_start` asks for is a tail of the function's own, so it is refused in `total`, which reads a tail
without having one.

**It is received as C receives one**, which is a different thing on every machine: the value in the
walk's storage on Darwin arm64, the address of the caller's own storage on x86-64, the address of a
copy the caller made on AAPCS64. That is what lets a C caller hand a sysl function its own
`va_list`, and a libc written in sysl define `vprintf`. It is also why **the caller's walk may only
be ended after the call**, exactly as in C: on one machine the callee has advanced it and on another
it has not.

To read on after the callee, hand the walk over **by address** instead. The parameter type is
**`*va_list`**, the call still writes `&ap`, and the borrower advances the lender's own list:

```sysl
import sysl.c.{va_arg, va_end, va_start}

report(n: int, ap: *va_list) -> int
    var total = 0

    for i in 0..<n do total += va_arg(ap)

    total

relay(n: int, ...) -> int
    var ap: va_list

    va_start(ap)

    var t = report(n, &ap)

    va_end(ap)

    t

println(relay(2, 4, 5))
```

```output
9
```

What the borrower consumed is gone when the lender reads on — which is what `va_copy` is for, exactly
as in C.

**The argument is the walk's address for either parameter**, and a `va_list` itself is refused there,
since the call has no address of its own to give:

```sysl
import sysl.c.{va_end, va_start}

total(ap: va_list) -> int = 0

relay(n: int, ...) -> int
    var ap: va_list

    va_start(ap)

    val t = total(ap)

    va_end(ap)

    t
end relay

println(relay(1, 2))
```

```error
'ap' of 'total' is *va_list, but va_list was given
```

**Returning a `va_list` is refused outright**, foreign or not:

```sysl
give() -> va_list
    var ap: va_list

    ap

println(1)
```

```error
a va_list cannot be returned from 'give' — the type names the storage a walk lives in, and there is no value of it to hand back
```

A `*va_list` is an ordinary raw pointer and is refused nowhere — it may be returned, held in a
field, or carried in a struct, under the memory model's rules and nobody else's.

**An `extern` is written in the same two spellings**, which are C's: a foreign declaration
transcribes a C header, so `va_list` is C's by-value parameter, the one `vprintf` takes, and
`*va_list` is C's `va_list *`.

```sysl
import sysl.c.{va_end, va_start}

extern vprintf(fmt: *u8, ap: va_list) -> i32

log(fmt: *u8, ...) -> i32
    var ap: va_list

    va_start(ap)

    var n = vprintf(fmt, &ap)

    va_end(ap)

    n

println(1)
```

```output
1
```

**The call writes `&ap` for either spelling, to a foreign callee as to a sysl one**, because the
address is the only thing sysl has and it is what both are formed from. What crosses for the
by-value one is the target's three answers above, and all three pass one pointer, so the difference
cannot be recovered from the emitted types; the compiler reads it off the target it was told to
build for, at the call and in the body that receives it.

### Where an ellipsis may go

A member is a function with a receiver in front, so a `...` reaches one under exactly these rules.
The receiver is a parameter once the member is lowered, and it is therefore what a tail anchors on —
so `only(self, ...)` is a complete declaration, while a receiverless `make(...)` has nothing named
before its ellipsis and is refused exactly as `f(...)` is. The same holds for an associated function,
a member of a generic type, a member with type parameters of its own, and a **nested function**,
whose environment holds the first parameter slot the way a receiver does.

A **trait** may declare one, and an implementation must agree about it: a `...` is part of what a
caller may write, so having one where the trait has none is a different promise rather than a wider
one. What such a trait cannot be is a [**trait object**](/reference/traits/). A call to a variadic
names the callee's whole function type — that is how it says where the declared parameters stop —
and a slot in a method table is a word that names none. A bound still reaches the method, because
that call knows which function it is reaching.

### It is as unsafe as C's

Nothing checks that the callee asks for the types the caller passed, or that it stops at the right
count; `va_arg` past the end reads whatever is there. The tail carries no type information, so there
is nothing to check against. **This is the one place in sysl where getting it wrong is
undiagnosed** — which is why a *safe* variadic (a homogeneous `...T` collected into a slice, or a
heterogeneous `...&Show` over trait objects) is worth adding beside it later, never instead of it.

## `opaque` — withholding a layout

`opaque struct Name` is known by shape only inside the module that declares it. Everywhere else the
type is **incomplete** — exactly what C's `struct foo;` is — and the only thing that may be said
about it is `*Name`.

```sysl
module net

opaque struct Conn
    fd: int
    live: bool

open() -> *Conn
close(c: *Conn)
```

**One rule, because two different wants meet in it.** A library stabilizing its surface wants to add
and reorder fields with nothing downstream recompiled. A binding wants `*sqlite3` to be a type a
`*u8` cannot be mistaken for, where nobody in sysl knows the layout at all. Both are "the shape is
not yours to know".

So an opaque struct may declare **no body at all**, which is the C-handle case:

```sysl
import sysl.text.cstring

opaque struct Dir

extern "opendir" c_opendir(path: *u8) -> *Dir
extern "closedir" c_closedir(d: *Dir) -> int

var d = c_opendir(cstring("/tmp").ptr)

println(c_closedir(d))
```

```output
0
```

Nothing in sysl lays a `Dir` out; the storage is libc's. So the module
declaring it cannot build, dereference or measure one either. An *ordinary* struct with no body stays
an error, and says which word to add.

**A C caller is outside every module, so a generated header keeps the same promise.** An `@export`ed
opaque struct is declared there as a tag with no body — `typedef struct mylib_handle mylib_handle;` —
and none of its fields is written, so C can hold a `mylib_handle *` and pass it back, and nothing
more.

**What is refused outside the declaring module is one list**: a binding, a field of another type, an
element, an array, a slice, a `&`, a type argument, a by-value parameter or result, construction,
reading or writing a field, a pattern naming the fields, a dereference, `sizeof`, `alignof`,
`offsetof`, and a by-value `self` method. Every one of them needs a size or an offset, which is the
single fact being withheld, so they are one diagnostic rather than fifteen.

**Pointer arithmetic needs the size too**, so `p - q`, `p[i]` (`p[0]` and `&p[i]` with it) and
`p[a..<b]` are refused wherever the pointee's layout is withheld, as C refuses them on a pointer to an
incomplete type. A generic that steps a `*T` is refused at a `T` with no fields, naming the instance.
Comparing two pointers, `usize(p)` and stepping a `**Name` need no size and stay; a distance or an
offset in bytes goes through the `*u8` that `ptr_cast` makes.

```sysl
opaque struct Dir

gap(p: *Dir, q: *Dir) -> isize = p - q
```

```error
'p - q' over a '*Dir' needs the size of 'Dir', which is not known here
```

**The by-value `self` method is the case worth stating outright**, because it looks like a call and
is not. The *function* was compiled by the library; what crosses the boundary is the **caller's
copy**, laid out to the fields as they stood when that caller was built. Adding a field would then
break it silently — precisely the failure the modifier exists to prevent. `*self` and `&self` need no
shape and stay reachable, which is what makes them the forms an opaque type's methods take.

**The reach is the declaring module exactly**, not a subtree the way `private[M]` widens. What
`opaque` buys is that a field may move with nothing downstream recompiled, and the set of files that
must recompile together is the module — its files share one scope, so they are already one unit for
this, and a submodule is already not.

**It is not a visibility, and the two are independent.** Visibility decides who may say the *name*;
`opaque` decides who may know the *shape*. A public type may be opaque, which is the whole point of
one; a `private` type may be opaque too, and simply has nobody left to be opaque to.

Codegen needs nothing for it — pointers lower to `ptr`, so a `*Opaque` downstream never asks for the
aggregate, and the check is entirely a front-end rule.

## `interrupt` — a definition the processor enters

`interrupt` before a definition says the **processor** enters it, not a caller. It is written where a
visibility modifier is, on the declaration rather than folded into `extern`, because it is about a
*definition* — the handler is code this program supplies.

```sysl
interrupt timer()               // RISC-V: takes nothing
interrupt(supervisor) trap()    // ...at a named privilege level

interrupt fault(f: *Frame)      // x86-64: the ABI requires the frame
```

**One concept, three answers**, every one of them read off clang rather than out of a document:

| processor | what `interrupt` is | the signature it demands |
|---|---|---|
| **x86-64** | an LLVM calling convention, `x86_intrcc` | a pointer to the frame the hardware pushed, optionally then an integer error code |
| **RISC-V** | a function *attribute*, `"interrupt"="machine"` | nothing at all |
| **AArch64** | it does not exist — a handler is assembly | — |
| **Arm M-profile** (`thumb`) | it does not exist — a handler is an ordinary function | — |
| **CRAFT** (`craft`) | it does not exist — one vector, and the kernel decodes `cause` | — |

So the annotation names the **concept** and the back end decides what that becomes. A directive
spelling `x86_intrcc` would put one machine's answer in a source file and be wrong on the other
two — the same shape as `@link` naming a library rather than a flag, and the same reason.

**On a processor without it, the annotation is refused rather than ignored:**

```sysl target=aarch64-macos
interrupt timer()
    println("tick")
```

```error
'interrupt' is not something aarch64 has: its exception entry goes through a vector table of fixed-size instruction slots, so a handler is assembly and there is nothing here for a convention to describe
```

Clang answers `__attribute__((interrupt))` on AArch64 with "unknown attribute ignored" and compiles
an ordinary function. That is defensible for C, where an attribute is advisory by tradition. It is
not defensible here: the handler would then return with `ret` where the machine needs `eret`, having
saved none of the registers an asynchronous entry clobbers, so the failure is silent and arrives as
corruption in whatever was interrupted.

**AArch64's absence is not an oversight to fill in later.** Its exception entry goes through a vector
table the processor indexes by cause, where each entry is a fixed-size slot of instructions — so the
entry point is assembly by construction, and there is nothing for a convention on a sysl function to
describe.

**M-profile's absence is a different absence, and the refusal says which one it is.** Every `thumb`
target is Armv6-M, Armv7-M or Armv8-M, and there an exception is entered with `xPSR`, `PC`, `LR`,
`R12` and `R3`–`R0` already stacked by the hardware and `EXC_RETURN` in the link register — so a
plain function returning normally *is* a correct handler, and the vector table holds its address
rather than its code. Nothing is needed, which is why nothing is accepted:

```sysl target=thumbv7em-freestanding
interrupt systick()
    ()
```

```error
'interrupt' is not something thumb has: a Cortex-M exception is entered with the caller-saved registers already stacked by the processor and 'EXC_RETURN' in the link register, so an ordinary function is already a correct handler and there is no prologue for a convention to arrange — write one, and give it the name the vector table holds with '@export("SysTick_Handler")'
```

So **a Cortex-M handler is an ordinary function named for the vector table with `@export`**, which is
already a reachability root — the symbol survives pruning and carries the name the table was built
against, which is the whole of what a handler needs there.

Three more rules:

- **A handler is an entry point, so it is a root of the reachability walk**, and calling one is
  refused outright: it leaves through a return-from-interrupt that would unwind a frame the call
  never pushed. A walk starting from what the program *runs* therefore cannot reach it, and dropping
  it would leave the vector table pointing at nothing. Its address is still worth taking, which is
  what fills that table.
- **The rules are about the signature, so they are checked on the declaration** rather than while a
  body is walked. A generic handler nothing instantiates has no body analyzed at all, and it is
  exactly as wrong as one that does.
- **`interrupt` is a soft keyword**, and what keeps it one is that a name must follow it. Three
  things start with that word and only the first is a convention: `interrupt timer()` declares a
  handler, `interrupt(n: int) -> int` declares a function *called* `interrupt`, and `interrupt(4)`
  calls one.

**Nothing about this is portable, and the design does not pretend otherwise.** An interrupt handler
is the least portable code there is — it is entered by a mechanism the processor defines, and even
the number of arguments differs. What the compiler owes is that the source says which machine it is
for, and that building it for another fails loudly.

## A library may carry C

**A `.c` file dropped in any module of a library's tree is compiled with it and archived beside it.**
Nothing declares it and nothing lists it: the build already walks every directory, and a C file found
in one that holds source is compiled for the same target and linked with the program that uses the
library. The sysl side reaches it through the `extern` that was already the way to name a symbol
the linker has — so the *language* gains nothing, and the whole of the feature is in the build. On an
Apple target the same goes for [Objective-C in a `.m` file](#objective-c-on-an-apple-target).

**A module, and not merely a directory.** A project is not the only thing that writes into its own
tree: `cmake -B build` puts a build directory *inside* it and fills that with generated C meant for
another compiler. A directory holding no sysl was never a module, so its C was never the tree's and
the build passes it by — while still descending through it, because a module may sit any depth below
a directory holding nothing itself. **The tree's own root is the exception**, since the root is the
tree rather than a directory in it: a package namespaced by reverse DNS has its modules at
`sh/sysl/foo/` and nothing at the top, so C belonging to no single module goes there.

What this leaves out is a vendored C library laid out in sub-directories of its own: the ones holding
no sysl are skipped, and the build warns about each. A binding's own shim belongs beside the `.sysl`
that declares its `extern`s, which is where every binding written so far has put it. **An upstream
tree is declared instead**, in the manifest's `c` block
([packages](/reference/packages/#a-vendored-c-library-left-as-upstream-shipped-it)): its root, its
include roots, the exact list of files it compiles and the macros they take — so the tree stays byte
for byte what upstream released, and the walk compiles none of the C under its root. And C that sysl
is not meant to compile at all — a benchmark built by hand, test programs a script compiles — is a
directory named in the manifest's `exclude` list
([packages](/reference/packages/#directories-a-walk-leaves-out-testdata-and-exclude)), which the
warning itself suggests.

**A shim can be per-machine, and that is a directory rather than a condition.** A `.c`
cannot carry a sysl attribute, so `#if` is no help to it; what selects it is where it sits. A
directory whose name is wrapped in double underscores selects source for the machines it names and
names nothing itself ([modules](/reference/modules/)), so the file belongs to the module holding the
folder and is absent everywhere else:

```
sysl/fs/path.sysl              module sysl.fs, on every target
sysl/fs/__posix__/dirent.c     compiled where POSIX is, absent on a bare machine
```

**Name the family rather than the systems, which for a shim is nearly always what you mean.** A
selector may name one operating system (`__macos__`), a comma-separated list of them
(`__macos,linux__`), or a family (`__posix__`, `__hosted__`) — and a shim is usually in the third
case without looking like it. `dirent.c` above is *identical* on macOS and Linux, because absorbing
the difference between them is the shim's whole job; what it cannot do is exist where there is no
operating system. Written as two per-system folders that says the wrong thing and costs two
byte-identical copies to say it.

**The standard library is the worked example.** `sysl.fs.entries` lists a directory, which means
reading a `struct dirent` — a shape whose name field sits at an offset the platforms disagree about,
and exactly the transcription the table below refuses. Four lines of C answer it. The folder is what
keeps that file off a freestanding target, where `<dirent.h>` does not exist and `sysl.fs` is still
compiled: **the library is compiled whole for every target**, so a shim it could not compile
everywhere had nowhere to live until the folder existed.

**It exists because a binding to a real C library cannot be written without it.** Three things are
reachable from C and from nothing else, and each blocks an ordinary POSIX interface:

| what | why `extern` cannot reach it |
|---|---|
| **a caller-allocated opaque type** | `regcomp` wants a `regex_t` the caller supplies, and its size is 32 bytes on Darwin and 64 under glibc. A program can only allocate storage whose size it knows |
| **a macro** | `REG_EXTENDED`, `O_RDONLY`, `SIGKILL` are `#define`s. They have no symbol, so there is nothing for a linker to resolve and nothing for `extern` to name |
| **a shape with no sysl spelling** | an inline function. A **C bitfield struct is spelled** field for field — `mode: u3 in u32` — and laid out by the target's C rule ([attributes](/reference/attributes/)); only a bitfield struct under `#pragma pack(n)` for `n` other than 1 has no spelling. One crosses **by value** as C's own does, and so does anything holding one; its declaration in a generated header comes in a later release |

Each becomes an ordinary function in three lines of C:

```c
size_t sysl_regex_t_size(void)  { return sizeof(regex_t); }
int    sysl_reg_extended(void)  { return REG_EXTENDED; }
```

Better still, a shim that *allocates* the opaque type hands back a pointer and the sysl side never
learns the size at all.

**The alternative is transcription, and transcription is silently wrong.** A hand-written
`struct regex_t` carrying one platform's header fields compiles everywhere and is correct on one
machine. Nothing checks it — sysl's own `sizeof` would report what sysl laid out, not what C did, so
even that comparison is a tautology. Getting it wrong writes past the end of the caller's storage.
The number has to come from the headers, and C is what reads headers.

Three build rules:

- **A member is named after the path it was found at**, directories included — `demo/util.c` becomes
  `demo.util.o`, and `demo/util.m` becomes `demo.util.m.o`. A basename alone would not do: `ar r` replaces by name, so two modules each holding
  a `util.c` would have the second evict the first, and the library would ship missing whatever only
  the first defined.
- **The C files are fingerprinted with the sysl ones.** A library's shims are as much its source as
  its modules are, and an artifact that did not change when one was edited is a stale artifact
  nothing would notice was stale.
- **Cross-compiling a library that includes headers needs that target's headers.** That is not a cost
  the design imposes — it is the requirement being honest: a binding to POSIX regex cannot be built
  for a platform whose `regex_t` nobody can see. C that includes nothing cross-compiles like any
  other object. **A selector directory is how a library carries both**: the standard library does
  include a header, in a `__posix__` folder no freestanding build ever looks in, so it goes on
  building for every target the toolchain can lower for — and the file that would not compile there
  is not skipped by a rule about headers, it is simply not part of that build.

### Objective-C, on an Apple target

**A `.m` file beside a module is compiled and linked as a `.c` is**, which is how a package reaches
AppKit, UIKit, Metal or any other framework whose interface is Objective-C. The Apple targets are the
macOS and the iOS ones, and a file for one of the two systems goes in a `__macos__` or `__ios__`
directory. Every rule above holds for it:
the module it sits in, the include paths and `defines` it is compiled with, the directory that selects
it, and the rebuild when it or a header it imports is edited. The sysl side sees C functions, and
names the frameworks with `@link`:

```
@link(framework: "Foundation")

extern "host_name_length" host_name_length() -> int
```

```objc
#import <Foundation/Foundation.h>

int host_name_length(void) {
    return (int)NSProcessInfo.processInfo.hostName.length;
}
```

- **Any other target leaves the file out**, without a word. A package for several systems carries the
  `.m` beside whatever answers on the others, puts the `@link` and the `extern`s only the `.m` defines
  under `#if macos || ios`, and needs nothing in its manifest.
- **Automatic reference counting is always on** (`-fobjc-arc`), so a file holds no `retain`, `release`
  or `[super dealloc]`. An object handed to sysl as a pointer is handed over with `__bridge_retained`
  and taken back with `__bridge_transfer`.
- **clang's modules are off**: a framework is included with `#import <AppKit/AppKit.h>`, and
  `@import AppKit;` is an error.
- **A `.m` that links no framework links the runtime itself**, with `@link("objc")`. Foundation, and
  every framework built on it, brings the runtime along.
- **Objective-C++ is not supported.** A manifest naming a `.mm` file is refused, and one beside a module
  is compiled by nothing.

An Objective-C block calls back into sysl the way a C function does, through an `@export`ed function's
C name.

## `c const` — a value only the C compiler can work out

**A shim answers for a function, and it does not answer for a value.** A constant reached through a
call is not a constant: it has no value until the program runs, so it cannot size an array, cannot
stand in a `match` arm, cannot be folded into a bound and cannot be checked by `@assert`. The macro
row above still holds for `REG_EXTENDED` as an *argument*, and stops holding the moment the number
has to be known while compiling — which is where a statically allocated FreeRTOS task lives, being a
`[sizeof(StaticTask_t)]u8` the caller supplies.

**A `c const` block is a constant whose value the C compiler works out, for the target being built
for.** The right-hand sides are C, in quotes:

```sysl
@include("<limits.h>")

c const
    BITS: u32 = "CHAR_BIT"
    WIDEST: usize = "sizeof(long long)"

println(BITS.to_string() + " " + WIDEST.to_string())
```

```output
8 8
```

`@include` is a header clause like `@link`, written the way C writes it — `"<limits.h>"` reaches a
system header and `"qcbor.h"` one beside the module, which is the same choice a C file makes. Where
the headers are and what they are configured with is `--include-path` and `--define`'s answer,
exactly as it is for a shim. **No name from the header becomes visible in sysl**: a type still
arrives by `opaque struct` and a function by `extern`, and what the block buys is only that the
expressions compile.

Which is what the motivating case looks like written out:

```sysl
@include("FreeRTOS.h")

c const
    STATIC_TASK_SIZE: usize = "sizeof(StaticTask_t)"
    MAX_DELAY: u32          = "portMAX_DELAY"

var tcb: [STATIC_TASK_SIZE]u8 = [0; STATIC_TASK_SIZE]
```

**The value is measured from a probe translation unit that is compiled and never linked or run** —
the file's headers, one global per constant, lowered to IR for the target, and the number read back
out of the IR. Nothing executes, so the answer is the *target's* rather than the host's: a pointer
measures four bytes building for a Cortex-M and eight building for this machine, with no hardware
involved either way.

**The `c` is contextual and stays an ordinary name.** Nothing else in the language follows a name
with a keyword, so `c const` cannot be anything but this, and a program counting characters keeps its
variable `c`. The C needs no literal prefix for the same kind of reason: inside the block a string
can mean nothing else, so the header marks the language once.

**Any C constant expression, and the C compiler is the judge of which those are** — which is what
makes that an honest claim rather than a subset somebody maintains. An expression it will not settle
comes back in its own words:

```sysl
c const
    N: usize = "atoi(\"3\")"
```

```error
the C compiler refused this file's 'c const' block
```

Four more refusals go with it: a header that is not there, a value the declared type cannot hold
(naming the value and both ends of the range), a type that is neither a number nor a string, and a
block written inside a body, which has no file's headers to be compiled against.

**A whole number is C's own value, read at its own C type and width**, whatever the line is
declared at — so the range check is made against the number the header means. `UINT64_MAX` is
18446744073709551615 at any width that holds it, an `unsigned __int128` reads whole into a `u128`, and
C's rules for a negative in an unsigned type are C's: `-1u` is the `unsigned int` 4294967295.

```sysl
@include("<stdint.h>")

c const
    TOP: u64   = "UINT64_MAX"
    WIDE: u128 = "(unsigned __int128)UINT64_MAX << 8"
    LOW: i128  = "(__int128)INT64_MIN * 4"
    MASK: u32  = "-1u"

println(s"$TOP $WIDE $LOW $MASK")
```

```output
18446744073709551615 4722366482869645213440 -36893488147419103232 4294967295
```

Read at a type that cannot hold it, the same number is refused rather than wrapped into one that
fits — `UINT64_MAX` is not the `i64` -1, and `-1` (an `int`) is no `u64`:

```sysl
@include("<stdint.h>")

c const
    N: i64 = "UINT64_MAX"
```

```error
'UINT64_MAX' is 18446744073709551615 here, which 'i64' cannot hold
```

### A string is read too

**The declared type may be `string`, or `*u8` for a C string** — the type a `c"…"` literal has. The
case is the version macro a header spells out of other macros, which C joins into one literal and
nobody can copy without doing the joining by hand:

```c
#define LUA_VERSION_MAJOR "5"
#define LUA_VERSION_MINOR "4"
#define LUA_VERSION       "Lua " LUA_VERSION_MAJOR "." LUA_VERSION_MINOR
```

```sysl
c const
    VERSION: string = "\"Lua \" \"5\" \".\" \"4\""

println(VERSION, VERSION.bytes.len)
```

```output
Lua 5.4 7
```

The line is written `"LUA_VERSION"` against the header; the block above writes the macro's own
expansion out, since a page has no `lua.h` beside it. A literal written on the line itself is C, so
it carries C's quotes inside sysl's — the one place the two quotings meet, and the reason a macro is
the usual right-hand side.

**A `*u8` line is the C string a C API takes**, which is what Vulkan's extension names are for: they
go into an array of `const char *` and nowhere else.

```sysl
c const
    SURFACE: *u8   = "\"VK_KHR_surface\""
    SWAPCHAIN: *u8 = "\"VK_KHR_swapchain\""

extern strlen(s: *u8) -> usize

val wanted: [2]*u8 = [SURFACE, SWAPCHAIN]

println(strlen(wanted[0]), strlen(wanted[1]))
```

```output
14 16
```

A `string` line is a `const` holding the literal; a `*u8` line is a module `val` holding the
`c"…"` literal, since a pointer is no `const` — and that `val` is
[constant data](#what-constant-data-is), so an array of them, exported or not, is laid down as
relocations on a bare machine exactly as `[c"VK_KHR_surface", c"VK_KHR_swapchain"]` would be.

**The value is the whole literal, as C settles it**: the joining, every escape, and the bytes of the
header's UTF-8. C's terminator is C's and not part of the value. **An embedded NUL** is kept by a
`string`, which has a length — `"a\0b"` is three bytes — and refused by a `*u8`, which has none and
would end there, as a `c"…"` literal's own is:

```sysl
c const
    P: *u8 = "\"a\\0b\""

val p = P
```

```error
holds a NUL before its end, where a C string would stop
```

**Something C does not call a string is refused in sysl's words**, rather than in a C type error
about an initializer — a number, a float, a struct, an address into the middle of a literal:

```sysl
c const
    S: string = "504"

println(S)
```

```error
'504' is not a string in C, and this line reads one as 'string'
```

What C calls a string is a `char` array or a `char *` constant that is one: a literal, literals C
joins, a macro that is either, and a `static const char NAME[]` in a header. A `string` holds UTF-8
whatever it came from, so bytes that are not UTF-8 are refused; a `*u8` is held to the same, being a
`c"…"` literal underneath. And the other way round, **a string read at a number type is refused**
rather than read as the literal's address, which is a number only the linker knows:

```sysl
c const
    N: u64 = "\"abc\""

println(N)
```

```error
is an address here rather than a number
```

### A float is measured too, and it is the value hand-copying gets wrong

**The declared type may be `f32` or `f64`.** That a float can be spelled by name is no answer here:
a name gives you the *width*, and what nothing was checking is the **value**. The case that makes it
worth a feature rather than a convenience is the macro written as an expression over other macros —
a graphics or physics header is full of them — because copying one of those means doing the arithmetic
by hand and writing the answer down.

```sysl
@include("<float.h>")

c const
    pi:      f32 = "3.14159265359f"
    quarter: f32 = "0.25f * 3.14159265359f"
    eps:     f32 = "FLT_EPSILON"

var one: f32 = 1.0

println(quarter * 4.0 == pi, one + eps > one, one + eps / 2.0 == one)
```

```output
true true true
```

`FLT_EPSILON` is the second reason: it is the definition of the width rather than a number about it,
and a transcription with one digit wrong still looks plausible while being the wrong tolerance for
every convergence loop that uses it.

**Rounding is allowed and silent.** Asking for `f32` is asking for the nearest `f32`, which is what C
does for `float x = M_PI;` — refusing it would leave the narrow width unable to read the
`double`-typed macros that are most of them. What is refused is the value going *missing*: a
measurement that is not finite, because the C overflowed while settling it or the macro names an
infinity or a NaN, and a finite one the declared width turns into an infinity or into a zero it was
not.

```sysl
c const
    huge: f32 = "1e300"
```

```error
which 'f32' cannot hold
```

**The widths are `f32` and `f64`, and both sixteen-bit formats are refused by name.** C writes a
constant expression as a `float`, a `double` or a `long double`, so those two are the widths a
measurement reads back at without anyone having to guess which was meant. `f16` and `bf16` are
narrower than any of the three, and narrow enough that rounding onto one is not something the value
could survive being read back through.

```sysl
c const
    h: f16 = "0.5"
```

```error
'f16' is not a width a 'c const' is measured at
```

Each is refused under the name that was written, rather than both under one of them:

```sysl
c const
    b: bf16 = "0.5"
```

```error
'bf16' is not a width a 'c const' is measured at
```

**`f128` is measured as a `long double`, and nothing it holds is lost**: binary128 holds every value
of each of the three formats a `long double` is — binary128 itself on AArch64 Linux, RISC-V and
WebAssembly, the x87 format on x86, a `double` on Apple's arm64 and on Windows — so the constant is
exactly the value C computes on the machine being built for. `"1.0L / 3"` is binary128's third where
`long double` is binary128 and a `double`'s third, widened, where C itself has nothing wider; a value
every one of the formats holds reads the same everywhere:

```sysl
c const
    NUDGED: f128 = "0.5L + 0x1p-50L"

val nudged: f128 = NUDGED

println(nudged, nudged == 0.5 + 1.0 / 1125899906842624.0)
```

```output
0.5000000000000008881784197001252323 true
```

As at every width, a value C settles as an infinity or a NaN is refused.

**For `float` and `double` the type is a different question from the value.** They are IEEE binary32
and binary64 on every machine sysl targets — so `f32` and `f64` by name really are the whole answer
there. It is the value that varies, never the width. `long double` is the one C float whose *format*
varies, and `c type` below measures it.

**The declared type may be a transparent subtype of a number**, which is what makes this block and
`c type` below a pair rather than two features. Without `new` such a type *is* its base, so a
constant declared at one is a constant declared at that base — and a measured type is exactly that
shape:

```sysl
@include("<stdint.h>")

c type
    Tick = "uint32_t"

c const
    forever: Tick = "0xFFFFFFFFul"

wait(ticks: Tick) -> Tick
    ticks

println(wait(forever).to_string())
```

```output
4294967295
```

That is the case the two blocks exist for: a typedef whose width the configuration decides, and the
constants that have to be that width. Spelling the constant `usize` beside a `Tick` parameter is a
package that stops compiling on a port where the two disagree, which is the version of this mistake
that used to ship.

**The name is followed against the file's own declarations** — a `c type` measured beside it, or a
`type` whose base reaches an integer — and a name from anywhere else is refused. A block is one
question put to one file's headers, and a type measured against another file's is not an answer this
one can use.

**A `within` range is checked while compiling**, against the number that came back:

```sysl
type Small = u32 within 0..10

c const
    N: Small = "sizeof(long long) * 100"
```

```error
does not admit
```

which is the `@assert` a program would otherwise write underneath. A **`where` predicate** is refused
rather than checked — a predicate is a function, checked where a value is *made*, and a constant is
folded into its uses rather than made anywhere — and so is a **`new` type**, since reaching one from
its base is a written conversion and there is nowhere on the line to write it.

**The value does not travel through the C type.** C narrows, so `(uint8_t)800` is `32`; carrying it
that way would let a constant that should have been refused arrive looking like one that fits, and
the range check is the whole point of having written the type down.

**A library ships the measured number, not the expression.** The lowering happens before the artifact
is written, so a program linking a package needs neither the package's headers nor a C compiler of
its own — and could not honestly be handed the expression anyway, since an artifact is built for one
target and re-measuring it elsewhere would answer a different question under the same name.

**A file that writes no block costs nothing** and never causes a C compiler to be looked for.

### A file that says what it needs is not probed where it could not be

A probe is a C compilation, so a file carrying one **asks for headers** — and a library is built for
every target it might be used on. Without a rule here a library could hold no block at all: one module
measuring `sizeof(regex_t)` would fail every freestanding build of every program, including programs
that never name it, because there is no `<regex.h>` for a bare Cortex-M and no reason there should be.

So a file's blocks are **skipped** when the file declares
[`@requires`](/reference/modules/#capabilities-are-a-module-property) on a capability the machine
cannot have:

```
module sysl.posix.regex
@requires(posix)
@include("regex.h")

c const
    REGEX_SIZE: usize = "sizeof(regex_t)"
```

Built for a freestanding target, no C compiler is asked anything. The module's **header stays** and
its declarations go, so a program that *does* reach it is told what it needs rather than being
answered with an undefined name:

```
this reaches 'sysl.posix.regex', which requires 'posix', and this module declared 'no posix'
```

An `import` of one of its names says the module is withheld, and why, rather than that it declares
no such name:

```
'sysl.posix.regex' is withheld on 'thumbv7em-freestanding': it asks the C compiler about headers and
requires 'posix', which 'thumbv7em-freestanding' does not provide, so it declares nothing here
```

**Only the file carrying the block is skipped.** Every other file is read exactly as it is in a
compilation with no probe anywhere, whatever it requires: `sysl.threads` is `@requires(os)` and still
answers `tls_place` on a bare AArch64 machine, beside a C library package whose own `c type` was
measured in the same build.

**What is asked is whether the machine can have the capability, not whether the project provides
it.** [`sysl.hocon`](/reference/packages/#capabilities) treats a capability it does not mention as
provided, so a freestanding target nominally offers `posix` — a gate reading that would gate nothing
at all. The question here is physical and has one answer per target: an operating system, and POSIX.
Whether there is a **heap** is not asked, because that is an engineering decision about a machine
that could have one either way.

**A file that requires nothing is measured wherever it is built.** Such a file claims to build
anywhere, so a header missing there is the file having mis-stated itself — the skip is a rule about
files that said what they need, not about which machine is in front of you.

## `c type` — a width only the C compiler can work out

**A `c const` can measure `sizeof(TickType_t)` and cannot use the answer.** Nothing turns a constant
into the type of a parameter, so a typedef whose width the target or a `#define` decides could be
measured and not *spelled* — and a binding had to pick one integer and be right by luck.

That is the version of the transcription problem with no symptom. `TickType_t` is eight bytes for
FreeRTOS's POSIX port, four on a Cortex-M and two under `configUSE_16_BIT_TICKS`, and every one of
them appears in a signature. An `extern` declaring the wrong one is not a size mismatch anything can
see: it links, and then passes garbage in the high half.

**A `c type` block is the type the C compiler says a name is**, for the target being built for:

```sysl
@include("<stddef.h>")

c type
    Size = "size_t"

val n: Size = 41

println((n + 1).to_string())
```

```output
42
```

A measured type **is** the integer it was measured as — a second name for it, interchangeable with
it, checking nothing of its own — so arithmetic on one needs no cast and an `extern` written against
one is an ordinary declaration:

```sysl
@include("FreeRTOS.h")

c type
    Tick  = "TickType_t"
    Stack = "configSTACK_DEPTH_TYPE"

extern "vTaskDelay" c_task_delay(ticks: Tick)
```

**Everything the integer does, the measured type does**: it has the integer's methods, bounds a
`for` range and a slice, instantiates a generic as that integer, and is matched exhaustively as it
— a `bool` measured from `_Bool` needs no `else` arm:

```sysl
@include("<stddef.h>")
@include("<stdbool.h>")

c type
    Size = "size_t"
    Truth = "bool"

val xs: [5]int = [1, 2, 3, 4, 5]
val lo: Size = 1
val hi: Size = 4
var sum = 0

for k in lo..<hi
    sum += xs[k]

val done: Truth = sum > 5

println(sum, hi.count_ones(), xs[lo..<hi].len)
println(done match
    true -> "done"
    false -> "not yet")
```

```output
9 1 3
done
```

Everything `c const` says holds here: the same contextual `c`, the same quoting, the same `@include`
headers, the same probe compiled and never run, and the same rule that a library ships the answer
rather than the C name. **A file writing both blocks asks the C compiler once**, since the two are one
question rather than a price per line.

**A line carries no sysl type**, which is the whole difference from a `c const` line — the type is the
answer rather than the question. A program that wants to *state* a width writes `@assert` over a
`c const` holding the `sizeof`, which says the same thing where it can be checked.

A `c const` **declared at** a measured type is the other half of the pair, and is written out above.
Two blocks in one file are one question, and a binding usually writes both.

### A number your program worked out reaches one under the type's own name

A measured type is a transparent subtype, so a value of the integer it turns out to be flows in and
out with no cast at all. What a program *has*, though, is usually a `usize` — a `sizeof`, a slice's
`len`, or arithmetic over them — and that is a different type from whatever C measured. The
conversion is the type's own name:

```sysl
@include("<stddef.h>")

c type
    Size = "size_t"

take(n: Size) -> Size = n

var xs: [3]u32 = [0, 0, 0]

println(take(Size(xs.len)) + Size(sizeof(u32)))
```

```output
7
```

**That spelling is the only portable one**, which is the whole reason it exists: the width is the
target's, so writing `u32(xs.len)` would be one configuration's answer copied into the source — the
transcription a `c type` is for abolishing. It is the ordinary case in a binding rather than a corner
of one: a queue's item size and a task's stack depth are both a number sysl worked out and C has a
typedef for.

The conversion is **written**, and an unwritten one is refused even where the widths happen to agree
on the machine in front of you:

```sysl
@include("<stddef.h>")

c type
    Size = "size_t"

take(n: Size) -> Size = n

var n: usize = 3

println(take(n))
```

```error
'n' of 'take' is Size, but usize was given
```

A silent narrowing is exactly what breaks on the target where the typedef is sixteen bits, so it is
refused here where it can be seen. The rule is the same wherever a value is put — an argument, a
field, an element, an assignment — and for every other integer, however narrow, and every narrower
float into a measured `double`. Two things reach one unconverted: a literal, and a value of the very
integer it was measured as, which includes another `c type` measured as that integer. What leaves
one is its integer, so it widens *out* as that integer does (`val w: u128 = n`). The [contracts](/tour/contracts/) page has the general rule, of
which this is one case.

**What comes back is a width and a signedness.** Three things follow, and each was measured against
the C compiler rather than assumed:

- an **enum** is measurable and carries the signedness the C compiler chose for it;
- a **qualifier** needs no special case, so `const unsigned short` measures as `unsigned short`;
- plain **`char`** is asked about rather than assumed, since C leaves its signedness to the
  implementation — it is signed on an Apple arm64 machine and unsigned on many others.

**A `_Bool` arrives as `bool`**, the one answer that is not an integer and is still given: C means by
`_Bool` what sysl means by `bool`, and the two already cross as a single unsigned byte.

### `long double` — a float whose format is the machine's

**A float is measured for its format.** `float` and `double` are `f32` and `f64` everywhere, so a
typedef of one arrives as one. `long double` is the case that needs measuring: it is binary128 —
`f128` — on AArch64 Linux and Android, a bare AArch64 machine, RISC-V and WebAssembly, and a `double`
on Apple's arm64 and on Windows. So a binding of a `long double` function writes it once and is right
on each:

```sysl
c type
    LongDouble = "long double"

half(x: LongDouble) -> LongDouble = x / 2.0

println(half(3.0) == 1.5)
```

```output
true
```

On x86 `long double` is the x87 80-bit extended format, which sysl has no type for, so it is refused
there, naming the format:

```sysl target=x86_64-freestanding
c type
    LongDouble = "long double"
```

```error
is a 'long double' with 64 bits of significand on 'x86_64-freestanding' — the x87 extended format, which sysl has no type for
```

`f128` itself crosses to C as `fp128`, as clang passes a binary128 `long double`, and an exported
function taking one is declared `long double` in the header — on the machines where that is what
`long double` is. Elsewhere the export is refused, since C there has no binary128 type to spell it
with — and so is an `extern` that takes or answers one, a struct holding one included, because no C
compiler on that machine wrote the function it names:

```sysl target=aarch64-macos
extern "half" half(x: f128) -> real

println(half(1.0))
```

```error
'x' of the 'extern' 'half' is f128, and C on 'aarch64-macos' has no binary128 type to spell it with
```

A [function pointer](#a-functions-address--externa-b---r) whose signature takes or answers one is
refused on the same machines, wherever the program mentions its type, since C calls through it under
that signature:

```sysl target=aarch64-macos
extern "on_tick" on_tick(f: *extern(f128) -> real)

on_tick(null)
```

```error
parameter 1 of the function pointer type '*extern(f128) -> real' is f128, and C on 'aarch64-macos' has no binary128 type to spell it with
```

The `c type` above is the declaration that is right on both kinds of machine.

**A type C does not describe as an integer or a float is refused by name:**

```sysl
c type
    Handle = "void *"
```

```error
is not an integer type
```

A pointer, a struct and an array each already have an answer here — an address as `*T`, a struct as
an `opaque struct` — and each is better than a same-width integer standing in for it and losing what
it was.

## `sysl import-c` — the declarations, read out of the header

Everything above is written by hand, and for a large header most of it is transcription:
an `opaque struct` per handle, a `struct` per record, an `extern` per function, a `c const` per
number. [`sysl import-c`](/getting-started/cli/#import-c) writes that layer from the header itself,
asking clang what each declaration is, and nothing in what it writes is a number read off the machine
it ran on — every size, offset, enumerator and macro is a `c const` or `c type`, measured when the
module is built:

```c
typedef union fx_word { uint32_t u; float f; } fx_word;
struct fx_bits { unsigned a : 3; unsigned : 2; unsigned b : 5; };
static inline int fx_twice(int x) { return x * 2; }
```

becomes, with `--prefix fx_ --shim shim.c`,

```sysl
union Word
    u: u32
    f: f32

struct Bits
    a: u3 in u32
    _: u2 in u32
    b: u5 in u32

c const
    SIZEOF_WORD: usize = "sizeof(fx_word)"
    ALIGNOF_WORD: usize = "_Alignof(fx_word)"
    OFFSETOF_WORD_U: usize = "__builtin_offsetof(fx_word, u)"
    OFFSETOF_WORD_F: usize = "__builtin_offsetof(fx_word, f)"
    SIZEOF_BITS: usize = "sizeof(struct fx_bits)"
    ALIGNOF_BITS: usize = "_Alignof(struct fx_bits)"

@assert(sizeof(Word) == SIZEOF_WORD, "Word must match fx_word")
@assert(alignof(Word) == ALIGNOF_WORD, "Word must be aligned as fx_word is")
@assert(offsetof(Word, u) == OFFSETOF_WORD_U, "fx_word.u moved")
@assert(offsetof(Word, f) == OFFSETOF_WORD_F, "fx_word.f moved")
@assert(sizeof(Bits) == SIZEOF_BITS, "Bits must match struct fx_bits")
@assert(alignof(Bits) == ALIGNOF_BITS, "Bits must be aligned as struct fx_bits is")

extern "sysl_fx_twice" twice(x: i32) -> i32
```

and `shim.c`, compiled where it sits beside the module, holds the wrapper `fx_twice` needs, having no
symbol of its own:

```c
int sysl_fx_twice(int x) {
    return fx_twice(x);
}
```

**C's `const` on a pointer's target is a `*const`**, wherever the pointer is — a parameter, a field,
a result, a callback's own parameters — and at each level of a pointer to a pointer, through a
typedef as well. A `const` on the pointer itself says nothing about what it points at, so it writes
no `*const`:

```c
typedef struct fx_rec { const char *name; char *const fixed; } fx_rec;
typedef void (*fx_cb)(const char *msg, void *user);
const char *fx_label(const fx_rec *r, const char *const *argv, char *const *names, const int vals[]);
```

becomes, with `--prefix fx_`,

```sysl
struct Rec
    name: *const u8
    fixed: *u8

type Cb = *extern(*const u8, *u8) -> unit

extern "fx_label" label(r: *const Rec, argv: *const *const u8, names: *const *u8, vals: *const i32) -> *const u8
```

A `*u8` converts to a `*const u8`, so a program passes what it has; and a `const char *` result goes
straight into [`from_cstring`](/library/text/), which takes a `*const u8`.

**A macro that is a C string is a `c const` at `string`** ([a string is read too](#a-string-is-read-too)),
its right-hand side the macro's own name, so the joining of adjacent literals, every escape (`\n`,
`\x41`, octal) and a macro written out of other string macros are C's, settled when the module is built:

```c
#define FX_MAJOR "5"
#define FX_NAME "fx " FX_MAJOR "\n"
#define FX_NONE ""
```

becomes, with `--prefix fx_`,

```sysl
c const
    MAJOR: string = "FX_MAJOR"
    NAME: string = "FX_NAME"
    NONE: string = "FX_NONE"
```

An empty string is a string of no bytes, where an empty `#define` is a flag and bound to nothing. A
`u8"…"` literal is the same bytes as the plain one and binds the same. **A wide literal (`L"…"`,
`u"…"`, `U"…"`) is refused by name**, since its elements are not bytes and a `string` holds UTF-8 —
as is a macro of `char` pointer type that is no literal, an address (`#define P (buf)`), which no
`string` can hold. A function-like macro is wrapped or refused as before. Bytes that are not UTF-8
(`"\xff"`) are bound and then stopped by the line's own check when the module is built.

**The checks are the point.** Built for a target where `fx_word` or `struct fx_bits` is laid out
otherwise, the module stops at that record's `@assert`, naming it, rather than reading the wrong
bytes. What the generator cannot express it says, by name, on stderr and at the foot of the module —
a flexible array member, a record under `#pragma pack`, a macro whose parameters nothing types — and
it never guesses. The pleasant layer above, which decides ownership, nullability and callbacks,
is still a person's.

## What is deliberately absent

| absent | instead |
|---|---|
| an `fn(int) -> int` type for sysl's own callables | the `Fn` trait; `*extern` exists only where the representation is somebody else's to choose |
| a C header parser in the compiler | [`sysl import-c`](#sysl-import-c--the-declarations-read-out-of-the-header) asks clang for a header's declarations and writes the module of `extern`s, records and `c const`s, with `--shim` for the wrappers a `static inline` function or a function-like macro needs; nothing reads C at build time but clang, through `c const` and `c type` |
| a calling convention on an export | open — `@export` implies C's, and `interrupt` already built the shape a second one would take |
| a capability gate on an extern | open — an extern reaching libc plausibly needs `os`, and does not yet say so |

Both directions now exist. `extern` calls out of sysl and `@export` calls into it, which is what an
incremental replacement of a C codebase needs: the sysl side can sit underneath an existing C
program as readily as on top of an existing C library.

---

Next: [attributes and compile-time](/reference/attributes/).
