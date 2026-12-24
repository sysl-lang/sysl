---
title: sysl.cmp
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.cmp
summary: "The wrapper orders: `Rev`, which turns an order round, and `Total`, which gives a float the total order IEEE 754 defines."
requires: "no alloc"
---

The three-way answer they and every `Ord` give, `Order`, is the
standard module's own, beside `Ord`, and needs no import.

**An order belongs to a type, so a different order is a different type.** A heap, a sort or a
search asks its element's `Ord` and nothing else, and a caller who wants another order wraps the
element: `Heap[Rev[int]]` is the max-heap, and `[]Total[real]` sorts with every NaN placed. A
comparator closure is the other way to say it, and every `_by` algorithm takes one; a wrapper is
for where a closure cannot go -- the element type of a container.

## Index

[`Rev`](#rev) [`Total`](#total) [Display for Rev\[T\]](#display-for-revt) [Display for Total\[F\]](#display-for-totalf) [Eq for Rev\[T\]](#eq-for-revt) [Eq for Total\[F\]](#eq-for-totalf) [Hash for Rev\[T\]](#hash-for-revt) [Hash for Total\[F\]](#hash-for-totalf) [Ord for Rev\[T\]](#ord-for-revt) [Ord for Total\[F\]](#ord-for-totalf)

## Types

### `Rev`

```sysl
struct Rev[T]
    v: T
```

`T`'s order turned round: `Rev(a) < Rev(b)` exactly when `b < a`. A `Heap[Rev[T]]` pops the
largest first, and `sort` over `[]Rev[T]` sorts descending.

Equality, hashing and printing are `v`'s, untouched, so a `Rev` keys a map as its value would.
`Rev[Rev[T]]` is `T`'s own order again.

### `Total`

```sysl
struct Total[F: Float]
    v: F
```

A float under the IEEE 754 **totalOrder** predicate, which makes it `Ord`.

`<` on a float is a partial order -- a NaN is unordered with everything, itself included -- so a
float is never `Ord`, and a sort, a heap or a search over one is not promised anything. `Total`
orders every encoding: `-NaN < -inf < … < -0.0 < +0.0 < … < +inf < +NaN`, with NaNs of one sign
ordered by payload. It is `Float.total_lt`, made the type's order.

**Equality is the order's**, and so is the hash: two `Total`s are equal exactly when their
encodings are, so `Total(-0.0) != Total(0.0)` while a NaN equals itself. That is what lets one key
a map or a set where the float itself cannot.

## Implementations

### Display for Rev\[T\]

```sysl
impl[T: Display] Display for Rev[T]
```

### Display for Total\[F\]

```sysl
impl[F: Float] Display for Total[F]
```

### Eq for Rev\[T\]

```sysl
impl[T: Eq] Eq for Rev[T]
```

### Eq for Total\[F\]

```sysl
impl[F: Float + FloatBits[Word: Eq]] Eq for Total[F]
```

### Hash for Rev\[T\]

```sysl
impl[T: Hash] Hash for Rev[T]
```

### Hash for Total\[F\]

```sysl
impl[F: Float + FloatBits[Word: Hash]] Hash for Total[F]
```

### Ord for Rev\[T\]

```sysl
impl[T: Ord] Ord for Rev[T]
```

### Ord for Total\[F\]

```sysl
impl[F: Float] Ord for Total[F]
```
