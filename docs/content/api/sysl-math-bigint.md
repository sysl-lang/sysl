---
title: sysl.math.bigint
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.math.bigint
summary: "Integers with no width: sign and magnitude, the magnitude a run of machine-word limbs."
---

**A general-purpose language without arbitrary precision makes a whole class of program wrong in
the same way** -- a hash reduced modulo something, a factorial, a cryptographic exponent, an
identifier that outgrew 64 bits. Go ships `math/big` and Rust does not, and this takes Go's side:
the alternative is a package that every serious program ends up depending on anyway, and a
standard library is where a type everybody has to agree on belongs.

## The representation

A `BigInt` is a **sign** and a **magnitude**, and the magnitude is a view of limbs written **least
significant first** with no leading zeros. Zero is the empty magnitude and a clear sign, so there
is exactly one representation of it and nothing has to remember whether it is negative.

**A limb is a machine word, and the arithmetic is done in a type twice as wide.** On a 64-bit
target a limb is a `u64` and every carry, borrow and partial product is a `u128`; on a 32-bit or
16-bit target (`#if ptr32`, `#if ptr16`) a limb is a `u32` and the double is a `u64`. sysl has
`uN` at any width, so the double-width type is an ordinary integer rather than a carry flag or a
compiler intrinsic, and the back end lowers a `u128` product to the machine's own high-half
multiply (`mul` and `umulh` on AArch64). That is what makes every step exact: a product of two
limbs is at most `(2^w - 1)^2`, which fits the double width with room for two more limbs of carry.
The algorithms are written once, over the two names `Limb` and `Wide`, and a word-sized limb
halves the number of limbs -- and so quarters the inner steps of a multiply -- against a limb of
half a word.

## What it costs

**Every operation that grows allocates**, and the docstrings say so where it is not obvious.
There is no in-place arithmetic and no reuse of a caller's buffer: a `BigInt` is a value that
copies, which is what makes `a + b * c` mean what it looks like, and the cost of that is one
allocation per operation. A program doing this in a loop is doing something a big-integer library
is not the fastest way to do.

**Each operation picks a published algorithm by the size of its operands**: schoolbook,
Karatsuba and Toom-3 multiplication (`multiply.sysl`) and a number-theoretic transform for the
largest products (`fft.sysl`), Knuth's algorithm D and Burnikel and Ziegler's recursive division
(`divide.sysl`, `recursive.sysl`), divide-and-conquer conversion to and from text (`text.sysl`),
and Lehmer's gcd (`theory.sysl`) with Möller's half-gcd above it (`half_gcd.sysl`), all over the
limb loops in `kernels.sysl`. None changes an answer.

## The bit operations, and the reading they settled on

`and`, `or`, `xor`, `~` and the two shifts read a value as a **two's-complement number of
infinite width**: a non-negative one padded upward with zeros and a negative one padded upward
with ones. That is Python's reading, and it is the only one that is total over both signs without
a width the caller would have had to invent. So `~x` is `-x - 1` for every `x`, `-1` has every bit
set, and `>>` floors toward negative infinity rather than toward zero. `bits.sysl` builds it and
writes the argument out.

**There are two divisions and both are here.** `div_rem` truncates, which is what the hardware and
the language's own `/` do; `div_rem_floor` rounds toward negative infinity and leaves the
remainder with the divisor's sign, which is what puts a modulus in a fixed range. A language
implemented over this type picks one and says which.

## What is deliberately not here

**Primality.** A useful test is Miller-Rabin, and which witness set or how many rounds it should
use is a decision about what the caller is doing rather than one this module can make. Nothing
here needs one, and a wrong answer from a primality test is the expensive kind.

## Index

