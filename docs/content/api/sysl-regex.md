---
title: sysl.regex
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.regex
summary: "Matching text against a pattern: compile one, then find, replace or split with it."
---

Compiling is separated from matching because it is the expensive half and a pattern is
usually used more than once. Every span a match reports is a **byte offset into the input**
and is always on a character boundary, so `s[a..<b]` takes one without a boundary check
failing; a group that took no part in the match has no span rather than an empty one.

This module is the surface. `parse`, `compile` and `vm` beside it are the engine.

## Index

[`max_program`](#max_program) [`char_class`](#char_class) [`compile`](#compile) [`compile_pattern`](#compile_pattern) [`describe`](#describe) [`dump`](#dump) [`exec`](#exec) [`exec_from`](#exec_from) [`named_class`](#named_class) [`parse`](#parse) [`parse_counted`](#parse_counted) [`regex`](#regex) [`show`](#show) [`CharClass`](#charclass) [`CharRange`](#charrange) [`Inst`](#inst) [`Match`](#match) [`NamedClass`](#namedclass) [`Node`](#node) [`Program`](#program) [`Regex`](#regex-1) [`RegexError`](#regexerror) [Display for Match](#display-for-match) [Display for Program](#display-for-program) [Display for Regex](#display-for-regex) [Display for RegexError](#display-for-regexerror)

## Constants

### `max_program`

```sysl
const max_program: u32 = 100000
```

## Functions

### `char_class`

```sysl
char_class() -> CharClass
```

An empty, non-negated class, which admits nothing until ranges or names are added.

### `compile`

```sysl
compile(root: &Node, groups: int) -> Result[Program, RegexError]
```

Compiles a parsed tree into a `Program`, wrapping the whole in group 0's pair of `Save`s. Answers `Err(PatternTooLarge)` when the program would pass `max_program` instructions.

### `compile_pattern`

```sysl
compile_pattern(pattern: string) -> Result[Program, RegexError]
```

Parses and compiles `pattern` in one step, answering the first `RegexError` from either.

### `describe`

```sysl
describe(e: RegexError) -> string
```

A sentence for the refusal, including the offset in the pattern; it is what `Display` prints.

### `dump`

```sysl
dump(p: Program) -> string
```

The listing of a program, one instruction per line, each with its program counter and a colon. For checking what a pattern became.

### `exec`

```sysl
exec(prog: Program, input: string) -> Option[[]int]
```

Runs `prog` over `input` and answers the leftmost-longest match as capture slots (start and end byte offsets per group, negative for a group that took no part), or `None`. Subexpressions follow the greedy path, not POSIX's per-group rule.

### `exec_from`

```sysl
exec_from(prog: Program, input: string, from: usize) -> Option[[]int]
```

`exec` starting the search at byte `from`. It is a starting position, not a smaller input: `^` still means the start of the whole text and `$` its end.

### `named_class`

```sysl
named_class(name: string) -> Option[NamedClass]
```

The class a `[:name:]` spells, or `None` for a name that is not one of the twelve.

### `parse`

```sysl
parse(pattern: string) -> Result[&Node, RegexError]
```

Parses a whole pattern into its tree, or answers the `RegexError` with the offset in the pattern where it went wrong. A `)` with no open group is `UnmatchedParen`.

### `parse_counted`

```sysl
parse_counted(pattern: string) -> Result[(&Node, int), RegexError]
```

`parse` that also answers how many capture groups the pattern has, counted by the parser.

### `regex`

```sysl
regex(pattern: string) -> Result[Regex, RegexError]
```

Compiles `pattern`, answering the `RegexError` that says what is wrong with it (and where) if it is refused. Compile once and reuse the `Regex`: compiling is the expensive half.

### `show`

```sysl
show(n: &Node) -> string
```

A node as a parenthesised term such as `seq(lit(a), star(any))`, for seeing what a pattern parsed to; it is deliberately not the pattern text.

## Types

### `CharClass`

```sysl
struct CharClass
    ranges: &Buf[CharRange]
    names: &Buf[NamedClass]
    negated: bool
```

| Member | Signature | Description |
|---|---|---|
| `admits` | `admits(self, c: char) -> bool` |  |

### `CharRange`

```sysl
struct CharRange
    lo: u32
    hi: u32
```

An inclusive range of code points, `lo` through `hi`.

### `Inst`

```sysl
enum Inst
    MatchChar(ch: char)
    MatchAny
    MatchSet(of: CharClass)
    Accept
    Jump(to: usize)
    Split(first: usize, second: usize)
    Save(slot: usize)
    AssertStart
    AssertEnd
```

One instruction of a compiled `Program`: a character, any-character or class test, a jump or split, a capture-slot save, a start or end anchor assertion, or accept.

### `Match`

```sysl
struct Match
    src: string
    slots: []int
```

A match: byte-offset spans into the input, with the text carried alongside. Group 0 is the whole match; a group that took no part in it has no span (`span` and `group` answer `None`).

| Member | Signature | Description |
|---|---|---|
| `group_count` | `group_count(self) -> usize` |  |
| `span` | `span(self, i: usize) -> Option[(usize, usize)]` |  |
| `group` | `group(self, i: usize) -> Option[string]` |  |
| `text` | `text(self) -> string` |  |
| `start` | `start(self) -> usize` |  |
| `end` | `end(self) -> usize` |  |

### `NamedClass`

```sysl
enum NamedClass
    Alpha
    Digit
    Alnum
    Upper
    Lower
    Space
    Blank
    Print
    Graph
    Cntrl
    Punct
    XDigit
```

The twelve POSIX classes of a bracket expression (`[[:alpha:]]` and its siblings), each ASCII-only: a character above 127 is in none of them.

### `Node`

```sysl
enum Node
    Empty
    Lit(ch: char)
    AnyChar
    AtStart
    AtEnd
    InSet(of: CharClass)
    Seq(left: &Node, right: &Node)
    Alt(left: &Node, right: &Node)
    Star(inner: &Node)
    Plus(inner: &Node)
    Quest(inner: &Node)
    Group(inner: &Node, index: int)
```

A parsed pattern: `Empty`, a literal, any character, the two anchors, a class, a sequence, an alternation, `*`, `+`, `?`, or a numbered capture group.

### `Program`

```sysl
struct Program
    code: &Buf[Inst]
    groups: int
    over: bool
```

A compiled pattern: its instruction list and the number of capture groups the pattern has (not counting group 0).

| Member | Signature | Description |
|---|---|---|
| `len` | `len(self) -> usize` |  |
| `at` | `at(self, pc: usize) -> Inst` |  |
| `slots` | `slots(self) -> usize` |  |
| `emit` | `emit(*self, i: Inst) -> usize` |  |
| `patch` | `patch(*self, pc: usize, i: Inst)` |  |

### `Regex`

```sysl
struct Regex
    pattern: string
    prog: Program
    private fwd: &Dfa
    private rev: &Dfa
```

A compiled pattern, used as many times as you like. Its two lazy-DFA caches are shared by every copy, so a state one search builds serves the next.

| Member | Signature | Description |
|---|---|---|
| `group_count` | `group_count(self) -> int` |  |
| `find` | `find(self, s: string) -> Option[Match]` |  |
| `find_at` | `find_at(self, s: string, from: usize) -> Option[Match]` |  |
| `is_match` | `is_match(self, s: string) -> bool` |  |
| `find_all` | `find_all(self, s: string) -> &Buf[Match]` |  |
| `replace_all` | `replace_all(self, s: string, with: string) -> string` |  |
| `split` | `split(self, s: string) -> &Buf[string]` |  |

### `RegexError`

```sysl
enum RegexError
    TrailingBackslash(at: usize)
    UnterminatedClass(at: usize)
    UnterminatedClassName(at: usize)
    UnknownClassName(at: usize, name: string)
    UnterminatedGroup(at: usize)
    UnmatchedParen(at: usize)
    UnterminatedInterval(at: usize)
    MissingIntervalCount(at: usize)
    BackwardsInterval(at: usize)
    BackwardsRange(at: usize)
    NothingToRepeat(at: usize)
    PatternTooLarge
```

Why a pattern was refused. Every case but `PatternTooLarge` carries the offset in the pattern where the trouble is.

## Implementations

### Display for Match

```sysl
impl Display for Match
```

### Display for Program

```sysl
impl Display for Program
```

### Display for Regex

```sysl
impl Display for Regex
```

### Display for RegexError

```sysl
impl Display for RegexError
```
