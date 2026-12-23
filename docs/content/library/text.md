---
title: The text module
summary: "`sysl.text` — validating bytes into text, walking it by character, searching and trimming without an allocator, building and splitting with one, and reading values back out."
weight: 20
---

**Every declaration in `sysl.text`, with its signature:** [the generated API page](/api/sysl-text/#index). This page is the argument — what the module is for, and how its pieces fit; that one is the list.

A `string` is [an immutable, validated `[]u8`](/reference/types/), and the language gives it a few
things directly: its length, its bytes, a boundary-checked substring, and a cursor over its
characters. Everything a program then *does* with text — validate, classify, search, trim, split,
join, build, parse — is `sysl.text`, and none of it is a language feature.

**One piece of the module is reached without being named.** `s.chars` is a member the compiler
provides, and it calls this module's `chars_of` by key rather than by resolving the word — so
walking characters costs a program nothing, not even an import line:

```sysl
var s = "héllo"

println(s.len, s.bytes.len)

for c in s.chars
    prints(c.to_string())
    prints(".")

prints("\n")
println(s[0..<1], s.bytes[1])
```

```output
6 6
h.é.l.l.o.
h 195
```

Six bytes and five characters, and `s.bytes[1]` is `195` — the first half of `é`. That is the whole
of what this module is about: the two counts are different numbers, and every operation here is
explicit about which one it works in.

## What is in it

The module is seven files, and the boundaries between them are arguments rather than filing:

| file | holds | why it is a file |
|---|---|---|
| `utf8.sysl` | `from_utf8`, `from_utf8_lossy`, `is_utf8`, `validate_utf8`, `Utf8Error`, `char_from_u32`, `from_cstring`, `is_char_boundary`, `Chars`, `CharIndices` | the validity seam — what turns bytes into text |
| `ascii.sysl` | trait `Ascii`, implemented for `u8` **and** `char` | classification, **named for the range it answers over** |
| `find.sysl` | trait `Search`, implemented for `string` **and** `[]const u8` | everything that makes **no new bytes** |
| `edit.sysl` | `split`, `fields`, `lines`, `join` (and trait `Join`, the same as a member of `[]const string`), `repeat`, `replace_all`, `replace_first`, `to_upper`, `to_lower` | everything that **does** — so it needs an allocator |
| `parse.sysl` | `ParseError`, `parse_bool`/`int`/`long`/`uint`/`ulong`/`real` and the `_base` forms, each over a `string` and over a `[]const u8` | the direction `x.to_string()` does not go |
| `build.sysl` | `StrBuilder`, `CString`, `str_builder_with_capacity` | gathering text, and the copy C reads |
| `width.sysl` | `char_columns`, `columns` | **data, not algorithm** — 502 ranges of the Unicode Character Database |

Two of those rows carry the module's whole design, and they are worth reading before anything else.

**`Ascii` and `Search` are each written once over two receivers.** sysl had no
[overloading](/reference/declarations/) when they were written, so the obvious shape was two sets of
functions — `is_digit` for a byte and some suffixed twin for a
character; a search over `string` and another over `[]u8`. The older sysl did exactly that and paid
1,630 lines of near-identical code for it. A trait says "either of these" instead: each
implementation supplies two or three members and every operation is a default written once against
them.

**The `find`/`edit` split is the allocator, not taxonomy.** A search answers with an offset or a
`bool`; a trim answers with a *view* of what it was given. Neither makes a byte that was not already
there, so all of `find.sysl` is reachable under [`no alloc`](/reference/modules/) — and a program
that only searches never links an allocator on account of a `join` it does not call. That is
demonstrated [below](#the-half-that-allocates), because the compiler enforces it.

## Characters and bytes

| operation | spelling | cost |
|---|---|---|
| byte length | `s.len` | O(1) |
| byte at an index | `s[i] -> u8` | O(1), bounds-checked |
| substring | `s[a..b] -> string` | O(1), shares; bounds-checked **and** boundary-checked |
| the bytes | `s.bytes -> []const u8` | O(1) view |
| the characters | `s.chars -> Chars` | O(1) per step |
| concatenation | `a + b` | O(n), allocates |

Every row but one yields a value or a view. `s.chars` yields a **sequence**, and it has to: the
decoding is what makes the scalar values, so there is nothing a string could hand out the way a
container hands out a view of its storage. So `Chars` carries a position and answers "the next one",
which is the whole of the [iteration protocol](/library/core/).

The cursor validates nothing, and does not need to — a `string` is well-formed UTF-8 by
construction, so the decoder reads the width off the lead byte and takes the continuation bytes as
given. A `Chars` built over a `[]u8` that is *not* a string is an ordinary struct over ordinary
bytes: it gives the garbage-in answer and never reads past the end, since every byte it takes goes
through the slice's own bounds check.

### Driving a cursor by hand

A `for` walks a **copy** of a cursor, so a loop over `s.chars` cannot be asked afterwards where it
got to. A program that needs to know drives the cursor itself, and `Chars` offers three things by
value for exactly that — `offset`, `peek` and `count`, none of which consume anything:

```sysl
import sysl.text.{char_indices, is_char_boundary}

var s = "héllo"

println(s.len, s.chars.count())
println(s.chars.peek().unwrap())

var cur = s.chars

println(cur.offset)
println(cur.next().unwrap())
println(cur.offset, cur.count())

for pair in char_indices(s.bytes)
    println(pair.0, pair.1)

println(is_char_boundary(s.bytes[1]), is_char_boundary(s.bytes[2]))
println(s[1..<3])
```

```output
6 5
h
0
h
1 4
0 h
1 é
3 l
4 l
5 o
true false
é
```

**Read the `char_indices` column downward: 0, 1, 3, 4, 5.** The jump from 1 to 3 is `é` being two
bytes wide, and it is the entire reason this walk exists. The offset reported is each character's
**first** byte, so a slice built from two of them lands on boundaries by construction — which matters,
because `s[a..b]` *traps* on a mid-codepoint bound rather than handing back something that is not
text.

`is_char_boundary` asks the same question of a single byte: one mask and one comparison, since a
continuation byte is the only one matching `10xxxxxx`. It is what a program walking backwards, or
snapping an arbitrary offset onto a boundary, would otherwise write inline.

### What that shape is for

This is a lexer, and it is why `offset` and `peek` are on the cursor at all — without them a scanner
has to index bytes by hand and decode a second time:

```sysl
import sysl.text.Ascii

scan(src: string)
    var cur = src.chars

    while cur.peek().is_some()
        var start = cur.offset
        var c = cur.peek().unwrap()

        if c.is_alpha()
            while cur.peek().unwrap_or(' ').is_alnum()
                cur.next()

            println("word  ", src[start..<cur.offset])
        elif c.is_digit()
            while cur.peek().unwrap_or(' ').is_digit()
                cur.next()

            println("number", src[start..<cur.offset])
        else
            cur.next()
end scan

scan("let x1 = 42")

var s = "héllo"
var walked = 0

for c in s.chars
    walked += 1

println("after the loop the cursor is untouched:", s.chars.offset, walked)
```

```output
word   let
word   x1
number 42
after the loop the cursor is untouched: 0 5
```

`src[start..<cur.offset]` is an O(1) substring sharing the source's bytes — a token costs a retain
and no copy.

## Validating bytes into text

```sysl
from_utf8(b: []const u8) -> Result[string, Utf8Error]
from_utf8_lossy(b: []const u8) -> string
from_cstring(p: *const u8) -> Result[string, Utf8Error]
is_utf8(b: []const u8) -> bool
validate_utf8(b: []const u8) -> Option[int]
char_from_u32(u: u32) -> Option[char]

struct Utf8Error
    offset: usize
    truncated: bool
```

**`is_utf8` and `validate_utf8` answer the question without building anything.** `validate_utf8`
gives the offset of the first byte that keeps the input from being UTF-8, or `None` when all of it
is; a sequence cut off by the end is reported at its lead byte. They run the same vectorised scan as
`from_utf8`, so the offset is the one its `Utf8Error` carries, and neither allocates.

```sysl
import sysl.text.{is_utf8, validate_utf8}

var bad: [4]u8 = [104, 105, 255, 106]

println(is_utf8("héllo".bytes))
println(validate_utf8(bad))
println(validate_utf8("héllo".bytes))
```

```output
true
Some(2)
None
```

**The compiler supplies exactly one primitive here — `str_cast`, which takes a `[]u8` as a `string`
with nothing looked at — and everything on top of it is ordinary sysl.** Nothing in a byte-by-byte
scan needs anything the language does not already offer. What no sysl body can write is the last
line, because every *safe* route to a `string` already carries the guarantee. The primitive itself
is imported from `sysl.raw` (`import sysl.raw.str_cast`), with the raw tier's other casts.

`from_utf8_unchecked` is that primitive's public name and is an ordinary function of this module —
one line, `str_cast(b)` — so the pair a caller chooses between sits together here. It was a compiler
form in scope everywhere until 0.0.82, which is why older code calls it with no import.

**`str_view(b: []u8) -> string` is its sibling that does not copy**, and it is here for the same reason:
a reader choosing among the three conversions finds them in one module. The string shares the slice's
owner, so it costs no allocation and **sees every later write** through `b` — which is what a buffer
grown in place and read back as text at every step wants, and why its caller owes a second promise
beyond valid UTF-8: nothing writes the bytes the string covers while the string is alive. It is one
line over the raw-tier `str_alias(b)`, the in-place counterpart of `str_cast`; the whole contract,
with a program, is in [strings § A string that shares a buffer](/reference/strings/#a-string-that-shares-a-buffer).

The validator is Unicode's well-formedness table rather than a decode-then-range-check, and the
difference shows in what it costs to be right: in the table the **lead** byte fixes the legal range
of the byte after it — `E0` demands `A0..BF`, `ED` only `80..9F`, `F0` demands `90..BF`, `F4` only
`80..8F` — so an overlong encoding, a surrogate, and a value past `10FFFF` are all rejected at the
second byte by the same test, before any code point is assembled.

`Utf8Error` has `==` (two are equal when offset and `truncated` agree), so a decoder's result
compares directly: `from_utf8(b) == Err(Utf8Error(0, false))`, or `Some(Ok("hi"))` for an
`Option[Result[string, Utf8Error]]`.

`Utf8Error` carries the offset and **one** distinction beyond it:

```sysl
import sysl.text.from_utf8

var good: [3]u8 = [104, 195, 169]
var cut: [2]u8 = [104, 195]
var surr: [3]u8 = [237, 160, 128]

from_utf8(good) match
    Ok(t) -> println("ok", t)
    Err(e) -> println("refused", e.offset, e.truncated)

from_utf8(cut) match
    Ok(t) -> println("ok", t)
    Err(e) -> println("refused", e.offset, e.truncated)

from_utf8(surr) match
    Ok(t) -> println("ok", t)
    Err(e) -> println("refused", e.offset, e.truncated)
```

```output
ok hé
refused 1 true
refused 0 false
```

**`truncated` is the only thing a caller can act on differently.** The second input is `h` followed
by a lead byte with its continuation missing — more bytes would fix it, which is exactly the case a
program reading a stream in chunks is in. The third is a surrogate: no continuation could rescue it,
and reading further is reading past an error. A taxonomy of fault names would give a caller more to
match on and nothing more to *do*.

The bytes are **copied**, not viewed, which is why this entry requires an allocator. A `[]u8` is
writable and a `string` is not, so sharing would let a later write through the slice change a value
that had already been checked. Copying is what makes the validation mean anything afterwards.

`char_from_u32` is the same shape one scalar down — the fallible half of `u32 -> char`, refusing a
surrogate or anything past `10FFFF`, where the plain `char(u)` conversion traps instead. It is a free
function because a scalar has no member namespace to hang a `char.try` on.

### When a refusal is the wrong answer: `from_utf8_lossy`

A `Result` is right when the bytes *ought* to be valid, and wrong when they carry whatever was sent.
Text off a wire, out of a serial port, or in a file somebody else wrote is the second case, and a
program reading it usually wants something it can show a person rather than a fault it can only
report. `from_utf8_lossy` keeps what is well-formed and puts **U+FFFD** where the rest was.

```sysl
import sysl.text.from_utf8_lossy

var cut: [3]u8 = [97, 226, 130]
var stray: [3]u8 = [97, 255, 98]

println(from_utf8_lossy("héllo".bytes))
println(from_utf8_lossy(cut))
println(from_utf8_lossy(stray))
```

```output
héllo
a�
a�b
```

**One replacement per maximal ill-formed subsequence, not one per byte.** The second input is `a`
followed by two thirds of a euro sign: those two bytes are one truncated character, so they become
one U+FFFD and not two. That is what Unicode recommends, and it is the part a hand-rolled
skip-a-byte-and-retry loop gets wrong.

It walks the same table `from_utf8` does, so the two cannot come to disagree about which bytes are
text — they differ only in what they do about the ones that are not. Valid input costs a single walk
and no allocation at all.

## Classification: `Ascii`

```sysl
trait Ascii
    code(self) -> u32
    to_upper(self) -> Self
    to_lower(self) -> Self

    is_ascii(self) -> bool
    is_digit(self) -> bool
    is_upper(self) -> bool
    is_lower(self) -> bool
    is_alpha(self) -> bool
    is_alnum(self) -> bool
    is_space(self) -> bool
    is_blank(self) -> bool
    is_hex_digit(self) -> bool
    is_punct(self) -> bool
    is_print(self) -> bool
    is_graph(self) -> bool
    is_control(self) -> bool
    digit_value(self, base: int) -> Option[int]
```

Three members are required; every classifier below the line is a default written once over `code()`.
Adding one is a line in the trait and nothing in either implementation.

**The name is the promise.** This answers over the ASCII range and nothing else — a value at or above
128 answers `false` to every question rather than being guessed at. That is what `is_ascii` is for:
it distinguishes "not a letter" from "not a letter I can see". Real Unicode classification needs
property tables, which must not be in a kernel, so it is a module of its own in this library,
[`sysl.unicode`](/library/unicode/): `is_alpha`, `is_digit`, `is_space` and the rest answered from the
Unicode Character Database, over a `char` and above 127 too. A program for a board imports `Ascii`
and pays for no tables.

`is_blank` and `is_graph` are C's narrower pair: `is_blank` is the space and the tab, the two that
separate fields on a line without ending it, and `is_graph` is `is_print` without the space.

The older sysl called the equivalent module `unicode` and classified nothing above 127, so every
caller read a promise the code did not keep. This name exists to avoid that.

```sysl
import sysl.text.Ascii

println(u8('7').is_digit(), u8('7').is_alpha(), u8('7').digit_value(10).unwrap())
println(u8('f').digit_value(16).unwrap(), u8('z').digit_value(16).is_none())
println('é'.is_ascii(), 'é'.is_alpha(), 'é'.to_upper())
println('A'.to_lower(), u8('a').to_upper())
```

```output
true false 7
15 true
false false é
a 65
```

Two things in that last line. `'é'.to_upper()` is `é` — **both conversions are total**, leaving
anything that is not a letter of the other case exactly as they found it, which is what makes mapping
one over arbitrary text safe rather than merely defined. And `u8('a').to_upper()` prints `65`, not
`A`: it answers in the receiver's own type, and a `u8` renders as a number. That is the only reason
the two conversions are per-implementation at all — the arithmetic is identical.

`digit_value(base)` is here rather than beside the parsers because it is a question about a
character, and because parsing wants exactly this and nothing else from a digit. Letters count from
ten in either case, so base 16 and base 36 need no separate spelling, and a base outside 2..36
answers `None` for every input rather than trapping — the caller that passed it is the one that can
say what to do about it.

## Searching and trimming: `Search`

```sysl
trait Search
    view(self) -> []const u8
    slice(self, lo: usize, hi: usize) -> Self

    is_empty(self) -> bool
    starts_with(self, prefix: Self) -> bool
    ends_with(self, suffix: Self) -> bool
    index_of(self, needle: Self) -> Option[usize]
    index_of_from(self, needle: Self, from: usize) -> Option[usize]
    last_index_of(self, needle: Self) -> Option[usize]
    last_index_of_from(self, needle: Self, from: usize) -> Option[usize]
    index_of_byte(self, b: u8) -> Option[usize]
    index_of_byte_from(self, b: u8, from: usize) -> Option[usize]
    last_index_of_byte(self, b: u8) -> Option[usize]
    last_index_of_byte_from(self, b: u8, from: usize) -> Option[usize]
    contains(self, needle: Self) -> bool
    has_byte(self, b: u8) -> bool
    count_of(self, needle: Self) -> usize

    trim(self) -> Self
    trim_start(self) -> Self
    trim_end(self) -> Self
    trim_matches(self, cutset: Self) -> Self
    trim_start_matches(self, cutset: Self) -> Self
    trim_end_matches(self, cutset: Self) -> Self
```

Two required members carry all of it. **`view` is the whole of what a `string` and a `[]const u8`
disagree about** — the bytes to look at. **`slice` is what lets a trim answer with a view rather than
a copy**, and it is required rather than defaulted because a default cannot build a `Self`.

There is deliberately no `len`: both implementations already have one the compiler provides, and a
trait member of that name would hide it rather than agree with it.

```sysl
import sysl.text.Search

var s = "  hello, world  "

println(s.trim())
println(s.contains("world"), s.index_of("world").unwrap())
println("aaa".count_of("aa"), "--x--".trim_matches("-"))
println("path/to/file.txt".last_index_of_byte('/').unwrap())
println("// comment".starts_with("//"), "file.txt".ends_with(".txt"))
```

```output
hello, world
true 9
1 x
7
true true
```

**`"aaa"` contains one `"aa"`, not two.** Counting is non-overlapping and left to right, which is the
same rule `replace_all` substitutes by — so the number `count_of` reports and the number of
replacements made always agree.

`index_of` answers with an `Option` rather than a sentinel such as `-1`, because a sentinel is a
value the type calls ordinary and every caller has to remember to check.

### `from` names a place to start, and the answer is an offset in the whole receiver

Every search has a `_from` form, and they read as one rule: the search is over `self[from..]`, and
what comes back is an offset into the receiver rather than into the suffix. So walking every
occurrence is `index_of_from(needle, k + 1)` from the last one, with no slicing and no arithmetic to
add back on.

**A backward search given a `from` looks at that same suffix**, and answers with the *last*
occurrence in it — it does not run downwards from `from`. That is the half worth reading twice,
because the other convention is the one some libraries pick.

```sysl
import sysl.text.Search

val s = "abcabcabc"
var at = s.index_of("abc")

while at.is_some()
    val k = at.unwrap()

    println(k)
    at = s.index_of_from("abc", k + 1)

println(s.last_index_of_from("abc", 4).unwrap())
println(s.index_of_byte_from('c', 3).unwrap(), s.last_index_of_byte_from('c', 3).unwrap())
println(s.index_of_from("abc", 999).is_none())
```

```output
0
3
6
6
5 8
true
```

**A `from` past the end answers `None` rather than trapping**, which is what makes the loop above
safe to write: at the last occurrence, `k + 1` may be the length itself and beyond, and neither is a
position the search has to be protected from. The length *is* a position for the empty needle, which
is found there as it is found anywhere.

### The searches are sub-linear, and nothing about them is observable

`index_of`, `last_index_of` and `count_of` are Boyer-Moore-Horspool for a needle of two bytes or
more: the window is aligned by the needle's last byte, and a mismatch shifts it by however far that
byte's own last occurrence in the needle is from the end — so the common case reads a fraction of the
haystack rather than all of it. On a megabyte in which the needle's first byte occurs four thousand
times, `index_of` went from 478 to 35 microseconds when this replaced the naive scan, and `count_of`
from 491 to 34.

**None of the answers moved**, which is the point: the offsets, the empty-needle conventions and the
non-overlapping count are exactly what they were, and the library's own test compares the two
searches against each other over a few thousand random inputs.

**The shift table is 256 bytes on the stack**, so the module still allocates nothing and is still
reachable under `@no_alloc` — a shift is capped at 255 rather than widened to a machine word, since a
shift shorter than the ideal one is still correct. Below **32 bytes** of haystack the naive scan is
the faster answer and is still what runs; that is where the two were measured to cross, which is a
good deal lower than the table's fixed cost suggests. A one-byte needle never builds a table at all.

### A byte-level search over UTF-8 is correct, not a shortcut

UTF-8 is self-synchronizing: a continuation byte is distinguishable from a lead byte, so a
well-formed needle **cannot** match starting anywhere but at a character boundary. So these ignore
encoding entirely, and an offset one of them returns is always safe to slice at.

Trimming whitespace is safe from the other side of the same fact — every whitespace byte is ASCII, so
every byte removed is a whole character and every bound left behind is one the receiver already had.

**A cutset is a set of bytes, and that is the group's one caveat.** A non-ASCII character in a cutset
is its bytes and not itself, so such a cutset can cut a character in half — which for a `string` is a
trap rather than a wrong answer. The whitespace trims are the ones without a caveat.

### The second implementation, and what it is for

`Search` is implemented for `[]const u8` as well, and that receiver is the point of the trait: bytes
that are not text, or not yet — what a program has read off a socket or a file before it knows
whether it is UTF-8.

```sysl
import sysl.text.Search

var raw: [3]u8 = [104, 105, 33]
var needle: [2]u8 = [105, 33]

println(raw[..].contains(needle), raw[..].index_of(needle).unwrap())
println(raw[..].starts_with([104]), raw[..].is_empty())
println("  hello  ".bytes.trim().len)
```

```output
true 1
true false
5
```

`raw[..]` is a `[]u8` — writable — and the implementation is written for `[]const u8`. It resolves
because [a `[]T` is accepted wherever a `[]const T` is wanted](/reference/types/): the read-only bit
is part of one type rather than making two, and a receiver is such a place. The reverse does not
hold, and must not: a member written for a `[]T` may write through its receiver.

## Trimming a `string` is Unicode; trimming bytes is not

`trim`, `trim_start` and `trim_end` are `Search` members, so both receivers have them — and they
answer **differently**, on purpose.

```sysl
import sysl.text.Search

val s = "\u{a0}\u{3000}hi\u{85}\u{a0}"

println(s.trim())
println(s.bytes.trim().len, s.trim().len)
```

```output
hi
11 2
```

Those are a no-break space, an ideographic space and the next-line control. **A `string` is text**, so
the question has a character-level answer: the receiver decodes and tests
[`sysl.unicode.is_space`](/library/unicode/), which is the database's own `White_Space` property.
**A `[]const u8` is not text**, so it walks bytes and tests `Ascii.is_space` — and it must, because a
byte is not a character: a no-break space is `0xc2 0xa0`, and neither of those is a space on its own.
A wire format wants the ASCII answer, and that is the receiver a program reading one has.

This was ASCII on both receivers until the Unicode database arrived in the library, which is an
accident of ordering rather than a decision — the set only widened, so every ASCII input answers
exactly as it did. A caller that wants the old behaviour on text has `s.bytes.trim()`.

**No locale enters into it**, here or anywhere else in this module. Whitespace is not
locale-sensitive in any case; casing is where that bites, and `to_upper` says so.

## The half that allocates

`split`, `fields`, `lines`, `join`, `repeat`, `replace_all`, `replace_first`, `to_upper` and `to_lower` are free functions over
`string`, not members of `Search`. **A trait default cannot write them** — it would have to build a
`Self` out of new bytes, and there is no way for a trait to say how. That is the honest boundary of
the write-it-once trick, and it falls exactly where the allocator does.

```sysl
import sysl.text.{split, fields, join, repeat, replace_all, to_upper, to_lower}

var parts = split("a,b,,c", ",")
var words = ["x", "y", "z"]

println(parts.len, parts[0], parts[2] == "", parts[3])
println(fields("  one   two  ").len)
println(join(words, "-"))
println(repeat("ab", 3), repeat("ab", 0) == "")
println(replace_all("aaa", "aa", "b"))
println(to_upper("héllo"), to_lower("HÉLLO"))
```

```output
4 a true c
2
x-y-z
ababab true
ba
HÉLLO héllo
```

**Every one of them but `join` is also a member of `string`**, through the `Text` trait, which is in
scope without an import like `Search`: `s.split(",")`, `s.fields()`, `s.lines()`, `s.repeat(n)`,
`s.replace_all(old, new)`, `s.replace_first(old, new)`, `s.to_upper()`, `s.to_lower()`, and the `_fold` family as `s.eq_fold(t)`,
`s.starts_with_fold(p)`, `s.ends_with_fold(p)`, `s.contains_fold(n)`. A method answers what its free
function answers, the free functions stay, and the calls chain. A program's own `split` function, or
its own trait's `split` on `string`, is unaffected: a free function is not a member, and a trait the
file declares or imports is searched before the library's.

`Text` also carries **`s.copy()`**, the one member with no free function beside it: the bytes copied
into a string that owns them (`reference/strings.md`), written `str_cast(self.bytes)`.

```sysl
var line = "  alpha,beta,,gamma  "

println(line.trim().split(",").len)
println("one\r\ntwo\nthree\n".lines().len)
println("  one   two  ".fields().join("|"))
println("ab".repeat(2).to_upper(), "Straße".eq_fold("STRASSE"))
println("xx a,b yy"[3..<6].split(",").join("+"))
```

```output
4
3
one|two
ABAB true
a+b
```

**`replace_first` replaces only the first occurrence**, the one `index_of` finds and the first
`replace_all` would replace; the rest of the string is left as it was. The name says *first* because
a bare `replace` beside `replace_all` reads, as it does in Rust and Python, as all of them. Where the
pattern does not occur the string comes back unchanged, and an empty pattern matches nowhere, as it
does for `replace_all`:

```sysl
println("aXbX".replace_first("X", "-"), "aXbX".replace_all("X", "-"))
println("aaa".replace_first("aa", "b"))
println("wörld ö".replace_first("ö", "o"))
println("abc".replace_first("z", "-"), "abc".replace_first("", "-"))
```

```output
a-bX a-b-
ba
world ö
abc abc
```

**`join` is a member of any slice, array or `Buf` of printable elements**, through the `Join` trait,
which is Scala's `mkString`: `parts.join(", ")` is `join(parts, ", ")` for strings, and every other
element renders through its `Display` straight into the one buffer, with no string made per element:

```sysl
import sysl.buf.{Buf, buf}
import sysl.text.split

struct Pt derives Display
    x: int
    y: int

val words = ["x", "y", "z"]
var names: Buf[string] = buf()

names.push("ann")
names.push("bo")

println(split("a,b,c", ",").join(" + "))
println(words.join("-"), words[0..<1].join("-"))
println(names.join(", "))
println([1, 2, 3].join(", "))
println([Pt(1, 2), Pt(3, 4)].join("; "))
```

```output
a + b + c
x-y-z x
ann, bo
1, 2, 3
Pt(1, 2); Pt(3, 4)
```

**`to_upper("héllo")` is `HÉLLO`.** These walk *characters* rather than bytes and go through
`push_char`, so every way into the builder still carries the UTF-8 guarantee and no unchecked
primitive is named — and it works because [`sysl.unicode.to_upper`](/library/unicode/#case-mapping-is-a-character-at-a-time-and-folding-is-not) is total, so a
character the database has no mapping for is re-encoded to exactly the bytes it arrived as. A byte
map would be the faster loop and would need a raw-byte way into a builder, which is the one thing the
builder deliberately does not offer.

**These used to map ASCII and nothing else, and this page used to say why.** `to_upper("héllo")` was
`HéLLO` — half the string changed and half not, because the mapping was `Ascii for char` under a
fully general name. The argument for leaving it there was a measurement: the simple case table is
about 1,357 range entries and roughly 16KB, and `sysl.text` is not optional, being what places a
diagnostic's caret, so *every freestanding program would link it*.

**The measurement was right and the inference was wrong.** What a program links is decided by the
functions it calls, not by the modules it names: the standard library is an archive with an object
per C file, a member is pulled in only to resolve a symbol something already referenced, and the link
drops what nothing reaches. A program whose whole text is `println(1)` carries no table today, and
`sysl.unicode` is in the standard library — the whole Unicode Character Database, not just the case
mapping. [Its page](/library/unicode/#what-it-costs) has the numbers.

**For a protocol identifier, reach for [`Ascii`](#classification-ascii) instead**, which
is unchanged and is named for the range it answers over. An HTTP header name, a scheme and a hostname
label are ASCII by definition, and Unicode case mapping carries characters *into* that range — the
Kelvin sign lowercases to a plain `k` — so two identifiers that were not equal can compare equal once
either is lowered.

**What is still true is the shape of the mapping.** It is the *simple* one, character for character,
so `ß`, which has no simple uppercase, stays `ß` rather than becoming `SS` — the full casing most
languages answer with. A caller who wanted `SS` was comparing two strings, and
[`fold`](/library/unicode/#case-mapping-is-a-character-at-a-time-and-folding-is-not) is that
operation. *Locale-sensitive* casing — Turkish dotless `ı` — still needs a notion of locale the
library does not have.

**`split` drops nothing and `fields` drops whitespace.** Adjacent separators yield an empty piece
between them and a separator at either end yields an empty piece outside it, so `"a,b,,c"` is four
pieces of which the third is empty. `fields` is not `split` on a space: a run of whitespace separates
two fields rather than producing empty ones between them, which is what reading a line of columns
wants.

**`lines` is the reader's split.** It cuts at `\n`, drops a `\r` just before it, yields a last line
that has no terminator, and does not invent an empty line after a final terminator, so `"a\n"` is one
line where `split("a\n", "\n")` is two. An empty string has no lines, and a lone `\r` not followed by
`\n` stays in its line. The lines are views, as `split`'s pieces are.

```sysl
import sysl.text.lines

for l in lines("one\r\ntwo\n\nlast")
    println(l.len, l == "two")

println(lines("a\n").len, lines("").len, lines("a\rb")[0].len)
```

```output
3 false
3 true
0 false
4 false
1 0 3
```

**What splitting hands back are views.** A piece shares the bytes of the string it came from and
costs a retain, so `split` allocates the *vector* and not the text. The older sysl copied every
piece, for want of an O(1) substring to hand out — this is where the representation pays off most
visibly.

Two edges are deliberate and share a reason: an empty separator yields the whole string as one piece,
and an empty pattern in `replace_all` matches nowhere. The byte-level reading of either would cut
multi-byte characters apart, and the character-level reading is what `s.chars` already is.

### The split is enforced, not documented

A module that has given up its allocator can search and trim all it likes:

```sysl
@no_alloc

import sysl.text.Search

var line = "  key = value  "

println(line.trim())
println(line.index_of("=").unwrap(), line.trim().starts_with("key"))
println(line.trim_matches(" ").len)
```

```output
key = value
6 true
11
```

…and reaching into the other file is refused at compile time, naming the allocating call it found:

```sysl
@no_alloc

import sysl.text.join

var words = ["a", "b"]

println(join(words, "-"))
```

```error
this reaches 'sysl.text.join', which makes heap storage through 'sysl.buf.Buf.grow.byte', and this module declared '@no_alloc'
```

That diagnostic names `join`, the call the program wrote, and `sysl.buf`, three calls down, as the
reason, because [`alloc` is checked on what a module *calls*](/reference/modules/) rather than on
which modules it depends on — the standard library is exactly why. The reason is `grow` rather than
`extend` for the same reason `push` is never the one: the
allocating path — the allocation, the copy, and the release of what it replaced — is shared, out of
line, behind `Buf`'s own `grow`, and that is the call `alloc` actually reaches. Inferring it per
module would put the whole of `sysl.text` on one side of a line that runs through the middle of it.

## Comparing without regard to case: the `_fold` family

`eq_fold`, `starts_with_fold`, `ends_with_fold` and `contains_fold` are what a caller comparing a
header name, a filename, a scheme or a keyword actually wants.

**`to_lower(a) == to_lower(b)` is the obvious spelling and it is wrong.** Simple case mapping is one
character in and one out; case *folding* is not, and folding is the operation Unicode defines for
exactly this question.

```sysl
import sysl.text.{contains_fold, eq_fold, starts_with_fold, to_lower}

println(eq_fold("STRASSE", "stra\u{df}e"))
println(to_lower("STRASSE") == to_lower("stra\u{df}e"))
println(eq_fold("\u{fb01}le", "file"))
println(starts_with_fold("STRASSENBAHN", "stra\u{df}e"), contains_fold("eine STRASSE", "gasse"))
```

```output
true
false
true
true false
```

`"STRASSE"` and `"straße"` are the same word. Lowercased they are `"strasse"` and `"straße"`, which
differ; folded, both are `"strasse"`. The ligature `"ﬁ"` and the letters `"fi"` go the same way.

**Both sides are folded rather than either alone**, which is what makes it right at a boundary:
folding can change a string's length, so a prefix folded against an unfolded haystack would be
looking for bytes that are not there.

**Each call folds both sides, so each allocates two strings.** A caller comparing one needle against
many haystacks folds the needle once with [`sysl.unicode.fold`](/library/unicode/) and compares
against `fold(h)` itself. That is why these are free functions rather than an operator: `==` on two
strings is a byte comparison and stays one.

**There is no locale.** The one common casualty is Turkish, where a dotless `ı` and an `i` are
different letters and this reports them as the same; a program that has to make that distinction has
a notion of locale this library does not.

## Gathering text: `StrBuilder`

`a + b` allocates a fresh buffer every time, so gathering *n* pieces that way copies everything it
has so far on every step. A builder keeps one growable buffer and pays for each piece once.

```sysl
import sysl.text.str_builder

var b = str_builder()

b.push("n=")
b.push_int(42)
b.push(" ok=")
b.push_bool(true)
b.push(" x=")
b.push_real(1.5)
b.push_char('!')

println(b.len)
println(b.finish())
```

```output
19
n=42 ok=true x=1.5!
```

**Every way in carries the guarantee.** `push` takes a `string`, `push_char` takes a `char`, and the
four renderers take a number or a `bool` — UTF-8 is closed under appending any of them, so `finish`
hands back a plain `string` rather than something a caller has to validate.

**That is why a builder is not a [`Writer`](/library/core/).** A public `write` taking a `[]u8` would
be `from_utf8_unchecked` with a longer name and none of its greppability. The two shapes look
interchangeable and are not: a `Writer` is a sink for bytes and a builder is a producer of text.

**For the same reason the buffer behind a builder is not reachable from outside `sysl.text`.** Its
`bytes` field is private to the module, as the `Vec` inside Rust's `String` is, because a byte pushed
into it from outside could make `finish` hand back an invalid `string`. What a program may do is read:
`as_bytes` is a read-only view of what has been gathered so far, as `String::as_bytes` is.

```sysl
import sysl.text.str_builder

var b = str_builder()

b.push_char('é')
println(b.as_bytes.len, b.as_bytes[0])
b.bytes.push(255)
```

```error
field 'bytes' of 'StrBuilder' is private to module 'sysl.text'
```

**`push_int`, `push_uint`, `push_real` and `push_bool` exist so that gathering a number costs no
allocation.** The spelling without them is `push(n.to_string())`, which builds a whole reference-counted
`string` — a heap object with a refcount and a deallocation hook — copies its bytes out, and drops
it, for a value whose text is a couple of dozen bytes and is wanted only inside this buffer. A stack
array and the library's own digit loop — `digits_long` for an integer, the shortest-digits renderer
for a float — is the same rendering with none of that.

They agree with `to_string` to the byte, and that is the property that makes the cheap path a
*substitute* rather than a second rendering: a program that builds half a line with a builder and
half with an interpolation must not be able to tell which half a number came through. `push_real`
writes what `to_string` writes for the same reason.

They take `long` and `ulong` rather than one member per width — the bargain `display_int` and
`display_uint` make. [Overloading](/reference/declarations/) would give a set of members one *name*; it would not
give them one *body*, which is what the widening buys. A narrower integer reaches them as it stands,
since every `int` is a `long` ([implicit conversions](/reference/expressions/#which-conversions-are-implicit));
one that is not — a `ulong` at `push_int` — is refused rather than reinterpreted:

```sysl
import sysl.text.str_builder

var b = str_builder()
var k = 42
var big: ulong = 7

b.push_int(k)
b.push_int(big)
```

```error
'n' of 'sysl.text.StrBuilder.push_int' is long, but ulong was given
```

So an unsigned value goes to `push_uint`, and one that is no integer at all is described by
`push(x.to_string())`, which still works, still costs the allocation, and still saves the quadratic copying
that made a builder worth having.

`str_builder_with_capacity(n)` starts one with room, skipping the reallocate-and-copy at each
doubling on the way up to `n`. It is a guess and nothing depends on it: too small and the buffer
grows the way it always does, too large and the slack goes with the rest. `join` uses it, because
`join` can compute the answer's length before it starts.

**`finish` copies rather than lending**, so a builder may go on being appended to and the string
already taken out of it does not change. And `len` is a property rather than a method, which the
compiler will point out:

```sysl
import sysl.text.str_builder

var b = str_builder()

b.push("hello")

println(b.len())
```

```error
'len' is a property of 'StrBuilder': write 'b.len'
```

**A builder renders as the text it holds.** `b.to_string()`, an interpolation and `println(b)` all show
the text gathered so far and leave the builder as it was, so it may go on being appended to; `finish`
is the spelling that takes the text out as a `string` of its own.

```sysl
import sysl.text.str_builder

var b = str_builder()

b.push("hello")
println(b)

b.push(", world")
println(s"[$b]", b.to_string() == b.finish())
```

```output
hello
[hello, world] true
```

### When the heap may refuse

Every way into a builder that may grow it traps when the heap answers null, as every allocation does
([memory § An allocation that may fail](/reference/memory/#an-allocation-that-may-fail)). Each has one
twin answering `Result[_, AllocError]` instead, and a refused twin gathers nothing: `try_push`,
`try_push_char`, `try_push_int`, `try_push_uint`, `try_push_real`, `try_push_bool`, `try_finish`, and
the constructors `try_str_builder`, `try_str_builder_with_capacity` and `try_cstring`.

```sysl
import sysl.text.try_str_builder

var b = try_str_builder().unwrap()

println(b.try_push("n=").is_ok(), b.try_push_int(42).is_ok(), b.len)
println(b.try_finish().unwrap())
```

```output
true true 4
n=42
```

`try_finish` copies the bytes once into storage of their own and lays the string over it, so the
string owns its bytes as `finish`'s does. `+`, interpolation and `to_string` have no twins: they are
operators and forms with no `Result` to answer in, and a builder is the fallible way to make a string.

## Reading a value back: the parsers

`ParseError` has `==`, variant by variant and payload by payload.

```sysl
enum ParseError
    Empty
    BadDigit(at: usize)
    Overflow
    BadBase(base: int)

parse_bool(s: string) -> Result[bool, ParseError]
parse_int(s: string) -> Result[int, ParseError]
parse_long(s: string) -> Result[long, ParseError]
parse_uint(s: string) -> Result[uint, ParseError]
parse_ulong(s: string) -> Result[ulong, ParseError]
parse_real(s: string) -> Result[real, ParseError]
parse_f32(s: string) -> Result[f32, ParseError]
parse_f16(s: string) -> Result[f16, ParseError]

parse_int_base(s: string, base: int) -> Result[int, ParseError]
parse_long_base(s: string, base: int) -> Result[long, ParseError]
parse_ulong_base(s: string, base: int) -> Result[ulong, ParseError]

parse_bool(b: []const u8) -> Result[bool, ParseError]
parse_int(b: []const u8) -> Result[int, ParseError]
parse_long(b: []const u8) -> Result[long, ParseError]
parse_uint(b: []const u8) -> Result[uint, ParseError]
parse_ulong(b: []const u8) -> Result[ulong, ParseError]
parse_real(b: []const u8) -> Result[real, ParseError]
parse_f32(b: []const u8) -> Result[f32, ParseError]
parse_f16(b: []const u8) -> Result[f16, ParseError]

parse_int_base(b: []const u8, base: int) -> Result[int, ParseError]
parse_long_base(b: []const u8, base: int) -> Result[long, ParseError]
parse_ulong_base(b: []const u8, base: int) -> Result[ulong, ParseError]
```

`x.to_string()` renders and nothing read back, which is a gap a program feels immediately — an argument, a
configuration field and a number in a file are all text. The digits are easy; the library exists for
the edges.

```sysl
import sysl.text.{parse_int, parse_int_base, parse_long, parse_ulong, parse_bool, parse_real}

println(parse_int("42").unwrap(), parse_int("-42").unwrap())
println(parse_int_base("ff", 16).unwrap())
println(parse_long("-9223372036854775808").unwrap())
println(parse_ulong("18446744073709551615").unwrap())
println(parse_bool("true").unwrap(), parse_real("1.5").unwrap())
```

```output
42 -42
255
-9223372036854775808
18446744073709551615
true 1.5
```

**`long`'s most negative value comes back with no special case, and that is the whole trick.** The
signed range is asymmetric — the magnitude of `MIN` is one larger than the largest positive value —
so a parser that builds a magnitude and negates at the end cannot represent it at any point. These
accumulate on the **negative** side, which covers the entire range with one path and leaves only a
*positive* result of `MIN`'s magnitude to refuse, just before the final negation.

**The overflow test happens before the arithmetic that would overflow**, because integer arithmetic
[wraps rather than trapping](/reference/types/): a product that has already wrapped is not a number a
later comparison can learn anything from.

**The unsigned range is not the signed one with the sign removed.** `"ffffffffffffffff"` is an
ordinary 64-bit mask that overflows every signed parse there is, so a systems language needs the
unsigned direction to read back what its own literals are written in. No sign is accepted there, not
even `+`: a leading `-` on an unsigned value is a question with no good answer.

### Refusing, and saying why

`ParseError`'s four cases are separated by what a caller would *do* about them rather than by
taxonomy — an empty field is often a default, a bad digit is a message to a user, an overflow is a
wider type or a refusal, and a bad base is the program's own mistake rather than the input's. Each
renders through `Display`, so a refusal can be printed without being matched on:

```sysl
import sysl.text.{parse_int, parse_int_base, parse_long, parse_bool, parse_real}

println(parse_int("").unwrap_err())
println(parse_int("12abc").unwrap_err())
println(parse_int("2147483648").unwrap_err(), parse_long("2147483648").unwrap())
println(parse_int_base("10", 99).unwrap_err())
println(parse_bool("True").unwrap_err())
println(parse_real("1.5x").unwrap_err())
```

```output
no digits to read
not a digit at byte 2
value too large for its type 2147483648
99 is not a base between 2 and 36
not a digit at byte 0
not a digit at byte 3
```

Four things are visible there.

**`BadDigit` carries the offset**, for the reason `Utf8Error` does: a message naming *where* is worth
writing and cannot be reconstructed afterwards. `"12abc"` fails at byte 2.

**Trailing garbage is refused.** `"12abc"` is not `12`, and `"1.5x"` is not `1.5` — which for the
float means checking where the longest number ends, since a reader that stops where it likes and
reports success is C's `strtod`, not a parser.

**`Overflow` is relative to the type asked for.** `2147483648` is a perfectly good `long` and is not
an `int`, so `parse_int` refuses the same text `parse_long` accepts. What the caller asked for is an
`int`, and there is no honest `int` to hand back.

**`parse_bool` accepts exactly the two spellings `str` produces.** `"True"`, `"yes"` and `"1"` are
each somebody's convention and none is this library's; a program wanting one writes three lines that
read as the policy they are.

### Reading a float, exactly

`parse_real` returns **the `real` nearest the decimal, half way to the even one, however many digits
it has** — and `parse_f32` the nearest `f32`, rounded once rather than through a `real`, which could
leave a value lying near half way between two `f32`s on the wrong side; `parse_f16` the same for an
`f16`. All are written in sysl, with integer arithmetic only, so they allocate nothing, copy nothing
and need no C library.

```sysl
import sysl.text.{parse_f16, parse_f32, parse_real}

println(parse_real("0.1").unwrap() + parse_real("0.2").unwrap())
println(parse_real("2.2250738585072011e-308").unwrap().bits() == 0x000fffffffffffff)
println(parse_real("1e400").unwrap(), parse_real("-1e-400").unwrap())
println(parse_f32("1.00000005960464477550").unwrap().bits() == 0x3f800001)
println(parse_f16("1.00048828125000000000000000000000000000001").unwrap().bits() == 0x3c01)
```

```output
0.30000000000000004
true
inf -0
true
true
```

Nearly every number is one multiplication: its first nineteen digits fit a `u64`, and the
Eisel-Lemire algorithm multiplies them by a 128-bit power of five from a table and reads the float's
bits off the top of the product, which for an exact nineteen digits is always the correctly rounded
answer. A longer number is bracketed by its first nineteen digits and those plus one; where the two
round alike so does everything between them, and where they do not — the value then lies within a
hair of the point half way between two floats — the whole decimal is compared against that point
exactly, with big integers. The last line above is that case: one more nine would have rounded the
other way, and rounding through a `real` first would have too.

**What it reads is what `strtod` reads**: leading white space, a sign, then a decimal (`12`, `1.5`,
`.5`, `1.`, with an exponent `e-7`), a hexadecimal float (`0x1.8p3`), `inf` or `infinity`, or `nan`
with an optional `(payload)`, any letter in any case. A value past the largest finite one is an
infinity and one below half the smallest is a zero, each of the sign written, as `strtod` makes them.

**`real_prefix` and `f32_prefix` are `strtod` and `strtof` themselves** — the value of the longest
prefix that reads as a float and how many bytes it took, zero where none does — for a reader that
has more than a number in front of it, and for a C library written in sysl. `f16_prefix` and
`f128_prefix` read the same text at their own widths:

```sysl
import sysl.text.real_prefix

val got = real_prefix("  -1.5e3xyz".bytes)

println(got.0, got.1)
println(real_prefix("1e+".bytes).1, real_prefix("0x1p-2".bytes).0, real_prefix("x".bytes).1)
```

```output
-1500 8
1 0.25 0
```

### Each of them reads a byte slice too

What a parser holds is bytes and a span, so every one of the family above is declared a second time
over a `[]const u8`. That form is where the work is and the `string` form is one line over it: going
the other way cost a `string` built out of the slice, and for a float the terminated copy on top of
that, neither of which the digits needed. The digits are ASCII, so nothing is lost by reading them
where they already are.

```sysl
import sysl.text.{parse_int, parse_int_base, parse_real}

val line = "port=8080 mask=0xff scale=1.5".bytes

println(parse_int(line[5..<9]).unwrap())
println(parse_int_base(line[17..<19], 16).unwrap())
println(parse_real(line[26..<29]).unwrap())
```

```output
8080
255
1.5
```

A slice that is not a number is refused by exactly the same road, since the checking lives in the
slice form rather than in the wrapper.

### A parse in a `Result` is not the value

```sysl
import sysl.text.parse_int

println(parse_int("41") + 1)
```

```error
'+' needs matching types, got Result[int, ParseError] and int
```

That is the type doing its job. The usual shape is to let `?` carry the refusal outward:

```sysl
import sysl.text.{split, parse_int, ParseError, Search}

read_port(line: string) -> Result[int, ParseError]
    var parts = split(line, "=")
    var n = parse_int(parts[parts.len - 1].trim())?

    Ok(n)

println(read_port("port = 8080").unwrap())
println(read_port("port = eighty").unwrap_err())
```

```output
8080
not a digit at byte 0
```

## The C boundary

A `string` carries a length and has no terminator, so passing one to C is an explicit, allocating
conversion — and `CString` owns the copy, because a language with no manual free has to say who frees
it:

```sysl
import sysl.text.{cstring, from_cstring}

extern strlen(p: *u8) -> usize

var cs = cstring("hé")

println(cs.len, strlen(cs.ptr))

from_cstring(cs.ptr) match
    Ok(t) -> println("back", t, t.len)
    Err(e) -> println("refused", e.offset)
```

```output
3 3
back hé 3
```

`cs.ptr` is the `*u8` an `extern` taking a `char *` is given, and `cs.len` is the byte length **not**
counting the terminator, so that it agrees with the `s.len` it came from. The pointer carries an
ordinary `*T`'s rule: it is valid while the `CString` is held.

**The hazard the explicitness exists for survives, and it is worth stating as an equation:**

```sysl
import sysl.text.cstring

extern strlen(p: *u8) -> usize

var cs = cstring("a\0b")

println(cs.len, strlen(cs.ptr))
```

```output
3 1
```

Both numbers are right. sysl counts three bytes because carrying a length is the whole point; C stops
at the interior NUL. Neither can be made to be the other, which is exactly why a conversion is
written rather than inferred.

`from_cstring` is the other direction — a `string` copied out of the NUL-terminated bytes a C
function handed back, which every binding needs the moment a C library reports anything in words. The
copy is not optional: the bytes belong to C, a static buffer it may reuse on the next call or storage
the caller is about to free, and a `string` outlives the call that produced it. But it is **one**
copy, and it is `from_utf8`'s — slicing the `*u8` names the bytes where C left them without taking
any hold on them, and validation is what turns that borrowed run into a `string` owning its own.

It is fallible for the same reason `from_utf8` is: nothing about a `char *` promises well-formed
UTF-8, and a C library reporting in a non-UTF-8 locale is the ordinary case rather than a corrupt one.

It takes a **`*const u8`**, because it only reads. A C function's `const char *` result — which is
what [`sysl import-c`](/getting-started/cli/#import-c) writes as `*const u8` — goes straight in, and a
`*u8` such as `cs.ptr` converts to it:

```sysl
import sysl.text.from_cstring

extern strchr(s: *const u8, c: i32) -> *const u8

println(from_cstring(strchr(c"key=value", 61)).unwrap())
```

```output
=value
```

For a **literal**, none of this is needed — `c"…"` is a plain `*u8` pointing at read-only data, with
no allocation and no copy. That form is on [foreign functions](/reference/ffi/).

## How wide is it on screen: `columns`

`s.len` is bytes and a `Chars` walk counts scalar values. **Neither is what a terminal draws**, and a
program laying anything out in columns — a table, a progress bar, anything with a border on the
right — is asking a third question:

```sysl
import sysl.text.{columns, char_columns}

println(columns("café".bytes))
println(char_columns('日'))
println(columns("日本".bytes))
```

```output
4
2
4
```

- **`char_columns(c: char) -> usize`** — **two** for the East Asian wide and fullwidth forms, **none**
  for a combining mark, a format character or a conjoining Hangul vowel or final consonant
  (U+1160..U+11FF, U+D7B0..U+D7FB, which join the syllable before them, so a decomposed syllable
  measures 2), one for everything else. A control character answers zero, which is the honest answer
  to a question it does not really have: a terminal does not draw `\n` in a column, it acts on it.
- **`columns(text: []const u8) -> usize`** — the sum over a run of UTF-8. It takes bytes rather than a
  `string` so that text being assembled can be measured without being copied into one first;
  `s.bytes` is what a caller holding a `string` passes.

**This is data rather than algorithm**, which is the whole reason it belongs to the library. The rule
is two lines long; what makes it right is 502 ranges out of the Unicode Character Database, and no
program should be carrying its own copy of those.

**A format specifier cannot answer this and is not meant to.** `f"${s}%-10s"` counts *bytes*, exactly
as C's `%-10s` does, so `café` padded to ten is short by one column and `naïveté` by two — and the
error differs between two cells of the same column, which is the worst way to be wrong. The
specifier keeps its equivalence with `snprintf`; layout asks here instead, by name. Only the caller
knows where the next border falls, so what the library owes it is a *number*, not a padded field.

**A `no alloc` module may use all of it.** The tables are static, the search allocates nothing, and a
program that calls neither function links neither table.

### Emoji need a fourth answer, and it is `grapheme_columns`

`columns` sums what each code point is worth, which is right for text and for a combining accent — a
mark measures zero, so `e` and an acute come to one either way. It is wrong for a sequence a terminal
draws as **one glyph**: a family emoji joined with zero-width joiners is four emoji at two columns
each, and it occupies two.

```sysl
import sysl.text.{columns, grapheme_columns}

val family = "\u{1f468}\u{200d}\u{1f469}\u{200d}\u{1f467}\u{200d}\u{1f466}"

println(columns(family.bytes), grapheme_columns(family.bytes))
println(grapheme_columns("\u{1f44d}\u{1f3fd}".bytes), grapheme_columns("\u{2764}\u{fe0f}".bytes))
```

```output
8 2
2 2
```

`grapheme_columns` walks [grapheme clusters](/library/unicode/) and `cluster_columns` measures one.
A cluster is as wide as the character it starts with — everything after the first is there to modify
it — raised to two where the cluster carries `U+FE0F`, the variation selector that asks for emoji
presentation, or begins with a regional indicator, which is a letter never drawn alone.

**`columns` is the one to reach for by default and this is the one for text that might hold emoji**,
and the reason is a cost rather than a preference. Segmenting into clusters needs the whole Unicode
Character Database — about 330 KB of tables — where `columns` needs 502 ranges and nothing else.
`columns` is what lays out a diagnostic's caret and a table of numbers, on a board as much as on a
workstation; a program measuring user-supplied text with emoji in it has asked for the database and
gets it.

## Reaching the module

Everything above the free surface needs an `import`. A trait's members do not: `Search` is
implemented for `string`, so a string has its `trim` in a file that never names the trait
([Reaching a member through its trait](/reference/traits/#reaching-a-member-through-its-trait)):

```sysl
import sysl.text.split

println(split("a b", " ").len)
println("  x  ".trim())
```

```output
2
x
```

`import sysl.text.Search` is still what a generic body bounded by it, or a file settling a name two
traits share, writes. The [import forms](/reference/modules/) are the same ones every module uses.

One conversion is easy to write backwards, since text and bytes are so nearly the same thing here:

```sysl
import sysl.text.from_utf8

println(from_utf8("hi").unwrap())
```

```error
'b' of 'sysl.text.from_utf8' is []const u8, but string was given
```

`from_utf8` goes **bytes to text**. The other direction is `s.bytes`, is free, and needs no function
at all — a `string` is already a validated `[]u8`, so there is nothing to check on the way out.
(Note that the compiler renders `u8` as `byte` in diagnostics.)

---

Next: [`sysl.regex`](/library/regex/) — a pattern over that same text, matched without backtracking.
