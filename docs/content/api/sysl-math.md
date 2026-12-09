---
title: sysl.math
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.math
summary: "Mathematics on the numeric types: the float functions, the integer ones, and the traits that let a program write both at whichever width it is already using."
requires: "no alloc"
---

`max`, `min` and `clamp` over anything ordered; `pi` and the constants a float program stops to
look up; `Float` so that `x.sqrt()` is the same three words at `real` and at `f32`; `Signed` and
`Bits` over the integer widths, with `pow`, `gcd`, `lcm`, `divmod`, `is_power_of_two` and
`next_power_of_two` above them; and `Magnitude` for how large a value is, when that is a different
question from which of two is greater.

**What is here is arithmetic and what is a domain is a submodule.** `sysl.math.complex`,
`sysl.math.bigint` and `sysl.math.decimal` are each a type a program should have to ask for by
name, and each says in its own header why it is not part of this one.

## Index

[`e`](#e) [`ln10`](#ln10) [`ln2`](#ln2) [`pi`](#pi) [`sqrt2`](#sqrt2) [`tau`](#tau) [`approx_eq`](#approx_eq) [`approx_eq_rel`](#approx_eq_rel) [`assert_approx_eq`](#assert_approx_eq) [`assert_approx_eq_rel`](#assert_approx_eq_rel) [`checked_add`](#checked_add) [`checked_mul`](#checked_mul) [`checked_sub`](#checked_sub) [`clamp`](#clamp) [`div_floor`](#div_floor) [`divmod`](#divmod) [`erf`](#erf) [`erf`](#erf-1) [`erfc`](#erfc) [`erfc`](#erfc-1) [`gcd`](#gcd) [`ilogb`](#ilogb) [`ilogb`](#ilogb-1) [`infinity`](#infinity) [`is_power_of_two`](#is_power_of_two) [`j0`](#j0) [`j0`](#j0-1) [`j1`](#j1) [`j1`](#j1-1) [`jn`](#jn) [`jn`](#jn-1) [`lcm`](#lcm) [`lgamma`](#lgamma) [`lgamma`](#lgamma-1) [`lgamma_sign`](#lgamma_sign) [`lgamma_sign`](#lgamma_sign-1) [`max`](#max) [`min`](#min) [`mod_floor`](#mod_floor) [`nan`](#nan) [`next_power_of_two`](#next_power_of_two) [`nextafter`](#nextafter) [`nextafter`](#nextafter-1) [`nextafter`](#nextafter-2) [`overflowing_add`](#overflowing_add) [`overflowing_mul`](#overflowing_mul) [`overflowing_sub`](#overflowing_sub) [`pow`](#pow) [`scalbln`](#scalbln) [`scalbln`](#scalbln-1) [`tgamma`](#tgamma) [`tgamma`](#tgamma-1) [`ulp`](#ulp) [`ulp`](#ulp-1) [`ulp`](#ulp-2) [`y0`](#y0) [`y0`](#y0-1) [`y1`](#y1) [`y1`](#y1-1) [`yn`](#yn) [`yn`](#yn-1) [`Bits`](#bits) [`ByteOrder`](#byteorder) [`Float`](#float) [`Magnitude`](#magnitude) [`MinMax`](#minmax) [`MulAdd`](#muladd) [`Signed`](#signed) [`VectorFloat`](#vectorfloat) [Float for bf16](#float-for-bf16) [Float for f16](#float-for-f16) [Float for f32](#float-for-f32) [Float for real](#float-for-real) [Magnitude for f32](#magnitude-for-f32) [Magnitude for real](#magnitude-for-real) [Magnitude for T](#magnitude-for-t) [MinMax for T](#minmax-for-t) [MulAdd for f32](#muladd-for-f32) [MulAdd for real](#muladd-for-real) [VectorFloat for <N>f32](#vectorfloat-for-nf32) [VectorFloat for <N>f64](#vectorfloat-for-nf64)

## Constants

### `e`

```sysl
const e: real = 2.718281828459045
```

The base of the natural logarithm.

### `ln10`

```sysl
const ln10: real = 2.302585092994046
```

### `ln2`

```sysl
const ln2: real = 0.6931471805599453
```

The natural logarithms of the two bases the other logarithms use, which are what a change of base
multiplies by.

### `pi`

```sysl
const pi: real = 3.141592653589793
```

The ratio of a circle's circumference to its diameter.

### `sqrt2`

```sysl
const sqrt2: real = 1.4142135623730951
```

The square root of two, the diagonal of the unit square.

### `tau`

```sysl
const tau: real = 6.283185307179586
```

The ratio of a circle's circumference to its *radius*, which is the one that appears in the
arguments to `sin` and `cos`: a whole turn is `tau`, a quarter turn is `tau / 4.0`, and no factor
of two has to be carried around to remember it.

## Functions

### `approx_eq`

```sysl
const approx_eq[F: Float](a: F, b: F, tol: F) -> bool
```

Whether two floats are within `tol` of each other -- an **absolute** tolerance, which is what a
delta comparison is.

**The equality test in front is not an optimisation.** It is what makes two identical infinities
answer `true`: `inf - inf` is a NaN, and every comparison against a NaN is false, so the
subtraction alone would call a value unequal to itself. It also makes the exact case exact, which
a caller checking a computation against a written-down constant is entitled to.

**A NaN is close to nothing, including another NaN**, whatever the tolerance. That falls out of
the comparisons rather than being decided here, and it agrees with `==`, which is the property
worth having: nothing in this module makes a NaN behave like a number.

This is the wrong test for values whose magnitudes differ wildly -- `1e18` and `1e18 + 1` are a
long way apart in absolute terms and identical to within one part in a million. `approx_eq_rel`
is that test.

### `approx_eq_rel`

```sysl
const approx_eq_rel[F: Float](a: F, b: F, tol: F) -> bool
```

Whether two floats agree to within `tol` **relative to the larger of them**, which is the test to
use when the values could be of any size: `tol` reads as a fraction, so `0.001` means "within a
tenth of a percent" at every magnitude.

Scaled by the larger magnitude rather than by `a`, so that the answer does not depend on which
argument was written first. Near zero it becomes strict -- the scale goes to zero with the
operands, so only exact equality passes -- and that is the case `approx_eq` and an absolute
tolerance are for. A caller who needs both writes both, which is what Python's `isclose` bundles
into one call with two tolerances; here they are two functions because a caller who needed the
combined form always knew they did.

### `assert_approx_eq`

```sysl
assert_approx_eq[F: Float + Debug](got: F, want: F, tol: F, msg: string = "", file: string = "", line: long = 0)
```

The two above, written as assertions -- the float half of `sysl.assert_eq`, which floats cannot
use because `==` is the wrong question to ask about them.

**They live here rather than beside `assert_eq`**, and the reason is the module graph rather than
taste: `Float` is declared in this module and reaches `Eq`, `Ord` and the arithmetic traits in
the root, so `sysl.math` depends on `sysl`. A float assertion written in `check.sysl` would put
an edge back the other way, and `reference/modules.md § The module graph is acyclic` holds the
module graph to being acyclic. Anyone writing float assertions has this module in scope already,
since it is where the float functions are. They report the pair and the tolerance for the reason
`assert_eq` reports the pair: a float that missed by one part in `1e9` and one that came back NaN
are the same failed check until the report says which. `Debug` joins the bound because `Float`
does not imply it -- every float has an `impl Debug` of its own (`debug.sysl`), so asking for it
costs a caller nothing and lets the report exist.

### `assert_approx_eq_rel`

```sysl
assert_approx_eq_rel[F: Float + Debug](got: F, want: F, tol: F, msg: string = "", file: string = "", line: long = 0)
```

### `checked_add`

```sysl
const checked_add[T: Signed + Add + BitXor + BitAnd + Ord](a: T, b: T) -> Option[T]
```

`a + b`, or `none` where the sum does not fit.

**The absent answer is the whole point**: an addition that overflowed has no value worth passing
on, so a caller that would otherwise have to remember to look at a flag is handed something it
cannot use without looking.

### `checked_mul`

```sysl
const checked_mul[T: Signed + Bits + Mul + Div + Sub + Shl + Eq + Ord](a: T, b: T) -> Option[T]
```

`a * b`, or `none` where the product does not fit.

### `checked_sub`

```sysl
const checked_sub[T: Signed + Sub + BitXor + BitAnd + Ord](a: T, b: T) -> Option[T]
```

`a - b`, or `none` where the difference does not fit.

### `clamp`

```sysl
const clamp[T: Ord](x: T, low: T, high: T) -> T
```

The receiver held to a range, inclusive at both ends.

An inverted range -- `high` below `low` -- answers `low`, which falls out of testing the low end
first rather than being decided here. There is no check that the two are the right way round: a
bound is nearly always a constant or a length at the call site, and a contract (`16`) is the
tool for saying so where it is not.

### `div_floor`

```sysl
const div_floor[T: Div + Rem + Eq + Ord + Sub](a: T, b: T) -> T
```

`a` divided by `b`, rounded toward negative infinity: `div_floor(-7, 2)` is `-4` where `-7 / 2`
is `-3`.

This is the division a calendar, a grid or a ring buffer wants: the quotient steps down by one
for each whole `b` below zero instead of the cell at zero being twice as wide. It pairs with
`mod_floor`, and `div_floor(a, b) * b + mod_floor(a, b)` is always `a`.

**It is the operator's quotient, corrected by one when the operator rounded the wrong way** --
a non-zero remainder whose sign differs from the divisor's. For unsigned types the operator
already floors and nothing is corrected. **The operator's traps are this function's**: a zero
divisor, and the one signed overflow `MIN / -1`, trap here exactly as `/` does.

### `divmod`

```sysl
const divmod[T: Div + Rem](a: T, b: T) -> (T, T)
```

The quotient and the remainder together, as a result list (`reference/declarations.md § Several
results`): `val q, r = divmod(17, 5)` binds `3` and `2`.

This is a **result list and not a tuple** by the discriminator that page draws: the pair travels
from callee to caller and there is nothing afterwards, so nothing needs to hold the two
together. A caller that does need to hold them writes the tuple itself.

Both are the operators' own, so both truncate toward zero and the remainder takes the sign of the
dividend (`01`) -- `divmod(-17, 5)` is `-3` and `-2`. The reason to call this rather than write
the two operators is that it says once what a reader would otherwise check twice: that the same
two operands feed both.

### `erf`

```sysl
erf(x: real) -> real
```

The error function, `2/sqrt(pi)` times the integral of `exp(-t^2)` from 0 to `x`. It is odd,
answers `1` at positive infinity and `-1` at negative infinity.

### `erf`

```sysl
erf(x: f32) -> f32
```

The `f32` error function; see the `real` form.

### `erfc`

```sysl
erfc(x: real) -> real
```

The complementary error function, `1 - erf(x)`, computed without the cancellation that the
subtraction has for large `x`: `0` at positive infinity and `2` at negative infinity.

### `erfc`

```sysl
erfc(x: f32) -> f32
```

The `f32` complementary error function; see the `real` form.

### `gcd`

```sysl
const gcd[T: Rem + Eq + Ord + Sub](a: T, b: T) -> T
```

The largest value dividing both, and never a negative one.

**The magnitude is taken at the end rather than at the start**, which is what lets one body serve
both signednesses: `%` truncates (`01`), so Euclid's loop over negative operands arrives at the
right divisor carrying the wrong sign, and one comparison at the end fixes it. Negating through
`zero - x` rather than `-x` is what keeps the unsigned widths in: unary `-` requires `Neg`, which
`01` gives to the signed integers only, while `Sub` is every integer's.

`gcd(x, 0)` is `x`, which is the identity the loop already produces and the answer number theory
gives: everything divides zero, so the largest divisor the pair has in common is `x`'s own.

### `ilogb`

```sysl
ilogb(x: real) -> int
```

The binary exponent of `x`, as an integer: `ilogb(8.0)` is `3`, and the same exponent a
subnormal would have if it were normalised. A zero, an infinity and a NaN answer the
platform's own sentinels (`FP_ILOGB0`, `INT_MAX`, `FP_ILOGBNAN`), which are not portable
values to compare with.

### `ilogb`

```sysl
ilogb(x: f32) -> int
```

The binary exponent of an `f32`; see the `real` form.

### `infinity`

```sysl
infinity() -> real
```

Positive infinity, which no literal spells. It is what a running minimum starts at, so that the
first value compared always replaces it, and what an overflow produces.

These two are functions rather than `const`s because each is a division, and they name the `real`
width the way every constant above does. A routine generic over the width asks the type instead --
`T.infinity()`, `T.nan()` -- and these are that answer at one width, so the definition lives in
exactly one place either way.

### `is_power_of_two`

```sysl
const is_power_of_two[T: Bits + Ord](x: T) -> bool
```

Whether the value is a power of two -- which is to say, whether exactly one bit is set.

**Zero and the negatives are not**, and the `> zero` in front is what says so. A negative value
has a bit pattern with one bit set only at the most negative value of its width, where
`count_ones` answers one and the number is emphatically not a power of two; a comparison against
zero costs nothing and is the whole of the difference.

### `j0`

```sysl
j0(x: real) -> real
```

The Bessel function of the first kind of order 0. It is `1` at zero and even.

### `j0`

```sysl
j0(x: f32) -> f32
```

The `f32` Bessel function of order 0; computed at `real`.

### `j1`

```sysl
j1(x: real) -> real
```

The Bessel function of the first kind of order 1. It is `0` at zero and odd.

### `j1`

```sysl
j1(x: f32) -> f32
```

The `f32` Bessel function of order 1; computed at `real`.

### `jn`

```sysl
jn(n: int, x: real) -> real
```

The Bessel function of the first kind of order `n`.

### `jn`

```sysl
jn(n: int, x: f32) -> f32
```

The `f32` Bessel function of order `n`; computed at `real`.

### `lcm`

```sysl
const lcm[T: Rem + Eq + Ord + Sub + Div + Mul](a: T, b: T) -> T
```

The smallest value both divide, and never a negative one.

**Divided before multiplied** -- `a / gcd(a, b) * b` and not `a * b / gcd(a, b)` -- because the
product of the operands overflows at half the width where the answer itself would fit, and the
quotient is exact by construction, `gcd` being a divisor of `a`. This is the same reason `hypot`
is not `sqrt(x*x + y*y)` in `float.sysl`.

**A zero operand answers zero** rather than dividing by one: zero has no multiple that anything
else also divides, and reaching `gcd(0, 0)`, which is zero, would otherwise be a division by it.

### `lgamma`

```sysl
lgamma(x: real) -> real
```

The natural logarithm of the absolute value of the gamma function. It is infinite at zero and
at every negative integer, and at both infinities. The sign of the gamma function itself is
`lgamma_sign`'s second answer.

### `lgamma`

```sysl
lgamma(x: f32) -> f32
```

The `f32` log-gamma; see the `real` form.

### `lgamma_sign`

```sysl
lgamma_sign(x: real) -> (real, int)
```

`lgamma(x)` together with the sign of the gamma function there, `1` or `-1`: the gamma
function is negative on `(-1, 0)`, positive on `(-2, -1)`, and alternates below.

### `lgamma_sign`

```sysl
lgamma_sign(x: f32) -> (f32, int)
```

The `f32` log-gamma and the sign; see the `real` form.

### `max`

```sysl
const max[T: Ord](a: T, b: T) -> T
```

The larger of two values, and again the first when they tie.

### `min`

```sysl
const min[T: Ord](a: T, b: T) -> T
```

The smaller of two values, and the receiver-side one when they compare equal.

Written as `if b < a` rather than `if a < b` so that a tie answers with `a`: for types whose
equality does not mean identity -- a record ordered on one field, a pair ordered on its first --
which of two indistinguishable values comes back is something a caller can observe, and taking
the first is the answer that makes a fold over a sequence stable.

### `mod_floor`

```sysl
const mod_floor[T: Rem + Add + Eq + Ord](a: T, b: T) -> T
```

`a` modulo `b`, taking the **divisor's** sign: `mod_floor(-7, 2)` is `1` where `-7 % 2` is `-1`.

The result is zero or lies between zero and `b`, so `mod_floor(i, n)` is a valid index into `n`
cells for any `i`. It is the remainder that goes with `div_floor`. A zero divisor traps, as `%`
does.

### `nan`

```sysl
nan() -> real
```

Not-a-number: the answer to a question that has none, such as this one. It compares equal to
nothing, itself included, which is what `is_nan` tests and why an equality check cannot be used to
look for it.

### `next_power_of_two`

```sysl
const next_power_of_two[T: Bits + Ord + Shl + Sub](x: T) -> Option[T]
```

The smallest power of two at or above the value, or `none` when that power does not fit in `T`.

**The `Option` is what totality costs here, and it is worth it.** `next_power_of_two(200)` would
be `256`, which no `u8` holds; wrapping to zero would be a silently wrong answer, and a trap would
make a library function decide that a caller's arithmetic is a bug. So the answer's absence is in
the type, where a caller has to look at it. Values at or below one answer `some(1)`, negatives
included -- one is the smallest power of two, and every negative is below it.

**Signedness is read off the result rather than the type**, which is what lets one body serve
both. At an unsigned width the answer stops fitting when it needs the whole width; at a signed one
it stops a bit earlier, because the top bit is the sign. Rather than ask which `T` is -- a
question a generic body has no way to put -- the shift is performed and the result compared
against zero: a signed shift that has reached the sign bit comes back negative, and an unsigned
one never does.

### `nextafter`

```sysl
nextafter(x: real, y: real) -> real
```

The `real` after `x` in the direction of `y`: the closest value to `x` that is not `x`, on
`y`'s side of it.

A NaN in either argument answers a NaN; equal arguments answer `y` (so `nextafter(-0.0, 0.0)`
is `0.0`); from a zero the answer is the smallest subnormal carrying the sign of `y`; and the
largest finite value stepping outward answers infinity, as an infinity stepping inward answers
the largest finite value.

### `nextafter`

```sysl
nextafter(x: f32, y: f32) -> f32
```

The `f32` after `x` in the direction of `y`; see the `real` form for the edges.

### `nextafter`

```sysl
nextafter(x: f16, y: f16) -> f16
```

The `f16` after `x` in the direction of `y`; see the `real` form for the edges. The largest
finite `f16` is 65504, and stepping outward from it answers infinity.

### `overflowing_add`

```sysl
const overflowing_add[T: Signed + Add + BitXor + BitAnd + Ord](a: T, b: T) -> (T, bool)
```

`a + b`, and whether it overflowed. The value is the wrapped sum either way.

**The test is the sign bits**, and it is the standard one: a sum overflows exactly when both
operands have the same sign and the result has the other. `a ^ s` has its top bit set when `a` and
the sum disagree in sign, `b ^ s` likewise, and the `&` of the two is negative only when both
disagree -- which cannot happen unless `a` and `b` agreed with each other. Two operands of
opposite signs can never overflow an addition, and the expression says so by construction rather
than by a branch.

### `overflowing_mul`

```sysl
const overflowing_mul[T: Signed + Bits + Mul + Div + Sub + Shl + Eq + Ord](a: T, b: T) -> (T, bool)
```

`a * b`, and whether it overflowed. The value is the wrapped product either way.

**Three cases, and the awkward one is why the first two exist.** The general test is to divide the
product back by an operand and see whether the other comes out -- which is exact and needs no
width, but divides, and traps for the one pair a machine divide cannot take: the most negative
value over `-1`. So `-1` is answered before anything is divided, and the negation it becomes
overflows at exactly that value and nowhere else.

**The first case is the cheap one and it is the common one.** A product cannot overflow when the
operands are small enough that it cannot: if the magnitudes occupy `p` and `q` bits then the
product occupies at most `p + q`, so `p + q` below the width is enough, and the leading-zero
counts say what `p` and `q` are without a division. The most negative value survives this test by
failing it -- its magnitude is itself, which is negative, so its leading-zero count is zero and
the sum can never clear the bar.

### `overflowing_sub`

```sysl
const overflowing_sub[T: Signed + Sub + BitXor + BitAnd + Ord](a: T, b: T) -> (T, bool)
```

`a - b`, and whether it overflowed. The value is the wrapped difference either way.

**The mirror of the addition's test, with one operand's role changed**: a subtraction overflows
exactly when the operands differ in sign and the result disagrees with the minuend. So the pair
compared is `a ^ b` and `a ^ d` rather than `a ^ s` and `b ^ s`.

It is written out rather than as `overflowing_add(a, zero - b)`, which is wrong at the most
negative value of the width: negating that wraps to itself, so `a - min` would be computed as
`a + min` and the flag would answer about the wrong operation.

### `pow`

```sysl
const pow[T: Mul + PartialOrd](base: T, exponent: u32) -> T
```

A value raised to a whole power, by repeated squaring: `pow(2, 10)` is `1024`.

**The exponent is a `u32` and not a `T`**, because how many times to multiply is a count rather
than a value of the type being multiplied -- the same reason `rotate_left` takes one. A negative
exponent has no answer among the integers, and saying so in the type is better than a trap.

**An overflowing power overflows as a `*` does**, since the doubling that overflows is a `*` like
any other: a debug build stops at it and a release build wraps (`pow(2, 64)` at `int` is `0`). A
program that needs to know writes the check it needs.

### `scalbln`

```sysl
scalbln(x: real, n: i64) -> real
```

`x` times `2` to the power `n`, exactly unless the result overflows or underflows. The exponent
is an `i64`; one beyond what any float can reach is saturated before the call, so the answer is
the same infinity or zero (with `x`'s sign) the exact exponent would give.

### `scalbln`

```sysl
scalbln(x: f32, n: i64) -> f32
```

The `f32` form of `scalbln`; see the `real` form.

### `tgamma`

```sysl
tgamma(x: real) -> real
```

The gamma function, which is `(x - 1)!` at a positive integer. A zero answers an infinity of
its own sign, a negative integer and negative infinity answer a NaN, and positive infinity
answers positive infinity.

### `tgamma`

```sysl
tgamma(x: f32) -> f32
```

The `f32` gamma function; see the `real` form.

### `ulp`

```sysl
ulp(x: real) -> real
```

The gap between `|x|` and the next representable magnitude: the value of the last place.

It is `2^-1074` at zero and throughout the subnormals, doubles at each power of two, and is
infinity at an infinity and NaN at a NaN. At the largest finite value there is no finite
magnitude above to measure to, so the answer is the gap below it -- the width of that binade's
last place, as Java's `Math.ulp` answers -- rather than infinity.

### `ulp`

```sysl
ulp(x: f32) -> f32
```

The value of the last place of an `f32`; see the `real` form for the edges.

### `ulp`

```sysl
ulp(x: f16) -> f16
```

The value of the last place of an `f16`; see the `real` form for the edges. It is `2^-24` at zero
and throughout the subnormals, and `32` at the largest finite value, 65504.

### `y0`

```sysl
y0(x: real) -> real
```

The Bessel function of the second kind of order 0. It is negative infinity at zero and a NaN
below it.

### `y0`

```sysl
y0(x: f32) -> f32
```

The `f32` second-kind Bessel function of order 0; computed at `real`.

### `y1`

```sysl
y1(x: real) -> real
```

The Bessel function of the second kind of order 1.

### `y1`

```sysl
y1(x: f32) -> f32
```

The `f32` second-kind Bessel function of order 1; computed at `real`.

### `yn`

```sysl
yn(n: int, x: real) -> real
```

The Bessel function of the second kind of order `n`.

### `yn`

```sysl
yn(n: int, x: f32) -> f32
```

The `f32` second-kind Bessel function of order `n`; computed at `real`.

## Traits

### `Bits`

```sysl
trait Bits
    width() -> u32
    count_ones(self) -> u32
    count_zeros(self) -> u32
    leading_zeros(self) -> u32
    trailing_zeros(self) -> u32
    leading_ones(self) -> u32
    trailing_ones(self) -> u32
    reverse_bits(self) -> Self
    rotate_left(self, n: u32) -> Self
    rotate_right(self, n: u32) -> Self
```

A value's bits, asked the questions the machine can answer in one instruction.

Every one of these is a shift-and-mask loop a program would otherwise write, and every one of
them is a single instruction on the machines sysl targets -- which is the case for a member
rather than a comment recommending a loop. `count_ones` is `popcnt`, `leading_zeros` is `lzcnt`
or `clz`, and the rotations are `rol` and `ror`.

The membership is the compiler's for the reason `Signed`'s is: the integers are an open family,
so there is no finite list of widths to write an `impl` for. Unlike `Signed`, this covers the
**unsigned** widths too -- a bit pattern is a bit pattern, and `01` already gives `&`, `|`, `^`,
`~` and the shifts to every integer at either signedness.

**What is deliberately not here is `swap_bytes`**, which is `ByteOrder`'s below. Reversing the
byte order needs a whole number of bytes, so a `u4` or a `u12` has no answer to it. Every member
of this trait is total over every integer type, because a `[T: Bits]` body is written once and
instantiated later: a member that worked at `u32` and not at `u12` would turn a bound that was
supposed to have proven an operation into a failure at somebody else's instantiation. So the byte
questions are a trait of their own, whose membership is the widths that have an answer.

| Member | Signature | Description |
|---|---|---|
| `width` | `width() -> u32` | How many bits the type has, asked of the **type** rather than of a value: `u32.width()` is `32`, and `T.width()` inside a `[T: Bits]` body is the width the body was instantiated at. |
| `count_ones` | `count_ones(self) -> u32` | How many bits are set, and how many are clear. |
| `count_zeros` | `count_zeros(self) -> u32` |  |
| `leading_zeros` | `leading_zeros(self) -> u32` | How many bits above the highest one, and below the lowest one. |
| `trailing_zeros` | `trailing_zeros(self) -> u32` |  |
| `leading_ones` | `leading_ones(self) -> u32` | The same two counted over set bits instead, so that `-1` answers the width and `0` answers nothing -- the mirror of the pair above, and what a run of ones at either end is measured by. |
| `trailing_ones` | `trailing_ones(self) -> u32` |  |
| `reverse_bits` | `reverse_bits(self) -> Self` | The bits in the opposite order: the lowest becomes the highest. |
| `rotate_left` | `rotate_left(self, n: u32) -> Self` | Rotate: the bits shifted off one end arrive at the other. |
| `rotate_right` | `rotate_right(self, n: u32) -> Self` |  |

### `ByteOrder`

```sysl
trait ByteOrder
    swap_bytes(self) -> Self
    to_be(self) -> Self
    from_be(self) -> Self
    to_le(self) -> Self
    from_le(self) -> Self
```

A value's bytes, and the two orders they are written to a file or a wire in.

**The membership is every integer whose width is a whole number of bytes**: `u8` through `u64`,
`i16`, `usize`, and `u24` and `u40` too, since three bytes have an order as surely as four do. A
`u4` or a `u12` is not a member, there being no byte to reverse it by, which is why these are not
`Bits`' members (that trait's members answer at every width). One byte is its own reversal, so
every member is total and `u8.swap_bytes()` is the value it was asked of.

**`to_be` and `from_be` are the same reversal, and naming both is the point.** `x.to_be()` says
"this value, about to be written most significant byte first", `x.from_be()` says "these bytes,
read off a big-endian wire" -- on a little-endian machine each is `swap_bytes`, on a big-endian one
each is the value unchanged, and a program that names the direction reads the same on both. The
`_le` pair is the mirror. Every machine sysl targets today is little-endian, so the `_le` pair is
no instruction anywhere yet; it is written so the program still says what it means on the first
machine that is not.

A struct whose fields are all in one order says so once, with `@byte_order(big)`, and is read and
written as plain integers (`reference/attributes.md § @byte_order`) -- these are for a value that
is not in a struct, or a struct whose fields disagree.

| Member | Signature | Description |
|---|---|---|
| `swap_bytes` | `swap_bytes(self) -> Self` | The bytes in the opposite order: `0x1234u16.swap_bytes()` is `0x3412`. |
| `to_be` | `to_be(self) -> Self` | This value as the bytes a big-endian reader expects to find, and back again. |
| `from_be` | `from_be(self) -> Self` |  |
| `to_le` | `to_le(self) -> Self` | This value as the bytes a little-endian reader expects to find, and back again. |
| `from_le` | `from_le(self) -> Self` |  |

### `Float`

```sysl
trait Float: Zero + One + Eq + PartialOrd + Neg + Add + Sub + Mul + Div + Display + Debug
    max_value() -> Self
    epsilon() -> Self
    infinity() -> Self
    nan() -> Self
    pi() -> Self
    sqrt(self) -> Self
    cbrt(self) -> Self
    exp(self) -> Self
    exp2(self) -> Self
    ln(self) -> Self
    log2(self) -> Self
    expm1(self) -> Self
    ln1p(self) -> Self
    log10(self) -> Self
    pow(self, exponent: Self) -> Self
    hypot(self, other: Self) -> Self
    sin(self) -> Self
    cos(self) -> Self
    tan(self) -> Self
    asin(self) -> Self
    acos(self) -> Self
    atan(self) -> Self
    atan2(self, x: Self) -> Self
    sinh(self) -> Self
    cosh(self) -> Self
    tanh(self) -> Self
    asinh(self) -> Self
    acosh(self) -> Self
    atanh(self) -> Self
    floor(self) -> Self
    ceil(self) -> Self
    round(self) -> Self
    trunc(self) -> Self
    round_even(self) -> Self
    nearbyint(self) -> Self
    rint(self) -> Self
    max_num(self, other: Self) -> Self
    min_num(self, other: Self) -> Self
    max(self, other: Self) -> Self
    min(self, other: Self) -> Self
    clamp(self, lo: Self, hi: Self) -> Self
    maximum(self, other: Self) -> Self
    minimum(self, other: Self) -> Self
    total_lt(self, other: Self) -> bool
    fmod(self, divisor: Self) -> Self
    abs(self) -> Self
    copysign(self, sign: Self) -> Self
    to_radians(self) -> Self
    to_degrees(self) -> Self
    signum(self) -> Self
    recip(self) -> Self
    is_infinite(self) -> bool
    is_nan(self) -> bool
    is_finite(self) -> bool
    square(self) -> Self
    log(self, base: Self) -> Self
    lerp(self, to: Self, t: Self) -> Self
```

Mathematics on the floating-point types, offered as a trait rather than as two sets of functions.

The shape was forced by a language decision that has since been reversed, and is kept because it
is the better one anyway. sysl had no overloading when this was written, so a module of free
functions could not call the square root of a `real` and the square root of an `f32` by one name
-- it would have needed `sqrt` and `sqrtf` the way C does, and every caller would have had to
keep track of which width it was holding. `reference/declarations.md § Overloading` now admits
two declarations of one name, so that argument no longer decides anything.

What the trait still buys is the half overloading does not. A method whose result is *arithmetic
over the others* -- the logarithm in an arbitrary base, the hypotenuse -- is written once as a
default and inherited by both widths, where two free functions would need it twice and could
disagree. Dispatch on the receiver is worth having for its own sake too: `x.sqrt()` is the same
three words whichever width `x` is, and changing a declaration from `f32` to `real` sends nobody
editing call sites. `02` allows an `impl` for a built-in precisely so a library can do this.

**What the trait requires and what it answers are two different lists, and the split is where the
mathematics is.** A method whose result C computes -- a range-reduced sine, a correctly rounded
root -- is required, and each width binds it to its own libm entry point. A method that is
arithmetic over the others is a default, written once and inherited by both. So `log` in an
arbitrary base exists in exactly one place, and adding a third floating-point width would be 41
bindings and no new mathematics.

**The constants are members too, and they are how the defaults get to be defaults.** A signum
needs a one to answer with and a reciprocal needs a one to divide, and neither can be written in a
body shared by two widths unless there is a way to ask a type for its own one. `Self.one()` is
that way: a member with no receiver, reached through the type rather than through a value of it
(`02`), so a generic routine bounded by `Float` can build a value of a width it has never met.
What stays per width is what needs a literal that is neither zero nor one -- the two angle
conversions, whose factor is pi over 180.

| Member | Signature | Description |
|---|---|---|
| `max_value` | `max_value() -> Self` | The largest finite value, and the smallest step above one. |
| `epsilon` | `epsilon() -> Self` |  |
| `infinity` | `infinity() -> Self` | The two values no literal spells. |
| `nan` | `nan() -> Self` |  |
| `pi` | `pi() -> Self` | The ratio of a circle's circumference to its diameter, at this width. |
| `sqrt` | `sqrt(self) -> Self` | Roots. |
| `cbrt` | `cbrt(self) -> Self` |  |
| `exp` | `exp(self) -> Self` | Exponentials and their inverses. |
| `exp2` | `exp2(self) -> Self` |  |
| `ln` | `ln(self) -> Self` |  |
| `log2` | `log2(self) -> Self` |  |
| `expm1` | `expm1(self) -> Self` | The two that stay accurate near zero. |
| `ln1p` | `ln1p(self) -> Self` |  |
| `log10` | `log10(self) -> Self` |  |
| `pow` | `pow(self, exponent: Self) -> Self` | Raising to an arbitrary power, and the length of a two-dimensional vector. |
| `hypot` | `hypot(self, other: Self) -> Self` |  |
| `sin` | `sin(self) -> Self` | Circular trigonometry, in radians. |
| `cos` | `cos(self) -> Self` |  |
| `tan` | `tan(self) -> Self` |  |
| `asin` | `asin(self) -> Self` |  |
| `acos` | `acos(self) -> Self` |  |
| `atan` | `atan(self) -> Self` |  |
| `atan2` | `atan2(self, x: Self) -> Self` |  |
| `sinh` | `sinh(self) -> Self` | Hyperbolic trigonometry, and its inverses. |
| `cosh` | `cosh(self) -> Self` |  |
| `tanh` | `tanh(self) -> Self` |  |
| `asinh` | `asinh(self) -> Self` |  |
| `acosh` | `acosh(self) -> Self` |  |
| `atanh` | `atanh(self) -> Self` |  |
| `floor` | `floor(self) -> Self` | Rounding to an integral value. |
| `ceil` | `ceil(self) -> Self` |  |
| `round` | `round(self) -> Self` |  |
| `trunc` | `trunc(self) -> Self` |  |
| `round_even` | `round_even(self) -> Self` | The nearest integral value, a half going to the even neighbour (`2.5` is `2`, `3.5` is `4`, `-0.5` is `-0`), in any rounding mode and without raising inexact. |
| `nearbyint` | `nearbyint(self) -> Self` | The nearest integral value **in the rounding mode in force** (`sysl.fenv`), which is what C's `nearbyint` and `rint` are and what an Arm `vrintr` and `vrintx` compute. |
| `rint` | `rint(self) -> Self` |  |
| `max_num` | `max_num(self, other: Self) -> Self` | The larger and the smaller of two, IEEE 754-2008's maxNum and minNum: **a NaN loses to a number**, so `nan.max_num(1.0)` and `1.0.max_num(nan)` are both `1.0`, and only two NaNs answer a NaN. |
| `min_num` | `min_num(self, other: Self) -> Self` |  |
| `max` | `max(self, other: Self) -> Self` | The larger and the smaller of two as a method, with `max_num`'s and `min_num`'s answers: **a NaN loses to a number**, so `nan.max(1.0)` and `1.0.max(nan)` are both `1.0`, and only two NaNs answer a NaN. |
| `min` | `min(self, other: Self) -> Self` |  |
| `clamp` | `clamp(self, lo: Self, hi: Self) -> Self` | The receiver held to `lo ..= hi`, inclusive at both ends. |
| `maximum` | `maximum(self, other: Self) -> Self` | The larger and the smaller of two, IEEE 754-2019's maximum and minimum: **a NaN wins**, so `nan.maximum(1.0)` and `1.0.maximum(nan)` are both a NaN, and `-0.0` orders below `0.0` -- `(-0.0).maximum(0.0)` is `0.0` and `(-0.0).minimum(0.0)` is `-0.0`, whichever way round. |
| `minimum` | `minimum(self, other: Self) -> Self` |  |
| `total_lt` | `total_lt(self, other: Self) -> bool` | Whether the receiver comes before `other` in IEEE 754's **total order** (`totalOrder`), the order Rust's `f64::total_cmp` gives: negative NaNs, minus infinity, the negative numbers, `-0.0`, `0.0`, the positive numbers, infinity, positive NaNs. |
| `fmod` | `fmod(self, divisor: Self) -> Self` | The remainder of a division that truncates, keeping the sign of the receiver. |
| `abs` | `abs(self) -> Self` | Sign, taken two ways because the two answer differently at the edges. |
| `copysign` | `copysign(self, sign: Self) -> Self` |  |
| `to_radians` | `to_radians(self) -> Self` | Degrees are what a person writes down and radians are what the functions above take, so the conversion belongs beside them rather than in each program that reads an angle from a file. |
| `to_degrees` | `to_degrees(self) -> Self` |  |
| `signum` | `signum(self) -> Self` | The third reading of a sign, and the one that is arithmetic rather than a bit. |
| `recip` | `recip(self) -> Self` | One over the receiver, which is worth a name because a loop that divides by the same value repeatedly should multiply by this instead. |
| `is_infinite` | `is_infinite(self) -> bool` | Whether the receiver is one of the two infinities. |
| `is_nan` | `is_nan(self) -> bool` | The only value that is not equal to itself, which is both the definition and the test. |
| `is_finite` | `is_finite(self) -> bool` | Neither infinite nor NaN, and so a value the arithmetic below will keep meaning something for. |
| `square` | `square(self) -> Self` | The receiver multiplied by itself, which is worth a name for the same reason `hypot` is: it says what was meant, and it evaluates the operand once where `x * x` written over a call evaluates it twice. |
| `log` | `log(self, base: Self) -> Self` | The logarithm in an arbitrary base. |
| `lerp` | `lerp(self, to: Self, t: Self) -> Self` | The point a fraction of the way from the receiver to another, which is the interpolation every program that animates or resamples writes for itself. |

### `Magnitude`

```sysl
trait Magnitude
    type Size: PartialOrd
    magnitude(self) -> Self::Size
```

A size, in whatever terms the type measures its own.

**The associated type is the whole of why this is a trait rather than a function.** A magnitude has
to say what it answers *with*, and there is no one answer: the modulus of a complex number is a
real, the magnitude of an integer is an integer of that same width, and a rational's is a rational.
Fixing the result to `real` would be a floating-point commitment made on behalf of element types
with no floating point in them, and fixing it to `Self` would leave `Complex` out — which is the
one type the trait exists for. `type Size` lets each implementation answer in its own terms and a
generic body name the answer without knowing it.

**`Size` is `PartialOrd` and nothing more**, because comparing two sizes is the whole of what a
size is for here, and a float's size is a float -- which a NaN leaves only partially ordered. A
body wanting arithmetic on one is a body that knows which type it is holding.

**It is not `Ord` on the values, and that distinction is the reason it exists.** `Complex` has no
`Ord` on purpose — no order on the plane respects the arithmetic — and yet `|z|` orders complex
numbers by size perfectly well. Gaussian elimination picking its pivot is the worked example:
`sh.sysl.linalg` chooses the largest remaining cell in a column, which is a comparison every
element type can answer and `<` is not.

**It is `sysl.math` rather than the standard module**, which `Zero` and `One` are and this is not.
Those are the identities of `+` and `*`, so they sit beside the operator catalog and cost a reader
nothing; a magnitude has no operator and its neighbours are `abs` and `Float`, which a program
already imports `sysl.math` to reach.

| Member | Signature | Description |
|---|---|---|
| `magnitude` | `magnitude(self) -> Self::Size` |  |

### `MinMax`

```sysl
trait MinMax
    max(self, other: Self) -> Self
    min(self, other: Self) -> Self
    clamp(self, lo: Self, hi: Self) -> Self
```

The larger and the smaller of two integers, and an integer held to a range, as methods:
`a.max(b)`, `a.min(b)`, `x.clamp(lo, hi)`. These are Rust's `Ord::max`, `min` and `clamp`, and
`Float` has the same three, so a program reaches for the one spelling whatever the number is.

**The free functions `max`, `min` and `clamp` stay**, generic over `Ord`, and they agree with these
on every integer except an inverted range. They are what a type of a program's own uses; these are
what a receiver reads better as.

Unlike `Signed` and `Bits`, the membership is written here rather than in the compiler: one block
over `Integer`, the closed family, covers every width a program may name -- `u12` and `i512` as
surely as `int` -- with the result always the receiver's own type, never a widening.

| Member | Signature | Description |
|---|---|---|
| `max` | `max(self, other: Self) -> Self` | The larger and the smaller of two, and the receiver when they are equal. |
| `min` | `min(self, other: Self) -> Self` |  |
| `clamp` | `clamp(self, lo: Self, hi: Self) -> Self` | The receiver held to `lo ..= hi`, inclusive at both ends. |

### `MulAdd`

```sysl
trait MulAdd
    mul_add(self, a: Self, b: Self) -> Self
```

A multiply and an add rounded once, at the two widths that can promise it.

`x.mul_add(a, b)` is `x * a + b` with the product never rounded on its own: the exact `x * a` is
added to `b` and only the sum is rounded, so it can answer what the two-step form cannot -- the
rounding error of a product, `x.mul_add(a, -(x * a))`, is exact. It is the machine's fused
instruction where the unit has one at that width and C's `fma` or `fmaf` where it does not, which
is slower but still rounded once. In a `@strict_fp` body it is the constrained multiply-add, rounded
in the mode in force and raising its flags.

**It is not one of `Float`'s, because the half widths cannot keep the promise.** Computing an `f16`
multiply-add at `f32` and narrowing rounds twice, and unlike the methods above, whose libm answer is
already an approximation, here the single rounding is the whole of what was asked for.

| Member | Signature | Description |
|---|---|---|
| `mul_add` | `mul_add(self, a: Self, b: Self) -> Self` |  |

### `Signed`

```sysl
trait Signed
    abs(self) -> Self
    signum(self) -> Self
```

Mathematics on the integer types, which cannot be written the way the floating-point half was.

`Float` is a trait with an `impl` per width, and there are two widths. The integers are an **open
family** (`01`): `i5` and `u12` are types a program may name, so there is no finite list of
scalars to write an `impl` for, and five blocks covering `i8` through `isize` would leave `i128`
and every narrow width without one -- a worse surface than none at all.

So membership here is the compiler's, by the same rule that makes an `int` an `Add` without
anything having written `impl Add for int` (`reference/expressions.md § Operator dispatch`). What
is in this file is the part a source declaration can say: the names, the signatures, and what
each one means. Which types are members, and what each member lowers to, is in `CoreTraits`.

**The trait still has to be in scope to be reached** (`reference/traits.md § Reaching a member
through its trait`), exactly as `Float` does. That is what a compiler-provided membership does
*not* change: it settles which types have the member, not which files may name it. So a program
reaches `abs` by importing `sysl.math`, and a program that would rather define its own `abs` for
its own purposes may still do so.

**Below the two traits are the free functions**, which are here rather than in a file of their own
because they are about the same types -- and which are free functions rather than members for a
reason stated where they begin.

| Member | Signature | Description |
|---|---|---|
| `abs` | `abs(self) -> Self` | The magnitude, with the sign discarded. |
| `signum` | `signum(self) -> Self` | Which side of zero the value is on, as a value of its own type: `-1`, `0`, or `1`. |

### `VectorFloat`

```sysl
trait VectorFloat
    exp(self) -> Self
    tanh(self) -> Self
```

The transcendentals a float vector computes lane by lane, written in sysl rather than called.

`v.exp()` and `v.tanh()` are the scalar `Float` methods of the same names in every lane of an
`<N>f32` or an `<N>f64`, at every width. **There is no libm entry point for a register**, so a
lane-wise call to `expf` would take the vector apart, make N calls and put it back together; the
bodies below are instead straight-line arithmetic on the whole register -- a range reduction, a
polynomial and a scale written on the encoding -- so a loop over them stays a loop of vector
instructions. Neither body has a branch: the edges (an overflow, an underflow, a NaN, an infinity,
a negative zero) come out of the same arithmetic, or are chosen by a `select`, in every lane at once.

**Each lane is within one ulp of the C library's scalar answer**, which the tests check over every
`f32` and over a dense sweep of `f64`. That is as close as two good implementations of a function
that is not correctly rounded can promise to agree; it is not bit for bit, so a program that needs
the scalar's exact bits calls the scalar.

They need no C library and allocate nothing, so they are there on a target with neither. A
half-width lane has no impl: widen it to `f32` first, as the lane-wise square root asks.

| Member | Signature | Description |
|---|---|---|
| `exp` | `exp(self) -> Self` | `e` raised to each lane. |
| `tanh` | `tanh(self) -> Self` | The hyperbolic tangent of each lane: odd, so a negative zero answers itself, and `±1` from where the answer rounds to it. |

## Implementations

### Float for bf16

```sysl
impl Float for bf16
```

Bfloat16 -- binary32's range at a quarter of its precision, and the other way sixteen bits can be
divided up.

**It is not a smaller `f16`, it is a shorter `f32`**, and the difference is the whole reason both
exist. `f16` spends five bits on the exponent and ten on the significand, so it is precise to
about three decimal digits and runs out of range above 65504. `bf16` spends eight and seven: it is
precise to about two digits and reaches 3.4e38, exactly as far as an `f32`, because its bits *are*
an `f32`'s top sixteen. So a value that overflows an `f16` is ordinary here, and a value the two
both hold is held more accurately there.

Everything the width above says about widening applies unchanged and for the same reason: `f32`
holds every `bf16` exactly, and libm has no entry point at this width either.

### Float for f16

```sysl
impl Float for f16
```

Binary16, and the first width whose mathematics is not its own.

**libm stops at `float`.** There is no half-width entry point to bind -- no `sqrth`, no `sinh` that
means the square root of a half -- because no C library offers one, and nothing about the width
suggests one is coming: sixteen bits of significand is a storage format, and the machines that
compute in it compute a lane at a time rather than a value at a time. So every body below widens to
`f32`, calls the `f`-suffixed entry point the width above already binds, and narrows the answer.

**That is not a compromise, it is the correct answer, and the reason is worth stating once here
rather than doubted at each of the thirty-odd methods that use it.** `f32` holds every `f16`
exactly -- more exponent range and more than twice the significand -- so widening loses nothing.
The `f32` result is then within half an `f32` ulp of the true answer, and narrowing rounds it to
the nearest `f16`. Two roundings rather than one, and the first is so much finer than the second
that it changes the result only for an answer sitting within an `f32` ulp of the midpoint between
two `f16` values -- which is the accuracy libm itself promises, not a loss this widening
introduced.

**The constants are written as the mathematics rather than as this width's nearest value.** A
literal is narrowed to the type it is written at, so `3.141592653589793f16` *is* the nearest `f16`
to pi and says which number was meant, where the eight digits that spelling rounds to would only
say what came out. The two that have to be exact are exact anyway: the largest finite `f16` is
65504, and its epsilon is two to the minus tenth.

### Float for f32

```sysl
impl Float for f32
```

Binary32. Every body here is its binary64 counterpart with libm's `f`-suffixed entry point and a
literal of this width, which is the duplication the trait exists to keep out of programs.

### Float for real

```sysl
impl Float for real
```

Binary64, which is what `real` names and what a float literal is unless it says otherwise.

### Magnitude for f32

```sysl
impl Magnitude for f32
```

*At the narrower width the size is an `f32`, and deliberately not the `real` it would widen to.**
Widening is what an implementation fixing the result to `real` would have forced on every caller;
a program working in `f32` compares sizes in `f32` and pays for no conversion.

### Magnitude for real

```sysl
impl Magnitude for real
```

The floats answer with themselves. `abs` clears the sign bit, so a negative zero and a NaN come
back the way `Float` documents them rather than through a comparison of this file's own.

### Magnitude for T

```sysl
impl[T: Integer] Magnitude for T
```

Every integer type, at every width and either signedness, in one block: the `iN`/`uN` families are
open (`01`), so no list of blocks covers them and a bound over `Integer` is what stands in for the
list. It is the same shape `Display` is written in.

**The size is `T::Base`, the integer the type is built on, and not `T` itself**, which is what
lets a subtype in. A `within` range need not hold its own sizes: `int within -10..-5` measures
5 to 10, and `int within -50..10` measures up to 50, so a size typed `T` would trap on values the
type holds perfectly well. The base always holds them, at the same width. A plain integer's base
is itself, so nothing changes there; a `new` type answers in its base, which costs nothing a size
is for, since a size promises comparison and no more. The work is done in the base too, because a
subtype's arithmetic checks its range at every step and its range need not hold zero.

**Negated as `zero -% v` rather than as `-v`, which is what keeps the unsigned widths in**: unary
`-` requires `Neg`, which the language gives to the signed integers alone, while a subtraction is
every integer's. On an unsigned type the branch is never taken and the subtraction is never
performed. `gcd` in `integer.sysl` takes the same route for the same reason.

**At the most negative value this answers that value again**, exactly as `Signed.abs` does: the
magnitude is one larger than the width can hold, and the negation is the wrapping one. Answering
anything else would need a wider type to answer in, which is a promise a size cannot make.

### MinMax for T

```sysl
impl[T: Integer] MinMax for T
```

### MulAdd for f32

```sysl
impl MulAdd for f32
```

### MulAdd for real

```sysl
impl MulAdd for real
```

### VectorFloat for <N>f32

```sysl
impl[const N: usize] VectorFloat for <N>f32
```

binary32. `exp` reduces `x` to `r = x - k ln 2` with `|r| <= ln 2 / 2`, takes `e^r` from Cephes's
degree-seven minimax polynomial, and multiplies by `2^k` in two halves, so a `k` too small for one
normal power of two still scales a normal number and the subnormal answer is rounded only by the
last multiply. `ln 2` is split in two so that `k ln 2` is subtracted without losing `r`'s digits.

The input is first clamped to `[-104, 89]`: past either end the answer is already zero or an
infinity, and the clamp keeps `k` inside the exponent field. A NaN passes through the clamp, since
no comparison is true of it, and every step after it answers a NaN.

### VectorFloat for <N>f64

```sysl
impl[const N: usize] VectorFloat for <N>f64
```

binary64: the same reduction and scale, with `e^r` from its Taylor polynomial to the thirteenth
power (whose remainder is below a hundredth of an ulp on `|r| <= ln 2 / 2`), fdlibm's split of
`ln 2`, and a clamp of `[-746, 710]`. `tanh` below `0.625` is Cephes's rational form.