[`abs`](#abs) [`add`](#add) [`add_long`](#add_long) [`and`](#and) [`bit_length`](#bit_length) [`cmp`](#cmp) [`cmp_long`](#cmp_long) [`div`](#div) [`div_floor`](#div_floor) [`div_rem`](#div_rem) [`div_rem_floor`](#div_rem_floor) [`div_rem_long`](#div_rem_long) [`fits_long`](#fits_long) [`from_int`](#from_int) [`from_real`](#from_real) [`from_u64`](#from_u64) [`gcd`](#gcd) [`gcd_ext`](#gcd_ext) [`iroot`](#iroot) [`iroot_exact`](#iroot_exact) [`is_even`](#is_even) [`is_odd`](#is_odd) [`isqrt`](#isqrt) [`lcm`](#lcm) [`mod_floor`](#mod_floor) [`mod_inverse`](#mod_inverse) [`mod_pow`](#mod_pow) [`mul`](#mul) [`mul_long`](#mul_long) [`negate`](#negate) [`not`](#not) [`one`](#one) [`or`](#or) [`parse`](#parse) [`parse_radix`](#parse_radix) [`pow`](#pow) [`rem`](#rem) [`shl`](#shl) [`shr`](#shr) [`sub`](#sub) [`sub_long`](#sub_long) [`test_bit`](#test_bit) [`to_real`](#to_real) [`to_string`](#to_string) [`to_string_radix`](#to_string_radix) [`to_u64`](#to_u64) [`trailing_zeros`](#trailing_zeros) [`xor`](#xor) [`zero`](#zero) [`BigInt`](#bigint) [Add for BigInt](#add-for-bigint) [BitAnd for BigInt](#bitand-for-bigint) [BitOr for BigInt](#bitor-for-bigint) [BitXor for BigInt](#bitxor-for-bigint) [Display for BigInt](#display-for-bigint) [Div for BigInt](#div-for-bigint) [Eq for BigInt](#eq-for-bigint) [From for BigInt](#from-for-bigint) [From for BigInt](#from-for-bigint-1) [Hash for BigInt](#hash-for-bigint) [Mul for BigInt](#mul-for-bigint) [Neg for BigInt](#neg-for-bigint) [Not for BigInt](#not-for-bigint) [One for BigInt](#one-for-bigint) [Ord for BigInt](#ord-for-bigint) [Rem for BigInt](#rem-for-bigint) [Shl for BigInt](#shl-for-bigint) [Shr for BigInt](#shr-for-bigint) [Sub for BigInt](#sub-for-bigint) [Zero for BigInt](#zero-for-bigint)

## Functions

### `abs`

```sysl
abs(x: BigInt) -> BigInt
```

The magnitude, as a value of this type.

### `add`

```sysl
add(a: BigInt, b: BigInt) -> BigInt
```

`a + b`. Allocates the result's limbs.

Two values of the same sign add their magnitudes and keep it; two of different signs subtract the
smaller magnitude from the larger and take the larger one's sign, which is where a zero result
comes from and is why the sign is dropped when the magnitudes cancel.

### `add_long`

```sysl
add_long(a: BigInt, n: long) -> BigInt
```

`a + n`.

### `and`

```sysl
and(a: BigInt, b: BigInt) -> BigInt
```

`a & b`, on the two's-complement reading -- so `(-6) & 3` is `2`. Allocates.

The sign follows the operation: a bit of the result is set only where both operands have one, and
the sign bit is a bit like any other, so the answer is negative exactly when both operands are.

### `bit_length`

```sysl
bit_length(x: BigInt) -> usize
```

How many bits the **magnitude** occupies, which is zero for zero and is Python's `bit_length`.

It answers the same number for `x` and for `-x`, the sign not being one of the bits it counts.
That is the question a caller actually has -- how big is this -- and it is the one that makes
`bit_length(x) <= 64` the test for whether a value still fits a machine word.

### `cmp`

```sysl
cmp(a: BigInt, b: BigInt) -> int
```

`-1`, `0` or `1` as `a` is below, equal to or above `b`.

A negative is below every positive, and between two negatives the *larger magnitude* is the
smaller number -- which is the one place sign-and-magnitude needs a thought that two's complement
does not.

### `cmp_long`

```sysl
cmp_long(a: BigInt, n: long) -> int
```

`-1`, `0` or `1` as `a` is below, equal to or above `n`. **Allocates nothing.**

That is the whole reason it is here rather than left to `cmp(a, from_int(n))`. A comparison is
what a loop tests and what a sort calls, so it is the operation most often on a hot path and the
one where building a value to throw away is least defensible. The signs decide it where they
differ, a magnitude of more limbs than a `u64` takes is past anything a `long` holds, and what is
left is two `u64`s.

### `div`

```sysl
div(a: BigInt, b: BigInt) -> BigInt
```

`a / b`, truncating toward zero.

### `div_floor`

```sysl
div_floor(a: BigInt, b: BigInt) -> BigInt
```

`a` divided by `b`, rounding toward negative infinity: `div_floor(-7, 2)` is `-4`.

### `div_rem`

```sysl
div_rem(a: BigInt, b: BigInt) -> (BigInt, BigInt)
```

`(quotient, remainder)` with the signs applied.

**The quotient truncates toward zero and the remainder takes the DIVIDEND's sign**, which is what
C, Go, Rust and sysl's own `/` and `%` on machine integers all do, and is what makes
`a == q * b + r` hold. It is not the floored division a mathematician would write, and the
difference shows on exactly the cases with a negative operand: `-7 / 2` is `-3` with a remainder
of `-1`, rather than `-4` with a remainder of `1`.

**Division by zero traps**, as it does on a machine integer, rather than answering a `Result`.
That is the language's own answer for the same mistake and there is no reason for this type to
disagree with it -- a caller that cannot rule out a zero divisor checks for one.

### `div_rem_floor`

```sysl
div_rem_floor(a: BigInt, b: BigInt) -> (BigInt, BigInt)
```

`(quotient, remainder)` **floored**: the quotient rounds toward negative infinity and the
remainder takes the **divisor's** sign. `div_rem_floor(-7, 2)` is `(-4, 1)`.

**This is the other division, and both are here because neither is the right one.** `div_rem`
truncates, which is what the hardware does and what makes `abs(a / b)` independent of the signs;
this floors, which is what makes the remainder land in a fixed range -- `0..<b` for a positive
divisor, whatever the dividend was. A program indexing a ring buffer, reducing modulo a modulus,
or bucketing a signed coordinate wants the second and gets a negative index from the first.

Python's `//` and `%` are this pair, and a language implemented over this type reaches for it.

**The identity `a == q * b + r` holds for both**, which is what makes them two roundings of one
division rather than two different operations. They differ only where the remainder is non-zero
and the operands' signs disagree, and there the quotient is one lower and the remainder one
divisor higher.

### `div_rem_long`

```sysl
div_rem_long(a: BigInt, n: long) -> (BigInt, long)
```

`(quotient, remainder)` for a machine-sized divisor, the remainder as a `long`.

**The remainder always fits**, which is what makes the second result a `long` rather than another
`BigInt`: it is smaller in magnitude than the divisor, and the divisor was a `long`. It truncates
and takes the dividend's sign, as `div_rem` does -- `div_rem_floor` is the other rounding and has
no small-operand form, a caller wanting it having `div_rem_floor(a, from_int(n))`.

**A zero divisor traps**, as it does everywhere else in this module.

### `fits_long`

```sysl
fits_long(x: BigInt) -> bool
```

Whether the value still fits a `long`, which is the question in front of every `to_long` and is
worth asking on its own when the answer decides a route rather than a value.

### `from_int`

```sysl
from_int(n: long) -> BigInt
```

The value `n` names.

The most negative `long` is the case worth knowing about: its magnitude cannot be reached by
negating it, since that value has no positive counterpart, so the magnitude is taken one short of
it and made up in a `u64` (`distance_u64`).

### `from_real`

```sysl
from_real(f: real) -> Option[BigInt]
```

The value `f` names with its fraction discarded, or `None` for a NaN or an infinity.

**It truncates toward zero**, as `long(f)` does: `from_real(-2.7)` is `-2`. A magnitude below one
truncates to zero, including a negative one, there being no negative zero here.

**Exact for every finite `real`**, however large -- which is the reason to convert through this
type rather than through a machine integer, where `1e30` has no answer at all.

### `from_u64`

```sysl
from_u64(n: u64) -> BigInt
```

The value `n` names, `n` being unsigned -- so the whole 64-bit range, where `from_int` stops at
the largest positive `long`.

### `gcd`

```sysl
gcd(a: BigInt, b: BigInt) -> BigInt
```

The largest value dividing both, and never a negative one: `gcd(-12, 18)` is `6`.

**Euclid's algorithm over the magnitudes**, which is what makes one loop serve every combination
of signs: the divisors of a number and of its negation are the same set, so the signs can be
dropped at the door rather than reasoned about. `gcd(x, 0)` is the magnitude of `x`, everything
dividing zero, and `gcd(0, 0)` is zero.

**It is Lehmer's form of it** (Knuth, *The Art of Computer Programming* volume 2, §4.5.2,
algorithm L). Most of Euclid's quotients are small and depend only on the leading bits, so the
steps are run on the top `2w - 2` bits of the pair in double-width machine arithmetic, recording
what they did as a two-by-two matrix of cofactors, and the matrix is applied to the whole pair once
-- one pass over the limbs for about a limb of progress, where plain Euclid makes a pass, and an
allocation, per quotient. (A window of one limb gets half that: Knuth's test stops the cofactors
at about the square root of the window.) Where the leading bits cannot decide even one quotient, a full division step is
taken instead. Below two limbs it is plain Euclid in machine words.

