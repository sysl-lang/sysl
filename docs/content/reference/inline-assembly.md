---
title: Inline assembly
summary: Machine instructions, in an arm per architecture — where operands are values and the compiler owns the constraint string, the escaping, and the labels.
weight: 125
---

**Inline assembly is experimental, and outside the [stability promise](/getting-started/stability/).**
Everything below works and is checked against the compiler like every other page here. What it does
not have yet is a settled surface: a floating-point register class on the processors with no vector
registers is not built, and would add to the notation. Use it where it is needed, expect it to change between releases, and prefer a
construct from the stable part of the language where one will do.

`asm` reaches the instructions no library can wrap: privileged instructions, instructions that talk
to a bus rather than to memory, and the few that reconfigure the machine the program is running on.
It is the one construct that steps outside the language, and it is designed so that doing so costs
as little as possible: you supply the instructions, and nothing else.

**The compiler supplies the rest.** Which register an operand lands in, how the value gets there,
what the block destroys, how a label avoids colliding with a second expansion of the same block, and
how an operand is spelled in the emitted template are all things the compiler knows. Written by
hand, each would be a comment that nothing checks.

sysl does **not** ship named functions such as "disable interrupts" or "flush the TLB" that expand
to each machine's instruction. Assembly is the primitive; the architecture layer above it is ordinary
sysl that you write, and the language makes that layer *checkable*.

## One arm per architecture

An `asm` statement is a head with architecture arms indented under it. Exactly one is selected — the
one naming the processor being compiled for — and the others contribute nothing:

```sysl
arch_cli()
    asm
        [x86_64]           "cli"
        [aarch64]          "msr daifset, #2"
        [riscv64, riscv32] "csrci mstatus, 8"
        [thumb]            "cpsid i"
        [craft]
            "csrr t0, status"
            "li t1, -3"
            "and t0, t0, t1"
            "csrw status, t0"
            clobbers "t0", "t1"
        [wasm32]           unavailable "a wasm module has no interrupts to disable"
```

An arm names one processor or several, spelled as [`#if`](/reference/attributes/) spells them:
`aarch64`, `x86_64`, `riscv64`, `riscv32`, `thumb`, `x86`, `wasm32`, `craft`. Any other name is an
error.

