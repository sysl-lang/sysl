---
title: sysl.softint.words
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.softint.words
requires: "no alloc"
---

## Index

[`udivmod_words`](#udivmod_words)

## Functions

### `udivmod_words`

```sysl
udivmod_words(u: *u32, v: *u32, words: usize)
```

Divides the `words`-word little-endian number at `u` by the one at `v`, both unsigned, leaving
the quotient in `u[0..<words]` and the remainder in `v[0..<words]`. `u` holds one word more than
the operands, which the division uses as room to shift the dividend into; `v` must not be zero. The
storage is the caller's: the routine allocates nothing and its frame is a few words whatever the
width.