**From `gcd_dc_threshold` limbs it is the half-gcd** (`half_gcd.sysl`): the top of the pair is
reduced recursively and the reduction applied to the whole by multiplication, which makes the cost
a multiply's times a logarithm rather than quadratic. Lehmer's loop finishes what it leaves.

### `gcd_ext`

```sysl
gcd_ext(a: BigInt, b: BigInt) -> (BigInt, BigInt, BigInt)
```

`(g, s, t)` with `g = gcd(a, b)` and `a s + b t = g` -- the extended gcd, Bézout's cofactors:
`gcd_ext(240, 46)` is `(2, -9, 47)`.

**The cofactors are the smallest pair, and the pair is GMP's** (`mpz_gcdext`), so that two
implementations agree on more than the gcd: `|s| < |b| / (2g)` and `|t| < |a| / (2g)`, which
between them leave one pair. Where those bounds leave none, the answer is the one the definition
forces: `|a| == |b|` gives `s = 0`, `t = sign(b)`; `b` of zero gives `s = sign(a)`, `t = 0`; `a`
of zero gives `s = 0`, `t = sign(b)`; `|b| == 2g` gives `s = sign(a)`. `gcd_ext(0, 0)` is
`(0, 0, 0)`.

**It is the same reduction `gcd` is** -- the half-gcd from `gcd_dc_threshold` limbs, Lehmer's
matrices below it -- with `s` carried through every matrix the reduction applies, and `t` found
once at the end as `(g - a s) / b`, one exact division, rather than carried as well.