**An arm selects a processor; differences between cores of one processor are handled with `#if`.**
Every Arm target is `thumb`, from a Cortex-M0+ with no floating-point registers to a Cortex-M7 with
double-precision ones. The arm stays `[thumb]`, and the lines that touch those registers sit behind
[`#if fpu`](/reference/attributes/#the-symbols-are-derived-from-the-target-and-the-set-is-closed)
inside it, resolved before the statement is parsed.

**`wasm32` is not a processor**, and its arm never carries instructions: a wasm module has no
registers to name and no assembler behind it. Its arm is always empty or `unavailable` (both forms
are shown below), which is a reminder that the arms select *targets* rather than chips.

**`craft` is a 16-bit processor with a deliberately small instruction set.** It has three-operand
arithmetic and eight registers, so `mv` and `add` are spelled as on RISC-V. It has no logical
immediate and no bit-clear on a control register, so clearing one bit of `status` takes a
read-modify-write through two scratch registers rather than the single instruction the other
machines use.

**`riscv32` and `thumb` are the two halves of one board**, which is why they usually appear
together below. The RP2350 boots either a pair of Cortex-M33 cores or a pair of RV32IMAC cores, and
microcontrollers are where inline assembly is used most. The Arm arm is named `thumb` rather than
`arm` because a Cortex-M executes only Thumb code; an arm written for A32 would assemble for a
machine that cannot run it.

Here is a complete program. `yield`, `pause` and `nop` are each their machine's hint that a loop is
spinning, which is about as small as a real use of this construct gets:

```sysl
spin_hint()
    asm
        [x86_64]           "pause"
        [aarch64, thumb]   "yield"
        [riscv64, riscv32] "nop"
        [craft]            "nop"
        [wasm32]

spin_hint()
println("hinted")
```

```output
hinted
```

A program wanting the hint itself calls [`sysl.sync.spin_hint()`](/library/sync/#spin_hint), which is
this function with RISC-V's real `pause` in place of the `nop`.

**Arms use square brackets rather than a `match` arm's `->`.** sysl writes brackets around things
resolved at compile time, such as a type parameter list or `Option[T]`, and writes the arrow between
a runtime pattern and its body. An architecture is not a value being tested: the arms not chosen do
not appear in the output at all.

## Every architecture needs an answer

The arms must cover every processor a target can be built for, not only the one the current build
targets. A missing arm is an error on **every** build:

```sysl
halt()
    asm
        [x86_64] "hlt"

halt()
```

```error
this assembly has no arm for 'aarch64', 'riscv64', 'riscv32', 'thumb', 'wasm32' or 'craft'
```

`#if` follows the same principle: every condition is checked in the skipped branches as well as the
taken one. Here the check goes beyond whether a branch *parses* to whether one *exists*, so a
forgotten processor is reported to the author who forgot it, not to whoever first builds for the
machine that was left out.

### When there is genuinely no answer

Some assembly is unportable in principle rather than by omission. `outb` and `inb` exist only on
x86; every other processor here reaches devices through memory and has no equivalent. Such an arm
says so, and says why:

```sysl
port_out(port: u16, value: u8)
    asm
        [x86_64]
            "outb {value}, {port}"
            in port : "dx"
            in value : "al"
        [aarch64, riscv64, riscv32, thumb, craft, wasm32] unavailable "port I/O is x86-only; devices are reached through memory"
```

An x86-64 build compiles that. A build for a processor the `unavailable` arm covers is refused, and
the reason appears in the diagnostic. Leaving the arm out instead would fail *every* build:

```sysl target=aarch64-macos
port_out()
    asm
        [x86_64] "outb %al, %dx"
        [aarch64, riscv64, riscv32, thumb, craft, wasm32] unavailable "port I/O is x86-only; devices are reached through memory"

port_out()
```

```error
port I/O is x86-only; devices are reached through memory
```

### When the answer is no instruction

An arm with nothing under it is also an answer: this processor needs no instruction. A memory
barrier is free on a machine that never reorders the accesses in question, and `unavailable` would
be wrong there, because the operation is available and simply costs nothing.

```sysl
barrier()
    asm
        [x86_64]
        [aarch64]          "dmb ish"
        [thumb]            "dmb sy"
        [riscv64, riscv32] "fence rw, rw"
        [craft]
        [wasm32]
```

An empty arm cannot be confused with a forgotten one: a forgotten arm is absent, and an absent arm
is the error above.

## Operands are values, not registers

An operand names a variable already in scope, gives its direction, and gives the register class or
the machine register it must occupy. The template refers to it by that same name in braces:

```sysl
copy(n: int) -> int
    var v = 0
    asm
        [x86_64]
            "movl {n}, {v}"
            in n : reg
            out v : reg
        [aarch64, thumb]
            "mov {v}, {n}"
            in n : reg
            out v : reg
        [riscv64, riscv32, craft]
            "mv {v}, {n}"
            in n : reg
            out v : reg
        [wasm32] unavailable "there are no registers for an operand to land in"
    v

println(copy(7))
```

```output
7
```

`reg` means *any general-purpose register the allocator chooses*. The other class, `vreg`, is any
vector register, and is [below](#a-vector-register). Where an instruction requires a particular
register, name it, in quotes, because it is the assembler's name and not sysl's:

```sysl
out_byte(port: u16, value: u8)
    asm
        [x86_64]
            "outb {value}, {port}"
            in port : "dx"
            in value : "al"
        [aarch64, riscv64, riscv32, thumb, craft, wasm32] unavailable "port I/O is x86-only"
```

**A bare word belongs to sysl and a quoted word belongs to the assembler.** That rule settles every
case in the construct: `reg` is a class the language names, `"dx"` is a register only the assembler
knows, and instruction text is quoted because sysl does not read it.

The class slot is required, even where `reg` is the obvious answer. Writing it keeps every operand
line the same shape, so `vreg` is a peer of `reg` rather than an exception to a hidden default.

**The `:` here is not a type annotation.** An operand names a variable that already has a type, so
there is nothing to declare; the slot holds a class or a register.

### An operand is spelled at its width

`{name}` becomes the register the operand landed in, named at the operand's own width. On AArch64,
where every register has a 64-bit name and a 32-bit one, an operand of 32 bits or fewer is its `w`
register and a 64-bit one or a pointer its `x` register. On x86-64 the width picks among `%rax`,
`%eax`, `%ax` and `%al` the same way. RISC-V and Thumb registers have one name each. So the
instruction's operand sizes follow the types written, and a `u32` byte swap is the 32-bit `rev`:

```sysl
swap(n: u32) -> u32
    var v: u32 = 0
    asm
        [aarch64, thumb]
            "rev {v}, {n}"
            in n : reg
            out v : reg
        [x86_64]
            "movl {n}, {v}"
            "bswapl {v}"
            in n : reg
            out v : reg
        [riscv64, riscv32, craft, wasm32] unavailable "no single byte-reverse instruction"
    v

println(swap(0x11223344) == 0x44332211)
```

```output
true
```

### What an operand may be

An operand must be a plain variable whose type fits its class. A `reg` holds an integer, a pointer
or `bool`; a `vreg` holds a vector or a float, on the processors that have one
([below](#a-vector-register)). Each is told the other's name when it is given the wrong kind of
value:

```sysl
f(v: <16>u8)
    asm
        [aarch64, x86_64]
            "nop"
            in v : reg
        [riscv64, riscv32, thumb, craft, wasm32] unavailable "not shown here"

f(1)
```

```error
'v' is a vector, which lives in a vector register rather than a general-purpose one. Write 'vreg' for its class
```

**A name bound by `ref` is not an operand.** It names storage somewhere else rather than a variable
of its own, so there is no slot for the register to be loaded from or stored back to:

```sysl
f()
    var xs = [1, 2, 3]
    ref r = xs[1]
    var v = 0
    asm
        [x86_64]
            "movl {r}, {v}"
            in r : reg
            out v : reg
        [aarch64, thumb]
            "mov {v}, {r}"
            in r : reg
            out v : reg
        [riscv64, riscv32, craft]
            "mv {v}, {r}"
            in r : reg
            out v : reg
        [wasm32] unavailable "there are no registers for an operand to land in"

f()
```

```error
'r' is bound by 'ref', so it names storage somewhere else rather than a variable of its own, and there is nothing here for an operand to be. Copy it into a 'var' first, and write that back afterwards if the instructions set it
```

Copy it into a `var`, give the instructions that, and write the result back through the `ref` if
they set it:

```sysl
f()
    var xs = [1, 2, 3]
    ref r = xs[1]
    var n = r
    var v = 0
    asm
        [x86_64]
            "movl {n}, {v}"
            in n : reg
            out v : reg
        [aarch64, thumb]
            "mov {v}, {n}"
            in n : reg
            out v : reg
        [riscv64, riscv32, craft]
            "mv {v}, {n}"
            in n : reg
            out v : reg
        [wasm32] unavailable "there are no registers for an operand to land in"
    r = v + 40
    println(xs[0], xs[1], xs[2])

f()
```

```output
1 42 3
```

Reading and writing the same variable through an `in` and an `out` is refused, because that is two
operands and possibly two registers; the instructions would read one and write the other. The
spelling that means one register is [`inout`](#an-operand-both-read-and-written):

```sysl
f()
    var n = 1
    asm
        [x86_64]
            "addl {n}, {n}"
            in n : reg
            out n : reg
        [aarch64, thumb, riscv64, riscv32, craft]
            "add {n}, {n}, {n}"
            in n : reg
            out n : reg
        [wasm32] unavailable "there are no registers for an operand to land in"

f()
```

```error
both read and written here
```

Only the **selected** arm's operands are checked, since the others describe machines this build does
not target. A mistake in an arm is therefore reported by a build for that arm's processor.

### An operand both read and written

`inout` is one operand that arrives holding a variable and leaves holding what the instructions put
in its register. It is the shape of every two-operand instruction, which overwrites its first
operand, and of a read-modify-write on three-operand machines:

```sysl
bump(n: int) -> int
    var v = n
    asm
        [aarch64, thumb, riscv64, riscv32, craft]
            "add {v}, {v}, {v}"
            inout v : reg
        [x86_64]
            "addl {v}, {v}"
            inout v : reg
        [wasm32] unavailable "there are no registers for an operand to land in"
    v

println(bump(21))
```

```output
42
```

**`inout a -> b` reads `a` and leaves the result in `b`.** The two names are one register, so in
the instructions `{a}` and `{b}` are the same text; write whichever reads better. `a` is only read,
so it may be a `val` or a parameter, and `b` must be a `var`. This is a tied operand: the value goes
in through one variable and comes out through another, and nothing is copied by hand:

```sysl
sum(acc: int, x: int) -> int
    var total = 0
    asm
        [aarch64, thumb, riscv64, riscv32, craft]
            "add {total}, {total}, {x}"
            inout acc -> total : reg
            in x : reg
        [x86_64]
            "addl {x}, {total}"
            inout acc -> total : reg
            in x : reg
        [wasm32] unavailable "there are no registers for an operand to land in"
    total

println(sum(40, 2))
```

```output
42
```

**The two sides of a tie are one type**, since they are one register, loaded at one type and
stored back at the other:

```sysl
widen(a: u32) -> u64
    var b: u64 = 0
    asm
        [aarch64, x86_64]
            "nop"
            inout a -> b : reg
        [riscv64, riscv32, thumb, craft, wasm32] unavailable "not shown here"
    b

widen(1)
```

```error
'a' is uint and 'b' is ulong, but an 'inout' leaves its result in the register it read, so the two sides are one type
```

**An empty block with an `inout` is a barrier.** The compiler cannot see what the block did to the
value, so it cannot reason about what the value is afterwards. This is what constant-time code uses
to stop the optimizer from turning a mask computed without branches back into a branch:

```sysl
opaque(x: usize) -> usize
    var v = x
    asm
        [aarch64, x86_64, riscv64, riscv32, thumb, craft]
            ""
            inout v : reg
        [wasm32] unavailable "a wasm module has no registers to hide a value in"
    v

// Every bit of the mask is the condition, and no branch reads the condition.
select(bit: usize, a: usize, b: usize) -> usize
    val mask = opaque(0 -% bit)
    (a & mask) | (b & ~mask)

println(select(1, 7, 9), select(0, 7, 9))
```

```output
7 9
```

### A vector register

`vreg` is any vector register: on AArch64 a `v` register, and on x86-64 an `xmm` register. It holds a
[vector](/reference/vectors/) that is exactly one register wide, or an `f32` or `f64` as a scalar.
This is where the instructions no library wraps generically are: AES, SHA, polynomial multiplication
for CRCs and GCM, and the table lookups.

`{name}` is spelled as the machine writes the register for its type. On AArch64 a vector is `v0` and
the arrangement follows it in the text (`{s}.16b`); an `f32` is `s0` and an `f64` is `d0`. On x86-64
every value in the class is `%xmm0`. Here is one round of AES on each machine, checked against the
worked example in FIPS-197 (Appendix B, the state after the first round's MixColumns):

```sysl
aes_round(state: <16>u8, key: <16>u8) -> <16>u8
    var s = state
    asm
        [aarch64]
            "aese {s}.16b, {key}.16b"
            "aesmc {s}.16b, {s}.16b"
            inout s : vreg
            in key : vreg
        [x86_64]
            "pxor {key}, {s}"
            "pxor %xmm15, %xmm15"
            "aesenc %xmm15, {s}"
            inout s : vreg
            in key : vreg
            clobbers "xmm15"
        [riscv64, riscv32, thumb, craft, wasm32] unavailable "no AES instructions in this class"
    s

val input: <16>u8 = [0x32, 0x43, 0xf6, 0xa8, 0x88, 0x5a, 0x30, 0x8d,
                     0x31, 0x31, 0x98, 0xa2, 0xe0, 0x37, 0x07, 0x34]
val key: <16>u8 = [0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0xd2, 0xa6,
                   0xab, 0xf7, 0x15, 0x88, 0x09, 0xcf, 0x4f, 0x3c]
val out = aes_round(input, key)

println(out[0], out[1], out[2], out[3], out[15])
```

```output
4 102 129 229 76
```

The two machines' instructions divide a round differently. AArch64's `aese` adds the key *before*
substituting, and x86-64's `aesenc` adds it *after* mixing. The x86-64 arm therefore adds the key
first itself, and gives `aesenc` a zero key.

**One register's worth is the rule.** On AArch64 that is a vector of 64 bits (a `d` register, `.8b`
or `.2s`) or 128 bits (a `q` register, `.16b` or `.4s`). On x86-64 it is 128 bits, because the wider
`ymm` and `zmm` registers are not on every x86-64. A lane is an integer of 8 to 64 bits or a float. A
vector of any other width is refused, and it goes through memory or is split into several operands:

```sysl
f(a: <4>u8)
    asm
        [aarch64]
            "nop"
            in a : vreg
        [x86_64, riscv64, riscv32, thumb, craft, wasm32] unavailable "not shown here"

f(1)
```

```error
'a' is <4>byte, 32 bits, and a vector register here holds 64 or 128 bits
```

An integer, a pointer or `bool` is told to use `reg`:

```sysl
f(n: int)
    asm
        [aarch64, x86_64]
            "nop"
            in n : vreg
        [riscv64, riscv32, thumb, craft, wasm32] unavailable "not shown here"

f(1)
```

```error
'n' is int, which lives in a general-purpose register — 'vreg' holds vectors and floats. Write 'reg' for its class
```

**The other processors have no vector register class**, and a `vreg` there is refused with a reason.
Thumb's floating-point registers hold no vectors, RISC-V's vector registers have no fixed width, and
a build with `general_regs_only` has turned the registers off. A float on those machines goes through
an integer of the same width, as before.

## A constant in a function's block

An operand is a value the program holds while it runs. Some of what an instruction says is not a
value at all but part of its spelling: an immediate, the option word of a barrier, the name of a
system register. **A `{name}` that no operand of the arm declares, and that names a constant in
scope, is written into the instruction's text.** The constant may be a `const` parameter of the
function, a value parameter in brackets, a `const` in the function, or a `const` of the module:

```sysl
add(const by: int, n: int) -> int
    var v = n
    asm
        [aarch64]
            "add {v}, {v}, #{by}"
            inout v : reg
        [riscv64, riscv32]
            "addi {v}, {v}, {by}"
            inout v : reg
        [x86_64]
            "addl ${by}, {v}"
            inout v : reg
        [thumb, craft, wasm32] unavailable "not shown here"
    v

println(add(2, 40))
println(add(-1, 40))
```

```output
42
39
```

`{v}` is an operand, and the compiler picks its register. `{by}` is declared by nothing, and it is
a `const` parameter, so each call's instruction carries its own number: `#2` in one copy of the
function and `#-1` in the other. What is written depends on the constant's type:

| the constant is | what is written | example |
|---|---|---|
| an integer | its decimal digits, with a `-` if negative | `#{by}` → `#2` |
| a `bool` | `1` or `0` | `#{on}` → `#1` |
| a variant of a simple enum | the variant's name, whatever number it stands for | `{opt}` → `ish` |
| a string | its text | `{reg}` → `tpidr_el0` |

A simple enum is how a function takes one of a fixed set of words, and a string is how it takes any
word. Each is checked by the assembler once it is in place:

```sysl build=c target=aarch64-freestanding
enum Barrier
    sy
    ish
    ishst

sync(const opt: Barrier)
    asm
        [aarch64]
            "dsb {opt}"
        [x86_64, thumb, riscv64, riscv32, craft, wasm32] unavailable "aarch64 only"

read(const reg: string) -> u64
    var v: u64 = 0
    asm
        [aarch64]
            "mrs {v}, {reg}"
            out v : reg
        [x86_64, thumb, riscv64, riscv32, craft, wasm32] unavailable "aarch64 only"
    v

@export("kmain")
kmain() -> u64
    sync(ishst)
    read("tpidr_el1")
```

The assembler reads `dsb ishst`, and an `mrs` naming `tpidr_el1`. A brace inside a string is written as that
brace and opens no placeholder.

**A declared operand always wins.** The operands of the arm are looked at first, so a block's
`{name}` means the operand wherever one is declared under that name, whatever constants are in
scope. Among constants the nearest binding is the one written, as everywhere else: a `const` in the
function, then the function's parameters, then the module's.

**Only a constant is written.** A variable, an ordinary parameter and module storage hold their
values while the program runs, and the text is settled while compiling. A variable hides a constant
of its name here as it does in any expression. Such a name must be an operand, and the refusal says
so:

```sysl
bump(by: int, n: int) -> int
    var v = n
    asm
        [aarch64, riscv64, riscv32, x86_64]
            "add {v}, {v}, {by}"
            inout v : reg
        [thumb, craft, wasm32] unavailable "not shown here"
    v

println(bump(2, 40))
```

```error
'{by}' names an operand this assembly does not declare. Add 'in by : reg' or 'out by : reg', or write the brace as part of an instruction some other way
```

A constant of another kind (a float, a `char`) has no text an instruction takes, and is refused:

```sysl
const HALF = 0.5

load()
    asm
        [aarch64, riscv64, riscv32, x86_64]
            "mov x0, #{HALF}"
        [thumb, craft, wasm32] unavailable "not shown here"

load()
```

```error
'{HALF}' is a float, which cannot be written into the instructions: a constant named in an 'asm' block is an integer or a 'bool', written as a number, a simple enum's variant, written as its name, or a string, written as its text
```

Only the arm being built is read, so a constant another machine's arm names is not asked for.
[A block at the top of a file](#a-constant-is-written-into-the-text) has no operands, and writes
the same constants in the same way.

## What the block destroys

An arm may name registers it destroys beyond its operands:

```sysl
f()
    asm
        [x86_64]
            "nop"
            clobbers "rax", "rdx"
        [aarch64, riscv64, riscv32, thumb, craft, wasm32] unavailable "x86 only here"
```

Registers have to be named. "Everything is clobbered" is a legal assumption but a useless one, so
the registers an arm destroys are the one part of its effect you must state.

**Memory and the condition flags are assumed clobbered unless the arm says otherwise.** The
assumption is deliberately conservative: it costs some optimization across a few instructions, while
wrongly assuming them preserved leaves a stale value where the block overwrote it, which is a wrong
answer that is very hard to trace. An arm whose instructions leave one of them alone says so, on a
line of its own beside `clobbers`:

| line | what the arm promises | what the code around it may do |
|---|---|---|
| `preserves flags` | the condition flags leave as they arrived | keep a comparison's answer in the flags across the block |
| `preserves memory` | it may read memory and writes none | keep a value it loaded before the block, instead of loading it again |
| `avoids memory` | it neither reads nor writes memory | that, and treat the block as touching nothing a pointer reaches |
| `writes p, q` | it writes memory only through the operands `p` and `q`, and may read any | leave uncounted a reference that no store through `p` or `q` could replace |

`preserves memory, flags` says both on one line. `avoids memory` is the stronger of the first two memory
claims, and wins where both are written. The processor's own state is not memory: an instruction
that writes a system register or masks interrupts still `avoids memory`. The instruction alone avoids memory, but a mask used to bound a critical section must keep the memory clobber, which is why `IrqLock` claims only `preserves flags`.

```sysl
quiet()
    asm
        [aarch64, x86_64]
            "nop"
            avoids memory
            preserves flags
        [riscv64, riscv32, thumb, craft, wasm32] unavailable "not shown here"

sum(p: *int) -> int
    val before = *p
    quiet()
    before + *p

var n = 21
println(sum(&n))
```

```output
42
```

Without the claim `sum` reads `*p` twice, since the block might have written it; with it, once.
A reference, string or buffer read out of storage is likewise counted while a block that may write
memory runs, here or in a function called: the block may overwrite what kept it alive.

In a [scope that lends](/reference/memory/#a-scoped-thread-may-be-lent-a-reference) the claim decides
what may run. `clobbers "memory"` is refused there; a block that says nothing is refused only where a
writable pointer it is handed may lead to what is lent; one that says `preserves memory` or
`avoids memory` is accepted; and one with a `writes` line is judged by the operands on it alone.

**A claim never lets the block be dropped.** A block that claims everything is still run, where it
is written and as many times as it is written: two `wfi` in a row that avoid memory and preserve
the flags are two instructions in the program.

**A claim is a promise, and the instructions are not read to check it.** A `preserves flags` over an
`adds`, or an `avoids memory` over a store through a pointer, compiles and is a wrong program. What
is checked is that an arm does not contradict itself, in every arm, whichever machine is being
built for:

```sysl
f()
    asm
        [x86_64]
            "nop"
            preserves flags
            clobbers "eflags"
        [aarch64, riscv64, riscv32, thumb, craft, wasm32] unavailable "x86 only here"

f()
```

```error
'preserves flags' says this arm leaves the condition flags as it found them, and 'clobbers "eflags"' says it destroys them. Keep the one that is true of the instructions
```

The flags go by `cc`, `flags`, `eflags`, `rflags`, `nzcv`, `cpsr` and `apsr` in a `clobbers` line.
Either memory claim beside `clobbers "memory"` is refused the same way:

```sysl
f()
    asm
        [aarch64]
            "nop"
            avoids memory
            clobbers "memory"
        [x86_64, riscv64, riscv32, thumb, craft, wasm32] unavailable "aarch64 only here"

f()
```

```error
'avoids memory' says this arm writes no memory, and 'clobbers "memory"' says it may write any. Keep the one that is true of the instructions
```

### Naming what a block writes through

A block that stores its result says which of its pointers it stores through, with `writes` and the
names of the operands:

```sysl
struct Total
    label: string
    sum: int

// `into[i] += n` for the two elements.
bump(into: *int, n: int)
    asm
        [aarch64]
            "ldp w9, w10, [{into}]"
            "add w9, w9, {n}"
            "add w10, w10, {n}"
            "stp w9, w10, [{into}]"
            in into : reg
            in n : reg
            writes into
            clobbers "x9", "x10"
        [x86_64]
            "addl {n}, ({into})"
            "addl {n}, 4({into})"
            in into : reg
            in n : reg
            writes into
        [riscv64, riscv32, thumb, craft, wasm32] unavailable "not shown here"

describe(t: &Total) -> string
    val label = t.label
    var pair = [t.sum, t.sum]

    bump(&pair[0], 2)
    s"$label ${pair[0] + pair[1]}"

println(describe(Total("both", 19)))
```

```output
both 42
```

`bump` writes only `int`s, so `describe` reads `label` out of storage without counting it: no store
through a `*int` could replace a string. Without the `writes` line it would be counted.

**A block writes through an operand as a store through that pointer would.** It may write what the
pointer points at when the block starts and, where that is an element of an array or a view, the other
elements, each as a value of the type the pointer names. What a pointer stored *there* leads to is not
included, and neither is the field beside the one it points at. An `inout` pointer the instructions move
along is still the pointer that went in. Stores to the stack the block itself makes room for and gives
back are its own, and need no name.

**The type the operand's pointer names is part of the promise.** A pointer made by `ptr_cast` is one to
the type it was cast to, so `writes p` on a `*u64` says the block stores numbers there. A block that
stores a reference, a string or anything else that holds one through a `*u64` cannot truthfully say
`writes p`: it takes a pointer to what it stores (a `*&T`, a `*string`), or it carries no `writes` line
and is taken to write anything. The compiler cannot check this, and with a claim that is not true a
value read before the block can be freed while it is still in use.

What is written still counts as written. Where the operand is a `**T`, a `*&T` or a pointer to a struct
that holds a string, everything of those types read out of storage is counted while the block runs, as
it is around the same store written in sysl. Memory is still assumed clobbered, so a plain value loaded
before the block is loaded again after it.

The names are operands the arm reads. An `out` operand points at nothing when the instructions start,
an integer has no storage to write, and a `*const` pointer is not written through, so each is refused:

```sysl
f(from: *const int)
    asm
        [aarch64]
            "str wzr, [{from}]"
            in from : reg
            writes from
        [x86_64]
            "movl $0, ({from})"
            in from : reg
            writes from
        [riscv64, riscv32, thumb, craft, wasm32] unavailable "not shown here"

var n = 1
f(&n)
```

```error
'from' is a '*const int', which is only read through, so this arm cannot say it writes through it
```

A `writes` line beside `preserves memory`, `avoids memory` or `clobbers "memory"` is a contradiction,
and is refused as one.

### What the flags are

**"The flags" are the processor's own.** On AArch64 and Thumb they are NZCV, the top of the status
register. On x86-64 they are EFLAGS, and with it the direction flag and the x87 status word, which
are clobbered and preserved together. RISC-V and WebAssembly keep no flags, so nothing is assumed
clobbered for them and `preserves flags` is accepted and changes nothing.

## What the compiler owns

**Operand substitution and its escaping.** `$` is LLVM's operand marker, so a `$` you write, such as
an x86 immediate in `movq $1, %rsi`, is doubled by the compiler. A doubled brace is a literal brace,
which matters on ARM, where register lists are written `{r0-r3}`: `push {{lr}}` emits `push {lr}`.

**Label uniqueness.** A label in an arm is local to that arm's expansion, and a block emitted twice
gets two distinct labels. In plain inline assembly a label is a global symbol, and a second copy of
the block is a duplicate definition that the assembler rejects.

**Line joining.** Instructions are separate strings on separate lines, and each line can carry a
comment. A routine of several instructions stays readable instead of being written on one line with
`\n` between the instructions.

**The constraint string**, which you never write. A constraint that disagrees with the instruction
text cannot be detected by reading either one.

**Every output gets a register of its own.** The compiler does not read the instructions, so it
cannot know whether they finish reading the inputs before they write an output, and an output that
shares an input's register gives a wrong answer exactly when they do not. No output is ever given
the register an input arrives in (LLVM's *early-clobber*, `=&r`), so an arm may write its output
first and read an input afterwards:

```sysl
seven_plus(level: int) -> int
    var old = 0
    asm
        [aarch64]
            "mov {old}, #7"
            "add {old}, {old}, {level}"
            in level : reg
            out old : reg
        [x86_64]
            "movq $7, {old}"
            "addq {level}, {old}"
            in level : reg
            out old : reg
        [riscv64, riscv32]
            "li {old}, 7"
            "add {old}, {old}, {level}"
            in level : reg
            out old : reg
        [thumb, craft, wasm32] unavailable "not shown here"
    old

println(seven_plus(1))
```

```output
8
```

The one exception is an output bound to the same machine register as an input, as in
`in n : "eax"` and `out v : "eax"`, which states that the two share it. An `inout` is not an
exception: its register is its own, and it shares it with no other input.

**An output that is a pointer may be any pointer that went in.** For the same reason, that the
compiler does not read the instructions, the
[borrow check](/reference/memory/#a-borrowed-pointer-cannot-escape) takes such an output to be made of
every pointer among the inputs. An `inout a -> b` reads `a` and writes `b`, so it is both. Unless the
arm says `avoids memory`, the output may also be a pointer read from where one of the inputs points. So
the address of a local does not leave its function by way of a block:

```sysl
var last: *int = null

remember()
    var n = 5
    val p = &n
    var q: *int = null

    asm
        [aarch64, thumb]
            "mov {q}, {p}"
            in p : reg
            out q : reg
            avoids memory
        [x86_64]
            "movq {p}, {q}"
            in p : reg
            out q : reg
            avoids memory
        [riscv64, riscv32]
            "mv {q}, {p}"
            in p : reg
            out q : reg
            avoids memory
        [craft, wasm32] unavailable "not shown here"

    last = q

remember()
```

```error
which outlives 'remember'
```

A pointer that goes in is lent for the block, as one handed to an `extern` is. **An arm that may write
memory** — one that says neither `preserves memory` nor `avoids memory` — may also store it where
another of its inputs points, if what is there can hold a pointer: `str {p}, [{slot}]` with a
`slot: **int` puts `p` in the caller's storage, and a local's address may not go there. A `writes` line
leaves only the inputs it names to be stored through. A store to
module storage that the instructions name by a symbol of their own is not seen.

**An integer output is a number**, whatever the instructions made it from. An
[address carried as an integer](/reference/memory/#an-address-as-an-integer-leaves-the-analysis) is
outside the borrow check, and so is an address that goes in as one. An output declared `usize` is how
a block says that what it computes is not to be followed.

## The words this construct uses

None of them is reserved. `asm`, `unavailable`, `out`, `inout`, `reg`, `vreg`, `clobbers`,
`preserves`, `avoids`, `writes`, `memory` and `flags` are contextual: each is recognized in exactly one position and is an ordinary identifier everywhere
else, including in any other position inside an assembly block.

```sysl
f() -> int
    var out = 1
    var reg = 2
    var clobbers = 3
    var asm = 4
    var inout = 5
    var vreg = 6
    var preserves = 7
    var avoids = 8
    var memory = 9
    var flags = 10
    var writes = 11
    out + reg + clobbers + asm + inout + vreg + preserves + avoids + memory + flags + writes

println(f())
```

```output
66
```

`in` is already a reserved word, used in `for x in xs`, and is reused here.

## Where assembly may not go

**Not in a `require` or `ensure` condition.** No check is needed, because there is no way to write
it: a contract's condition is an expression and assembly is a statement. A contract is a claim the
compiler reasons about, and an assembly block is exactly what it cannot reason about, so you can
rely on the two never meeting.

**The compiler does not interpret a block's contents, including whether control returns.** It does
not read the instructions, so it cannot know that a jump to a reset vector never returns, and it
does not try. A function declared `-> never` with an assembly body is taken at its word, like any
other function declared not to return:

```sysl
arch_reset() -> never
    asm
        [x86_64]
            "cli"
            "1: hlt"
            "jmp 1b"
        [aarch64]
            "msr daifset, #2"
            "1: wfi"
            "b 1b"
        [thumb]
            "cpsid i"
            "1: wfi"
            "b 1b"
        [riscv64, riscv32]
            "csrci mstatus, 8"
            "1: wfi"
            "j 1b"
        [craft]
            "csrr t0, status"
            "li t1, -3"
            "and t0, t0, t1"
            "csrw status, t0"
            "wfi"
            clobbers "t0", "t1"
        [wasm32] unavailable "a wasm module cannot halt its host"
```

Keeping that promise is the author's responsibility, as is the correctness of the instructions
themselves.

## Assembly at the top of a file

Some code has to run before there is a function to run it in. The first instructions a processor
executes after reset have no stack yet, and a function, even one whose body is a single `asm` block,
may save a register on the stack before its first instruction. An exception vector table is not a
function at all: it is sixteen 128-byte slots on a 2 KiB boundary. Both are written as an `asm`
block at the **top of a file**, outside every function:

```sysl build=c target=aarch64-freestanding
@section(".text.boot")
asm
    [aarch64]
        ".globl _start"
        "_start:"
        "adrp x0, __stack_top"
        "add x0, x0, :lo12:__stack_top"
        "mov sp, x0"
        "b kmain"
    [x86_64, thumb, riscv64, riscv32, craft, wasm32] unavailable "this kernel boots on aarch64 only"

@align(2048)
@section(".text.vectors")
asm
    [aarch64]
        ".globl vectors"
        "vectors:"
        ".rept 16"
        "b ."
        ".balign 128"
        ".endr"
    [x86_64, thumb, riscv64, riscv32, craft, wasm32] unavailable "this kernel boots on aarch64 only"

extern "vectors" vectors()

@export("kmain")
kmain() -> int = 0
```

The block has the same arms as one inside a function, selected the same way, and every processor
still needs an answer. The difference is that **nothing surrounds it**: the assembler emits the
instructions on their own, once, in the order the files were read.

- **A label is a symbol, exactly as written.** A block at the top of a file is emitted exactly once,
  so its labels are not renamed. `_start` and `vectors` above are the names that a linker script,
  the processor and sysl code refer to; sysl code reaches one through an `extern`.
- **`$` is an ordinary character**, since there are no operands for it to mark, and **a doubled
  brace is still a literal brace**, so `push {{lr}}` means the same at the top of a file as inside a
  function. A single brace pair names a constant, described below.
- **It is never omitted.** Nothing in the program refers to a block, so reachability does not apply:
  every block in every file of the build is emitted, including in a `build-c` archive. A block in a
  [`@tests` file](/reference/attributes/) is test scaffolding, and only a test build carries it.
- **It belongs to the module even in the file a program starts in**, so a file holding nothing but a
  block and declarations does not become the program's entry file.

`@section("...")` places the instructions: they are bracketed by `.pushsection` and `.popsection`,
so whatever follows returns to the previous section. As elsewhere, the name is spelled as the target
spells it, and the assembler derives the section's flags from the name (`.text.boot` is code), so a
code section is named under `.text`. `@align(n)` starts the block on an `n`-byte boundary, inside the
section when there is one; `n` is a constant power of two. These are the only two annotations a block
accepts.

### A constant is written into the text

There are no operands at the top of a file, but there are constants: **`{NAME}` names a `const` in
scope, and the compiler writes its value into the instructions**, exactly as
[a function's block](#a-constant-in-a-functions-block) writes one. This lets a layout shared between the assembly and a struct be stated once. The entry code of an exception
handler reserves a frame and saves registers at fixed offsets; written with `sizeof` and `offsetof`,
the assembly follows any field added to `Frame`:

```sysl build=c target=aarch64-freestanding
struct Frame
    regs: [30]u64
    elr: u64
    spsr: u64

const FRAME = sizeof(Frame)
const ELR = offsetof(Frame, elr)

@section(".text.vectors")
asm
    [aarch64]
        ".globl trap_entry"
        "trap_entry:"
        "sub sp, sp, #{FRAME}"
        "stp x0, x1, [sp]"
        "mrs x0, elr_el1"
        "str x0, [sp, #{ELR}]"
        "b ."
    [x86_64, thumb, riscv64, riscv32, craft, wasm32] unavailable "this kernel boots on aarch64 only"

extern "trap_entry" trap_entry()

@export("kmain")
kmain() -> int = 0
```

The assembler reads `sub sp, sp, #256` and `str x0, [sp, #240]`. An integer constant is a literal, a
`const`, `sizeof`, `alignof`, `offsetof`, or arithmetic over them, and is written as its decimal
digits. **A `bool`, a variant of a simple enum and a string are written as a function's block writes
them**: `1` or `0`, the variant's name, the text. A register named once is then named everywhere:

```sysl build=c target=riscv64-freestanding
enum Csr
    mtvec
    mepc

const VECTOR: Csr = mtvec
const TABLE = "trap_table"
const DIRECT = false

asm
    [riscv64]
        ".globl trap_init"
        "trap_init:"
        "la t0, {TABLE}"
        "ori t0, t0, {DIRECT}"
        "csrw {VECTOR}, t0"
        "ret"
        "{TABLE}:"
        "j {TABLE}"
    [x86_64, aarch64, thumb, riscv32, craft, wasm32] unavailable "this kernel boots on riscv64 only"

extern "trap_init" trap_init()

@export("kmain")
kmain() -> int = 0
```

The assembler reads `la t0, trap_table`, `ori t0, t0, 0` and `csrw mtvec, t0`. A string's own braces
reach the assembler as they are and open no placeholder. A float or a `char` has no text an
instruction takes, and is refused as it is in a function:

```sysl target=aarch64-freestanding
const HALF = 0.5

asm
    [aarch64] "fmov d0, #{HALF}"
    [x86_64, thumb, riscv64, riscv32, craft, wasm32] unavailable "aarch64 only"

println(1)
```

```error
'{HALF}' is a float, which cannot be written into the instructions: a constant named in an 'asm' block is an integer or a 'bool', written as a number, a simple enum's variant, written as its name, or a string, written as its text
```

A name that is no constant is refused, in every arm. Storage has a value only while the program
runs:

```sysl target=aarch64-freestanding
static var depth: u64 = 0

asm
    [aarch64] "mov x0, #{depth}"
    [x86_64, thumb, riscv64, riscv32, craft, wasm32] unavailable "aarch64 only"

println(depth)
```

```error
'{depth}' is not a constant: it names storage, whose value exists only while the program runs
```

A name that refers to nothing is most likely a brace meant for the assembler, so the diagnostic suggests the
doubled form:

```sysl target=aarch64-freestanding
asm
    [aarch64] "nop"
    [thumb] "push {lr}"
    [x86_64, riscv64, riscv32, craft, wasm32] "nop"
```

```error
'{lr}' names no constant: an 'asm' block at the top of a file writes a 'const' in scope as '{NAME}', and nothing here is called that. Write '{{' and '}}' for a brace the assembler is to see
```

**A symbol needs no placeholder.** A function or storage is reached by the name the linker knows:
`b kmain` above, through `@export("kmain")`, or a label the block defines and sysl declares
`extern`. A `{NAME}` that names one is refused with that advice rather than read as its address.

**A function that only the block calls may stay `private`.** `private` concerns the sysl *name* and
`@export` concerns the *symbol*, so together they give a function no other file can name but whose
symbol the block can still reach. The symbol is published **hidden**: every object in the image
being linked resolves it, and a shared library built from it does not offer it to a loader
([a private export](/reference/ffi/#a-private-export)).

```sysl build=c target=aarch64-freestanding
@section(".text.boot")
asm
    [aarch64]
        ".globl thread_start"
        "thread_start:"
        "mov x0, x19"
        "bl keel_thread_entry"
    [x86_64, thumb, riscv64, riscv32, craft, wasm32] unavailable "aarch64 only"

@export("keel_thread_entry")
private thread_entry(arg: u64) -> u64 = arg + 1
```

**Anything that only makes sense inside a function is refused**, on every arm and not only on the
one being built, since the mistake does not depend on the machine. An operand has no variable to
bind to:

```sysl target=aarch64-freestanding
var ticks: u64 = 0

asm
    [aarch64]
        "mrs {ticks}, cntvct_el0"
        out ticks : reg
    [x86_64, thumb, riscv64, riscv32, craft, wasm32] unavailable "aarch64 only"

println(ticks)
```

```error
'ticks' cannot be an operand here: an 'asm' block at the top of a file is outside every function
```

A `clobbers` line tells the surrounding code what the block destroys, and here there is no
surrounding code:

```sysl target=aarch64-freestanding
asm
    [aarch64]
        "nop"
        clobbers "x0"
    [x86_64, thumb, riscv64, riscv32, craft, wasm32] unavailable "aarch64 only"
```

```error
'clobbers' tells the code around an 'asm' block which registers it destroys, and a block at the top of a file has no code around it
```

A `preserves`, an `avoids` or a `writes` line tells the surrounding code what it may keep across the block, and
is refused for the same reason:

```sysl target=aarch64-freestanding
asm
    [aarch64]
        "nop"
        avoids memory
    [x86_64, thumb, riscv64, riscv32, craft, wasm32] unavailable "aarch64 only"
```

```error
'avoids' tells the code around an 'asm' block what it may keep across it, and a block at the top of a file has no code around it
```

A block inside a function is part of that function's code, so it cannot be placed in a section of
its own. Place the function instead, or move the block to the top of the file:

```sysl target=aarch64-freestanding
halt()
    @section(".text.boot")
    asm
        [aarch64] "wfi"
        [x86_64, thumb, riscv64, riscv32, craft, wasm32] unavailable "aarch64 only"
```

```error
an 'asm' block inside a function is part of that function's code
```

### A file's bytes in the instructions

**`.incbin "file"` reads its file from the directory of the source the block is written in**, as
[`embed`](/reference/arrays/) does, and never from the directory the build was started in. The
compiler writes the absolute path into the instructions, so the same tree assembles from anywhere.
Use this form when the data needs labels of its own or a section a linker script collects; when it
only needs to be read, `embed("file")` is shorter. This block includes its own source file:

```sysl build=c target=aarch64-freestanding
@section(".rodata.blobs")
asm
    [aarch64]
        ".globl blob_start, blob_end"
        "blob_start:"
        ".incbin \"main.sysl\""
        "blob_end:"
    [x86_64, thumb, riscv64, riscv32, craft, wasm32] unavailable "this kernel boots on aarch64 only"

extern blob_start: u8
extern blob_end: u8

@export("kmain")
kmain() -> int = int(usize(&blob_end) - usize(&blob_start))
```

The file's bytes are part of the build's cache key, as an embedded file's are, so editing the file
reassembles the block. Only the arm being built reads its file, since another machine's arm may name
one this build never produced. A missing file is refused at compile time, with the path that was
tried:

```sysl target=aarch64-freestanding
asm
    [aarch64] ".incbin \"user/hello.elf\""
    [x86_64, thumb, riscv64, riscv32, craft, wasm32] unavailable "aarch64 only"
```

```error
cannot include 'user/hello.elf' with '.incbin': there is no file at '
```

## System registers and barriers

On AArch64 most of a kernel's interaction with the processor is a single instruction: `mrs` to read
a system register, `msr` to write one, and a barrier. The standard library has a function for each,
written with `asm` the way this page describes, so a kernel calls them like any other function:

```sysl build=c target=aarch64-freestanding
@export("kmain")
kmain(vectors: u64) -> u64
    write_sysreg("vbar_el1", vectors)
    isb()
    write_pstate("daifclr", 2)
    dsb(sy)
    dmb(ish)
    read_sysreg("cntfrq_el0")
```

- **`read_sysreg(name) -> u64`** is `mrs`, and **`write_sysreg(name, value)`** is `msr`. The value is
  a `u64`; a narrower unsigned value converts to it implicitly.
- **`write_pstate(field, value)`** is `msr` with an immediate, for a PSTATE field.
- **`dsb(option)`, `dmb(option)` and `isb()`** are the barriers. The option is a `BarrierOption`,
  one of the architecture's twelve words (`sy`, `st`, `ld`, `ish`, `ishst`, `ishld`, `nsh`, `nshst`,
  `nshld`, `osh`, `oshst`, `oshld`); `isb` has only `sy`, so it takes none.

Each is one `asm` block with side effects that clobbers memory, so the optimizer keeps every one
where the program put it. **A read is never merged with another read or moved past a store**:
reading `icc_iar1_el1` acknowledges an interrupt, so two reads must remain two `mrs` instructions.
They are ordinary functions: a declaration of the same name in your own module takes the name, and
`import sysl.isb` imports one like any other member of `sysl`.

**The name is part of the instruction, so it must be known at compile time**: it is a `const`
parameter, so the argument is a string literal, a `const` string, or an expression over them. It
is the Arm architecture's name in any letter case (`CurrentEL`, `cntv_ctl_el0`), or the generic
`s<op0>_<op1>_c<n>_c<m>_<op2>` (`s3_3_c14_c0_0`). The assembler of the target that will build the
program checks that register **in the direction it is used** (`CurrentEL` can be read but not
written, `icc_eoir1_el1` written but not read), and its refusal points at the caller's string:

```sysl target=aarch64-freestanding
println(read_sysreg("esr_el9"))
```

```error
the assembler for aarch64 does not take 'esr_el9' here, in 'mrs {value}, esr_el9': expected readable system register
```

```sysl target=aarch64-freestanding
val which = "esr_el1"
println(read_sysreg(which))
```

```error
'name' of 'sysl.read_sysreg' is a 'const' parameter, so its argument must be a constant — a literal, a 'const', or an expression over them
```

**A PSTATE field is written with `write_pstate`, from a constant.** `daifset`, `daifclr`, `spsel`,
`pan`, `uao`, `dit`, `ssbs` and `tco` are written by `msr` from an immediate inside the instruction,
so the value is a `const` parameter from 0 to 15 (`allint` and `pm` take 0 or 1). `write_sysreg`
refuses a PSTATE field and names the function to use:

```sysl target=aarch64-freestanding
mask(bits: u64)
    write_sysreg("daifset", bits)

mask(2)
```

```error
'daifset' is a PSTATE field, which 'msr' writes from an immediate inside the instruction — write it with write_pstate("daifset", n), where n is a constant from 0 to 15
```

```sysl target=aarch64-freestanding
write_pstate("daifclr", 16)
```

```error
'daifclr' is a PSTATE field that holds 0 to 15, and this constant does not fit
```

A barrier's option is a word of the instruction, not a value, so it is a `const` enum parameter
written at the call:

```sysl target=aarch64-freestanding
dsb(full)
```

```error
'full' is not a variant of BarrierOption — this argument stands where the declaration wrote 'const' of that enum, so it is one of sy, st, ld, ish, ishst, ishld, nsh, nshst, nshld, osh, oshst, oshld
```

### Cache, TLB and translation maintenance

Changing a translation table, or writing code into memory, needs the maintenance instructions as
well as the barriers. Four more forms issue them:

```sysl build=c target=aarch64-freestanding
@export("remap")
remap(entry: *u64, page: u64, va: u64) -> u64
    dc(civac, entry)
    dsb(ish)
    tlbi(vae1is, page)
    dsb(ish)
    ic(iallu)
    isb()
    at(s1e1r, va)
```

- **`tlbi(op)` and `tlbi(op, value)`** invalidate TLB entries: `vmalle1` and `vmalle1is` every
  entry, taking no operand; `vae1`, `vale1`, `aside1`, `vaae1` and `vaale1`, each also with an `is`
  suffix for the inner shareable domain, read a `u64` packing the page number, the ASID or both, as
  the architecture lays them out.
- **`dc(op, addr)`** is the data cache by address: `civac`, `cvac`, `cvau`, `ivac`, and `zva`, which
  zeroes a block.
- **`ic(op)` and `ic(op, addr)`** are the instruction cache: `iallu` and `ialluis` invalidate it
  whole, `ivau` by address.
- **`at(op, va) -> u64`** asks the MMU to translate `va` (`s1e1r`, `s1e1w`, `s1e0r` or `s1e0w`: a
  stage-1 translation as an EL1 or EL0 read or write) and returns PAR_EL1, with bit 0 set when the
  translation faulted. It issues `at`, then `isb()`, then `read_sysreg("par_el1")` together, so the
  barrier the read needs cannot be left out.

An address may be a `u64` or a raw pointer; `tlbi`'s operand is not an address, so it is a `u64`
only. Each function is one block of inline assembly, and it clobbers memory: **it is never moved
past a load or store, and two identical ones are never merged into one**.

The operation is a word of the instruction, a `const` enum parameter written at the call like a
barrier's option (`TlbiOp`, `DcOp`, `IcOp`, `AtOp`), and the operation determines whether a register
operand is read. Leaving the operand off an operation that reads one, or adding one to an operation
that takes none, is refused:

```sysl target=aarch64-freestanding
tlbi(vae1is)
```

```error
this 'tlbi' operation takes a register operand, the u64 naming the page, the ASID or both — tlbi(vae1is, page)
```

```sysl target=aarch64-freestanding
dc(cisw, 0)
```

```error
'cisw' is not a variant of DcOp — this argument stands where the declaration wrote 'const' of that enum, so it is one of civac, cvac, cvau, ivac, zva
```

### What the compiler orders, and what the processor still needs

**The compiler keeps program order around every one of these functions.** No load or store written
before a `read_sysreg`, a `write_sysreg`, a barrier or a maintenance operation is moved after it,
none written after is moved before it, and a store is not dropped as dead because a second store to
the same word follows: each one's `asm` clobbers memory, so it is treated as touching all of it. That is everything the compiler
can promise, because it is everything the compiler controls.

**A floating-point operation is not a memory access, so this order does not hold it.** An ordinary
`x + y` may be computed while compiling, merged with an identical one, or moved past a
`write_sysreg("fpcr", …)` that changes the rounding mode, and its flags read through
`read_sysreg("fpsr")` may never be raised. A function whose floating point has to follow those
writes is marked [`@strict_fp`](/reference/attributes/#strict_fp--floating-point-that-follows-the-environment-it-runs-in),
and [`sysl.fenv`](/library/fenv/) reads and sets the environment on every machine that has one.

**The processor is a separate matter.** An `msr` is not a memory access, so no
[`Ordering`](/library/sync/#ordering) (`Release`, `SeqCst`, a fence) orders a store before it. The
C11 orderings relate memory accesses to other memory accesses, and an AArch64 core may let the write
to `icc_sgi1r_el1` raise its interrupt on another core before that core can see the store the
interrupt refers to. What orders memory against a register, or against the MMU, is a `dsb`, and its
option says what must be complete and where:

```sysl build=c target=aarch64-freestanding
import sysl.sync.*

var work: u64 = 0

@export("hand_over")
hand_over(job: u64, target: u64)
    atomic_store(&work, job, Release)
    dsb(ishst)
    write_sysreg("icc_sgi1r_el1", target)
    isb()
```

| before | the barrier | why |
|---|---|---|
| a store another core reads once an interrupt this write raises arrives (an SGI) | `dsb(ishst)`, then the `msr` | the store completes in the inner shareable domain before the register is written |
| a translation-table write the MMU will walk | `dsb(ishst)`, then `isb()` | the walker reads memory, not this core's store buffer |
| a TLB invalidate | `tlbi(...)`, then `dsb(ish)` | the invalidation completes on every core |
| Normal memory a device must see before a write to the device | `dmb(osh)`, or `dsb(osh)` where the write is to a register | a device sits in the outer shareable domain, which `ish` does not reach |
| a write that changes the context — `vbar_el1`, `ttbr0_el1`, `sctlr_el1` | `isb()` after it | the instructions already fetched were fetched under the old context |

**The orderings and the barriers are therefore not two levels of one tool.** An `Ordering` is the
portable answer between two threads accessing memory; a barrier is the answer wherever one side is
not a memory access. The barriers take no `Ordering` argument for the same reason: the barrier is the instruction
that does the ordering, and which barrier is right depends on what the register's effect observes,
which no ordering expresses.

### Barriers on an M-profile core

A Cortex-M core (Thumb: `thumbv6m`, `thumbv7m`, `thumbv7em` and `thumbv8m` targets) has `dsb`,
`dmb` and `isb` too, and the same three functions build them, each with its Thumb `asm` arm. The
architecture defines one option there, `sy`, so that is the only word a barrier takes on Thumb:

```sysl build=c target=thumbv6m-freestanding
var vectors: u32 = 0

@export("relocate")
relocate(table: u32)
    vectors = table
    dsb(sy)
    isb()
```

```sysl target=thumbv6m-freestanding
dmb(ish)
```

```error
an M-profile core's 'dmb' has only the option 'sy' — the architecture reserves every other one there — so it is written dmb(sy)
```

## Hints: waiting and signalling

The hint instructions a core uses to sleep until something happens and to wake the others are five
functions of the library, in scope with no import as `println` is. Each takes nothing:

| function | instruction | AArch64 | M-profile Thumb | RISC-V |
|---|---|---|---|---|
| `wfe()` | wait for an event (or an interrupt) | yes | yes | — |
| `wfi()` | wait for an interrupt | yes | yes | yes |
| `sev()` | send an event to every core | yes | yes | — |
| `sevl()` | send an event to this core only | yes | — | — |
| `nop()` | nothing, taking one slot | yes | yes | yes |

The busy-wait hint, `yield` on Arm and `pause` elsewhere, is
[`sysl.sync.spin_hint()`](/library/sync/#spin_hint), which every processor has an answer for.

Each is an ordinary function whose body is an `asm` block holding the one instruction, marked
[`@inline(always)`](/reference/attributes/#noinline-inline-and-cold--what-the-optimizer-is-told-about-a-definition), so at every optimization
level the caller holds the instruction itself and no call. `isb()`, among the barriers above, is
written the same way. Nothing about them is the compiler's: the source is
`library/sysl/instructions.sysl`, and a program's own function is written as they are.

**Each hint keeps program order, like a barrier.** No load or store is moved across one, and none is
deleted because it looks unused; a `nop()` written twice is two `nop`s. That is what makes the loop
a core waits in correct: the flag is read again after every `wfe`, rather than once before the loop.

```sysl build=c target=thumbv6m-freestanding
var ready: u32 = 0

@export("wait_for_other_core")
wait_for_other_core()
    while ready == 0
        wfe()

@export("release_other_core")
release_other_core()
    ready = 1
    dsb(sy)
    sev()
```

The `dsb(sy)` there is the processor's half: it makes the store visible before the event goes out,
which keeping program order in the compiler does not do on its own.

```sysl build=c target=aarch64-freestanding
@export("park")
park()
    sevl()
    loop
        wfe()
        wfi()
```

```sysl build=c target=riscv32-freestanding
@export("idle")
idle()
    loop
        wfi()
        nop()
```

### On other processors

**A processor without an instruction refuses the call**, naming the target and the processors that
have it, so a module that uses one and is also built for other processors puts those lines behind an
`#if` for one of them. A library function's refusal is a `compile_error` in a
[`@track_caller`](/reference/attributes/#track_caller--a-function-that-reports-its-callers-line)
function, which is why it is told at the program's call. The system registers and maintenance forms
are AArch64's alone:

```sysl target=riscv64-freestanding
println(read_sysreg("cntfrq_el0"))
```

```error
'read_sysreg' is an AArch64 instruction, and 'riscv64-freestanding' is riscv64 — put the code that uses it behind '#if aarch64'
```

```sysl target=riscv64-freestanding
wfe()
```

```error
'wfe' is an instruction of AArch64 and M-profile Thumb, and 'riscv64-freestanding' is riscv64 — put the code that uses it behind '#if aarch64' or '#if thumb'
```

```sysl target=thumbv6m-freestanding
sevl()
```

```error
'sevl' is an AArch64 instruction, and 'thumbv6m-freestanding' is thumb — put the code that uses it behind '#if aarch64'
```

Every one of these names applies only where nothing else claims it: if a function or a local is
called `isb`, `at` or `nop`, then `isb()`, `at(...)` or `nop()` calls it.

## What is not here yet

- **A floating-point register class on Thumb and RISC-V.** On AArch64 and x86-64 a float is a
  [`vreg`](#a-vector-register). The other two need a class of their own, because their
  floating-point registers are a separate file, and bare-metal RISC-V has none to name.
- **The wider x86-64 vector registers**, `ymm` and `zmm`, which need AVX and AVX-512, and an
  `inout` whose result is thrown away (`-> _`).