### `iroot`

```sysl
iroot(x: BigInt, n: u64) -> BigInt
```

The `n`th root of `x`, rounded toward zero: `iroot(9, 3)` is `2` and `iroot(-9, 3)` is `-2`.

**One rule holds for both signs.** A negative `x` with an odd `n` answers `-iroot(-x, n)`, which is
truncation toward zero as `div` truncates. For `x >= 0` it is the greatest integer whose `n`th power
is at most `x`.

It is Newton's method on the integers, as `isqrt` is, stopping at the first step that fails to
decrease. It starts just above the root, from the root of `x`'s upper bits shifted back into
place, so the number of steps stays small however large `n` is. A root with few bits beside those of
`n` is found one bit at a time instead.

**`n` of zero traps, and so does a negative `x` with an even `n`**, there being no integer answer.

### `iroot_exact`

```sysl
iroot_exact(x: BigInt, n: u64) -> Option[BigInt]
```

The `n`th root of `x` when `x` is exactly an `n`th power, and `None` when it is not:
`iroot_exact(-8, 3)` is `Some(-2)` and `iroot_exact(-9, 3)` is `None`.

**A negative `x` with an even `n` is `None`**, no integer having that power, where `iroot` traps
for having nothing to round. **`n` of zero traps.**

### `is_even`

```sysl
is_even(x: BigInt) -> bool
```

Whether two divides the value. Zero is even, as it is everywhere else.

### `is_odd`

```sysl
is_odd(x: BigInt) -> bool
```

Whether two does not divide the value.

### `isqrt`

```sysl
isqrt(x: BigInt) -> BigInt
```

The largest value whose square is at most `x`: `isqrt(17)` is `4`, and `isqrt(16)` is `4`.

**Newton's method on the integers, and it lands exactly** -- there is no tolerance to choose and
no epsilon anywhere in it. Starting from a guess at or above the answer, each step `(g + x/g) / 2`
is still at or above it, and the sequence decreases until it cannot; the first step that fails to
decrease is the one that has arrived, and the value before it is the floor. That is the standard
argument and it needs the starting guess to be an over-estimate, which is what the shift gives:
two raised to half the bit length, rounded up, is at least the root.

**A negative value traps**, there being no integer answer and no reason for this to be the one
function in the module that returns an `Option` for a mistake the caller can see coming.

### `lcm`

```sysl
lcm(a: BigInt, b: BigInt) -> BigInt
```

The smallest non-negative value both divide: `lcm(4, 6)` is `12`.

**Divided before multiplied** -- `a / gcd(a, b) * b` rather than `a * b / gcd(a, b)`. The two
agree on every input, `gcd` being a divisor of `a` so the quotient is exact, and the second builds
an intermediate with as many limbs as both operands together. That costs nothing at a machine
width and costs a real allocation here.

**A zero operand answers zero**, which is both the right answer -- zero is a multiple of
everything -- and the case that would otherwise divide by `gcd(0, 0)`.

### `mod_floor`

```sysl
mod_floor(a: BigInt, b: BigInt) -> BigInt
```

`a` modulo `b`, taking the divisor's sign: `mod_floor(-7, 2)` is `1`.

### `mod_inverse`

```sysl
mod_inverse(a: BigInt, m: BigInt) -> Option[BigInt]
```

`a`'s inverse modulo `m` -- the `x` with `a x` congruent to 1 -- or `None` where `a` and `m` share
a factor and there is none: `mod_inverse(3, 7)` is `Some(5)`, `mod_inverse(2, 4)` is `None`.

**The answer takes the modulus's sign**, as `mod_pow`'s does: it lands in `0..<m` for a positive
`m`. Modulo 1 everything is congruent to everything, and the answer is `Some(0)`. A zero modulus
traps, as `mod_pow`'s does.

It is `gcd_ext`'s reduction, carrying only the one cofactor it needs.

### `mod_pow`

```sysl
mod_pow(base: BigInt, exp: BigInt, m: BigInt) -> BigInt
```

`base` raised to `exp`, modulo `m`, by square-and-multiply: `mod_pow(2, 10, 1000)` is `24`.

**The reduction is what makes it possible at all.** `pow(base, exp)` on its own grows to roughly
`exp * bit_length(base)` bits, so an exponent of a few thousand is a number nobody can hold;
reducing after every squaring keeps every intermediate under twice the modulus.

**The answer takes the modulus's sign**, which is `mod_floor`'s rule and Python's: it lands in
`0..<m` for a positive `m`. A negative exponent traps -- `base^-1` modulo `m` is the modular
inverse, which exists only where `base` and `m` are coprime and is a different function with a
different failure. A zero modulus traps, as a division by it does.

**This is NOT constant-time and must not be used where the exponent is a secret.** The loop
multiplies on a set bit and does not on a clear one, so the time it takes reveals how many bits of
the exponent are set, and a cache-timing attacker learns more than that. A constant-time modular
exponentiation is a Montgomery ladder over a Montgomery-form modulus, and it is a separate
function rather than a flag on this one -- saying which one a caller got is the point.

### `mul`

```sysl
mul(a: BigInt, b: BigInt) -> BigInt
```

`a * b`. Allocates. The algorithm is chosen by size -- schoolbook, Karatsuba, Toom-3, or a
number-theoretic transform for the largest.

The sign is the sign of the product and the magnitudes multiply, with the one special case every
sign-and-magnitude implementation has: a zero result must not be negative, and here it cannot be,
because a zero operand returns early.

### `mul_long`

```sysl
mul_long(a: BigInt, n: long) -> BigInt
```

`a * n`, one pass over the limbs where `n` fits a limb.

The magnitude of the operand is taken as a `u64` before the width is tested, which is what lets
the most negative `long` take the general route rather than wrapping on the way to it.

### `negate`

```sysl
negate(x: BigInt) -> BigInt
```

The same magnitude with the other sign, and zero unchanged -- there being no negative zero here
to produce.

### `not`

```sysl
not(x: BigInt) -> BigInt
```

`~x`, which on an infinitely wide two's-complement number is `-x - 1`: `~5` is `-6` and `~(-1)`
is `0`.

**It is written as the subtraction rather than as a complement loop**, because that is what it is:
inverting every bit of an endless run of them is the identity `-x - 1` and nothing else, and a
loop over the limbs would have to invent a width to stop at.

### `one`

```sysl
one() -> BigInt
```

One.

### `or`

```sysl
or(a: BigInt, b: BigInt) -> BigInt
```

`a | b`, on the two's-complement reading -- so `(-6) | 3` is `-5`. Allocates.

Negative wins, by the same reading `and` takes from the other side: the sign bit is set where
either operand has it, so one negative operand makes the answer negative.

### `parse`

```sysl
parse(s: string) -> Option[BigInt]
```

The value `s` names in base ten, or `None`.

### `parse_radix`

```sysl
parse_radix(s: string, base: int) -> Option[BigInt]
```

The value `s` names in `base`, or `None` where it names none.

An optional `+` or `-` and then at least one digit, in either case. Nothing else: no underscores,
no `0x` prefix, no leading or trailing space. A caller reading a number out of a document trims
and strips before it gets here, because what a document allows is the document's business.

**`"-0"` parses to zero and renders as `"0"`**, which is the one input that does not round trip
and could not: there is no negative zero in this representation, which is what makes equality and
hashing straightforward everywhere else.

### `pow`

```sysl
pow(a: BigInt, n: usize) -> BigInt
```

`a` raised to `n`, by repeated squaring. Allocates once per squaring and once per set bit.

**A negative exponent has no integer answer and gives one**, since `x^-1` is not an integer for
any `x` but 1 and -1; a caller wanting a rational wants a rational. `pow(x, 0)` is one, including
for `x` of zero, which is the convention every language and every algebra text takes.

### `rem`

```sysl
rem(a: BigInt, b: BigInt) -> BigInt
```

`a % b`, taking the dividend's sign.

### `shl`

```sysl
shl(x: BigInt, n: usize) -> BigInt
```

`x << n`, which is `x * 2^n` and keeps the sign. Allocates.

There is no overflow to think about, which is the whole difference from a machine integer: a shift
left grows the number rather than discarding what leaves the top.

### `shr`

```sysl
shr(x: BigInt, n: usize) -> BigInt
```

`x >> n`, **arithmetic**: the result floors toward negative infinity, so `(-1) >> 100` is `-1` and
`(-7) >> 1` is `-4`. Allocates.

**Flooring is what the two's-complement reading forces**, and it is worth seeing why rather than
taking it as a convention. Shifting an endless run of bits right discards the low ones and drags
the sign down from above, which for a negative number is exactly division rounding away from zero
in magnitude. A truncating shift would disagree with `>>` on every machine integer in the language
and with `div_floor` beside it, and there would then be two different meanings of the same symbol.

So the magnitude is shifted and rounded **up** where anything was lost, and the sign put back.

### `sub`

```sysl
sub(a: BigInt, b: BigInt) -> BigInt
```

`a - b`, which is `a + (-b)` and is written as that rather than as a second carry loop.

### `sub_long`

```sysl
sub_long(a: BigInt, n: long) -> BigInt
```

`a - n`.

**Written as a subtraction rather than as `add_long(a, -n)`**, which would be wrong at the most
negative `long`: that value has no positive counterpart, so negating it in a `long` wraps back to
itself and the answer would come out added instead of taken away.

### `test_bit`

```sysl
test_bit(x: BigInt, i: usize) -> bool
```

Whether bit `i` is set, on the two's-complement reading -- so every bit of `-1` is set, and every
bit above the magnitude of a negative number is too.

**A negative value is read through `|x| - 1` rather than complemented whole**: `-m` is `~(m - 1)`,
so a bit of the negative is the complement of the same bit of `m - 1`, and one subtraction answers
any index including the ones past the end. Allocates for a negative `x` and not for a positive.

### `to_real`

```sysl
to_real(x: BigInt) -> real
```

The nearest `real` to the value, ties to even, and an infinity where the value is past what a
`real` holds.

**Every step of the rounding is done on the integer side**, where it is exact, and the result is
assembled by a multiplication that cannot itself round: a mantissa of at most 53 bits converts
exactly, and scaling it by a power of two is exact until it overflows -- at which point it becomes
an infinity, which is the right answer.

### `to_string`

```sysl
to_string(x: BigInt) -> string
```

`x` in base ten -- the older spelling of `x.to_string()`, kept while the compiler's own source,
built by the previous release, still calls it.

### `to_string_radix`

```sysl
to_string_radix(x: BigInt, base: int) -> string
```

`x` written in `base`, with a leading `-` where it is negative and no `+` where it is not.

**A base outside 2 to 36 traps**, since there is no digit to write past `z` and a caller asking
for base 37 has a mistake rather than an unusual requirement. Zero is `"0"` in every base.

Allocates the answer, and working storage a small multiple of the value's size.

### `to_u64`

```sysl
to_u64(x: BigInt) -> Option[u64]
```

The value as a `u64`, or `None` where it is negative or too large.

**A negative value answers `None` rather than its two's-complement pattern**, which is the one
decision this makes: the bit operations in this module read a negative number as an endless run of
ones, and no truncation of that to 64 bits is more obviously right than any other. A caller that
wants the low word of a two's-complement reading writes `and(x, from_u64(0xffffffffffffffff))`
and gets a value that says what it is.

### `trailing_zeros`

```sysl
trailing_zeros(x: BigInt) -> usize
```

How many low bits are clear, which is how many times two divides the value.

**Zero answers zero**, there being no highest power of two dividing it and no honest number to
give; a caller that cares tests `is_zero` first. The sign does not matter: complementing a value
leaves its trailing zeros exactly where they were, since `-m` is `~(m - 1)` and the borrow runs
out at the lowest set bit.

### `xor`

```sysl
xor(a: BigInt, b: BigInt) -> BigInt
```

`a ^ b`, on the two's-complement reading -- so `(-6) ^ 3` is `-7`. Allocates.

The answer is negative when exactly one operand is, which is the sign bit obeying the same rule
every other bit does.

### `zero`

```sysl
zero() -> BigInt
```

Zero, which is the empty magnitude.

## Types

### `BigInt`

```sysl
struct BigInt
    private[bigint] minus: bool
    private[bigint] mag: []const Limb
```

An integer of no fixed width.

**The magnitude is a view, so a `BigInt` costs a retain to copy rather than a copy of its limbs.**
That is what makes passing one around cheap and is the reason the limbs are never written through:
every operation builds a new magnitude, so two values may share one and neither can see the other
change.

| Member | Signature | Description |
|---|---|---|
| `is_zero` | `is_zero(self) -> bool` | Whether this is zero, which is the one value with an empty magnitude. |
| `sign` | `sign(self) -> int` | `-1`, `0` or `1`, which is the comparison against zero written as a number -- what a caller switching on the three cases wants, and what `cmp` answers for a pair. |
| `limbs` | `limbs(self) -> usize` | How many machine words the magnitude takes, which is the closest thing to a size this type has. |
| `to_long` | `to_long(self) -> Option[long]` | The value as a `long`, or `None` where it does not fit. |

## Implementations

### Add for BigInt

```sysl
impl Add for BigInt
```

### BitAnd for BigInt

```sysl
impl BitAnd for BigInt
```

### BitOr for BigInt

```sysl
impl BitOr for BigInt
```

### BitXor for BigInt

```sysl
impl BitXor for BigInt
```

### Display for BigInt

```sysl
impl Display for BigInt
```

### Div for BigInt

```sysl
impl Div for BigInt
```

### Eq for BigInt

```sysl
impl Eq for BigInt
```

### From for BigInt

```sysl
impl From[u64] for BigInt
```

### From for BigInt

```sysl
impl From[long] for BigInt
```

### Hash for BigInt

```sysl
impl Hash for BigInt
```

### Mul for BigInt

```sysl
impl Mul for BigInt
```

### Neg for BigInt

```sysl
impl Neg for BigInt
```

### Not for BigInt

```sysl
impl Not for BigInt
```

### One for BigInt

```sysl
impl One for BigInt
```

### Ord for BigInt

```sysl
impl Ord for BigInt
```

*Written out, and it stays written out now that an array has `Ord` -- a `BigInt` is not
structurally ordered.** Its fields are a sign and a little-endian limb view, so a derived
comparison would take the sign first, putting every positive before every negative, and then
compare limbs from the *least* significant end, making `2^64` less than `1`. The numeric order
needs the magnitudes' lengths first and their limbs from the top, which is `cmp_mag`.

It could not be derived in any case: `bool` has no `Ord`, so `derives Ord` on this shape is
refused with `'<' is not defined for bool`.

### Rem for BigInt

```sysl
impl Rem for BigInt
```

### Shl for BigInt

```sysl
impl Shl[usize] for BigInt
```

### Shr for BigInt

```sysl
impl Shr[usize] for BigInt
```

### Sub for BigInt

```sysl
impl Sub for BigInt
```

### Zero for BigInt

```sysl
impl Zero for BigInt
```
