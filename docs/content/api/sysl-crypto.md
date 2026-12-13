---
title: sysl.crypto
layout: api-module
headingShift: 0
slugStyle: github
module: sysl.crypto
summary: "Cryptographic hashing: the SHA-2 family, SHA-1 and MD5, HMAC over any of them, and PBKDF2."
requires: "no alloc"
---

A digest is bytes rather than text, a hasher streams so a caller need not hold what it is hashing,
and nothing here allocates — which is what lets a board hash a firmware image with the heap given
up.

**What is broken is marked broken where it is declared.** MD5 and SHA-1 are here because a program
reading somebody else's format has no choice about which digest that format used, and each says in
its own header what it may and may not still be trusted for. `verify` is the constant-time
comparison, and a program checking a tag should reach for it rather than `==`.

## Index

[`sha256_init`](#sha256_init) [`sha224_init`](#sha224_init) [`hkdf1`](#hkdf1) [`hkdf1_expand`](#hkdf1_expand) [`hkdf224`](#hkdf224) [`hkdf224_expand`](#hkdf224_expand) [`hkdf256`](#hkdf256) [`hkdf256_expand`](#hkdf256_expand) [`hkdf384`](#hkdf384) [`hkdf384_expand`](#hkdf384_expand) [`hkdf512`](#hkdf512) [`hkdf512_expand`](#hkdf512_expand) [`hmac1`](#hmac1) [`hmac224`](#hmac224) [`hmac256`](#hmac256) [`hmac384`](#hmac384) [`hmac512`](#hmac512) [`hmacmd5`](#hmacmd5) [`md5`](#md5) [`new_md5`](#new_md5) [`new_sha1`](#new_sha1) [`new_sha224`](#new_sha224) [`new_sha256`](#new_sha256) [`new_sha384`](#new_sha384) [`new_sha512`](#new_sha512) [`pbkdf2_hmac1`](#pbkdf2_hmac1) [`pbkdf2_hmac224`](#pbkdf2_hmac224) [`pbkdf2_hmac256`](#pbkdf2_hmac256) [`pbkdf2_hmac384`](#pbkdf2_hmac384) [`pbkdf2_hmac512`](#pbkdf2_hmac512) [`sha1`](#sha1) [`sha224`](#sha224) [`sha256`](#sha256) [`sha256_compress`](#sha256_compress) [`sha384`](#sha384) [`sha512`](#sha512) [`verify`](#verify) [`Fault`](#fault) [`Md5`](#md5-1) [`Sha1`](#sha1-1) [`Sha224`](#sha224-1) [`Sha256`](#sha256-1) [`Sha384`](#sha384-1) [`Sha512`](#sha512-1) [Display for Fault](#display-for-fault) [Display for Md5](#display-for-md5) [Display for Sha1](#display-for-sha1) [Display for Sha224](#display-for-sha224) [Display for Sha256](#display-for-sha256) [Display for Sha384](#display-for-sha384) [Display for Sha512](#display-for-sha512) [Word for u32](#word-for-u32) [Word for u64](#word-for-u64)

## Values

### `sha256_init`

### `sha224_init`

```sysl
val sha256_init: [8]u32 = iv256
val sha224_init: [8]u32 = iv224
```

The state SHA-256 starts from (FIPS 180-4 § 5.3.3) and the state SHA-224 starts from (§ 5.3.2).

They are what `sha256_compress` is chained from: copy one into an eight-word state, compress each
padded block into it, and the words are the digest (SHA-224 keeps the first seven).

## Functions

### `hkdf1`

```sysl
hkdf1(salt: []const u8, ikm: []const u8, info: []const u8, out: []u8) -> Result[unit, Fault]
```

HKDF (RFC 5869) in one call: a secret is condensed with the salt and then spread into `out`.

**The secret must already be unguessable** -- a Diffie-Hellman result, a key from a hardware
source -- because nothing here raises the cost of guessing it. A password goes to `pbkdf2_hmac256`
instead.

**`info` is what keeps two keys derived from one secret apart**, and it is a label rather than a
secret: a protocol writes its own name and the key's purpose there, and a different `info` yields
an unrelated key. The salt may be empty, which is the standard's own default -- HMAC pads a short
key with zeroes, so an empty salt *is* the zero key the standard names.

At most 255 digests' worth of key can be asked for, which the standard's one-byte counter fixes.

**Extract on its own is `hmac256(salt, ikm)`** and needs nothing from this module: HKDF-Extract is
HMAC with the salt as the key, which is why only expansion has a name of its own below.

### `hkdf1_expand`

```sysl
hkdf1_expand(prk: []const u8, info: []const u8, out: []u8) -> Result[unit, Fault]
```

HKDF's expansion alone (RFC 5869 §2.3), over a pseudorandom key the caller already has.

**This is the half TLS 1.3 leans on**: `HKDF-Expand-Label` is this function with the label written
into `info` in the shape §7.1 gives, and `Derive-Secret` is one of those per traffic and exporter
secret in the schedule. Signal's chains are the same shape.

The key should be a digest's worth of unguessable bytes -- what `hmac256(salt, ikm)`, which is
HKDF-Extract, answers with. At most 255 digests' worth of key can be asked for.

### `hkdf224`

```sysl
hkdf224(salt: []const u8, ikm: []const u8, info: []const u8, out: []u8) -> Result[unit, Fault]
```

### `hkdf224_expand`

```sysl
hkdf224_expand(prk: []const u8, info: []const u8, out: []u8) -> Result[unit, Fault]
```

### `hkdf256`

```sysl
hkdf256(salt: []const u8, ikm: []const u8, info: []const u8, out: []u8) -> Result[unit, Fault]
```

### `hkdf256_expand`

```sysl
hkdf256_expand(prk: []const u8, info: []const u8, out: []u8) -> Result[unit, Fault]
```

### `hkdf384`

```sysl
hkdf384(salt: []const u8, ikm: []const u8, info: []const u8, out: []u8) -> Result[unit, Fault]
```

### `hkdf384_expand`

```sysl
hkdf384_expand(prk: []const u8, info: []const u8, out: []u8) -> Result[unit, Fault]
```

### `hkdf512`

```sysl
hkdf512(salt: []const u8, ikm: []const u8, info: []const u8, out: []u8) -> Result[unit, Fault]
```

### `hkdf512_expand`

```sysl
hkdf512_expand(prk: []const u8, info: []const u8, out: []u8) -> Result[unit, Fault]
```

### `hmac1`

```sysl
hmac1(key: []const u8, msg: []const u8) -> [20]u8
```

HMAC-SHA-1, answering a twenty-byte tag. A key longer than a block is replaced by its own
digest; a shorter one is padded with zeroes.

**This is a weaker warning than `sha1` carries, and deliberately so.** HMAC's security does not
rest on the hash being collision resistant, so HMAC-SHA-1 is not broken the way SHA-1 is -- which
is why RFC 6238 still specifies it as TOTP's default and why a great deal of deployed request
signing still uses it. It is here to talk to those. A protocol being written now wants `hmac256`.

### `hmac224`

```sysl
hmac224(key: []const u8, msg: []const u8) -> [28]u8
```

HMAC over each of the four SHA-2 digests, answering a tag the size of that digest.

A key longer than a block is replaced by its own digest; a shorter one is padded with zeroes.

### `hmac256`

```sysl
hmac256(key: []const u8, msg: []const u8) -> [32]u8
```

### `hmac384`

```sysl
hmac384(key: []const u8, msg: []const u8) -> [48]u8
```

### `hmac512`

```sysl
hmac512(key: []const u8, msg: []const u8) -> [64]u8
```

### `hmacmd5`

```sysl
hmacmd5(key: []const u8, msg: []const u8) -> [16]u8
```

HMAC-MD5, answering a sixteen-byte tag. A key longer than a block is replaced by its own digest;
a shorter one is padded with zeroes.

**The same weaker warning `hmac1` carries applies here, and for the same reason.** HMAC's security
does not rest on the hash being collision resistant, so HMAC-MD5 is not broken the way `md5` is --
RFC 6151 says as much, while advising against it for anything new. It is here for what already
asks: HTTP Digest with `qop`, CRAM-MD5, and RADIUS, none of which lets a client choose. A protocol
being written now wants `hmac256`.

### `md5`

```sysl
md5(data: []const u8) -> [16]u8
```

The digest of one slice of bytes, sixteen bytes long.

**MD5 is broken, and has been since 2004.** A collision is buildable, and a chosen-prefix
collision has been since 2007 -- a pair of colliding X.509 certificates was built to show it. So
this digest says nothing about a document nobody could have substituted: it must not carry a
signature, a certificate, a content address or a deduplication key. **`sha256` is what all of
those want.**

It is in this module for the protocols that name it and give a client no say. PostgreSQL's `md5`
authentication answers a salt with `md5(md5(password + user) + salt)`; HTTP Digest, a
`Content-MD5` header and an S3 `ETag` are the same shape. Where an attacker gains nothing from a
second document with the same digest, MD5 is adequate; everywhere else it is not, and there is no
third case.

### `new_md5`

```sysl
new_md5() -> Md5
```

A hasher ready for its first `update`.

**MD5 is broken.** Reach for `new_sha256` unless a wire protocol names this one; see `md5`.

### `new_sha1`

```sysl
new_sha1() -> Sha1
```

A hasher ready for its first `update`.

**SHA-1 is broken.** Reach for `new_sha256` unless a wire protocol names this one; see `sha1`.

### `new_sha224`

```sysl
new_sha224() -> Sha224
```

A hasher ready for its first `update`, for SHA-224.

### `new_sha256`

```sysl
new_sha256() -> Sha256
```

A hasher ready for its first `update`, for SHA-256.

### `new_sha384`

```sysl
new_sha384() -> Sha384
```

A hasher ready for its first `update`, for SHA-384.

### `new_sha512`

```sysl
new_sha512() -> Sha512
```

A hasher ready for its first `update`, for SHA-512.

### `pbkdf2_hmac1`

```sysl
pbkdf2_hmac1(password: []const u8, salt: []const u8, iterations: u32, out: []u8) -> Result[unit, Fault]
```

PBKDF2 over HMAC-SHA-1, writing as much key as `out` has room for.

**It is the one an existing protocol names**: WPA2 derives its pairwise master key this way, and
so does SCRAM-SHA-1 and a great deal of deployed password storage. A scheme being written now
wants `pbkdf2_hmac256`, and something built for the purpose -- Argon2, scrypt -- before either.

The iteration count is the caller's because the protocol says it: SCRAM carries the server's count
on the wire, and a client that used its own would derive a different key and be told its password
was wrong. It must be at least one.

### `pbkdf2_hmac224`

```sysl
pbkdf2_hmac224(password: []const u8, salt: []const u8, iterations: u32, out: []u8) -> Result[unit, Fault]
```

PBKDF2 over HMAC-SHA-2, writing as much key as `out` has room for.

**`pbkdf2_hmac256` is the one to reach for**, being what SCRAM-SHA-256 names -- so PostgreSQL,
MongoDB, Kafka and XMPP -- and what WebCrypto's `deriveBits` is usually asked for.

The iteration count is the caller's, is named by the protocol, and must be at least one. What it
buys is the cost of *guessing*, and nothing else: a password that could be guessed in a thousand
tries still can be, a hundred thousand times more slowly.

### `pbkdf2_hmac256`

```sysl
pbkdf2_hmac256(password: []const u8, salt: []const u8, iterations: u32, out: []u8) -> Result[unit, Fault]
```

### `pbkdf2_hmac384`

```sysl
pbkdf2_hmac384(password: []const u8, salt: []const u8, iterations: u32, out: []u8) -> Result[unit, Fault]
```

### `pbkdf2_hmac512`

```sysl
pbkdf2_hmac512(password: []const u8, salt: []const u8, iterations: u32, out: []u8) -> Result[unit, Fault]
```

### `sha1`

```sysl
sha1(data: []const u8) -> [20]u8
```

The digest of one slice of bytes, which is the whole of what most callers want.

**SHA-1 is broken, and has been publicly broken since 2017.** A collision is buildable, and since
2019 a chosen-prefix collision is, so this digest says nothing about a document nobody could have
substituted: it must not carry a signature, a certificate, a content address or a deduplication
key. **`sha256` is what all of those want.**

It is in this module for **RFC 6455's opening handshake**, which answers a client's key with
`base64(sha1(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"))` and names both the algorithm and the
constant in the standard, so there is no substitute. That use makes no security claim at all --
the handshake shows the far end read the request and authenticates nobody -- which is why an
algorithm this broken still serves it. Where a second preimage would buy an attacker nothing,
SHA-1 is adequate; everywhere else it is not, and there is no third case.

### `sha224`

```sysl
sha224(data: []const u8) -> [28]u8
```

The four digests, each answering the bytes it is defined to produce.

**A digest is bytes, not text.** The guide program this came from ended every one of these in
`hex_string(…)`, which is right for something whose job is to print test vectors and wrong for a
library twice over: it builds a string, so it allocates and the module could not be used where
there is no allocator — which the `@no_alloc` in this file's header is now the compiler holding
it to; and a caller who wants the digest *as a digest* — to compare it, to sign
it, to key an HMAC with it — would have to parse the text back. Rendering is one call away and
composes, `hex_string(sha256(data))`, which is why this module imports nothing to do it.

The length is in the type rather than in a field, so the array a caller receives is exactly the
digest and there is no partially-filled buffer to carry a length beside.

### `sha256`

```sysl
sha256(data: []const u8) -> [32]u8
```

### `sha256_compress`

```sysl
sha256_compress(state: *[8]u32, block: []const u8)
```

One 64-byte block of SHA-256 into `state`, in place, and nothing more.

This is the compression function alone, for a caller that owns the rest: it does no buffering, no
padding and no finalisation, so the caller pads the message (FIPS 180-4 § 5.1.1) and feeds the
blocks in order. The same function serves SHA-224, which differs only in its initial state and in
keeping seven of the eight result words. The words are big-endian numbers, as in the standard; the
block is read big-endian.

**Traps unless `block.len == 64`**: a short block is a caller's bug and a long one would silently
ignore its tail.

### `sha384`

```sysl
sha384(data: []const u8) -> [48]u8
```

### `sha512`

```sysl
sha512(data: []const u8) -> [64]u8
```

### `verify`

```sysl
verify(a: []const u8, b: []const u8) -> bool
```

Whether two byte strings are the same, without revealing where they first differ.

**Reach for this wherever one side is a secret a caller supplied** — a message authentication
code, a session token, a password digest. For two digests of public data `==` is fine and says so
more plainly.

The **length** is compared first and that comparison does branch, which costs nothing: how long a
SHA-256 tag is was never a secret. What must not leak is *where* two same-length tags diverge.

## WHAT IS PROMISED HERE, AND WHAT IS NOT

**Promised**: this reads every byte of both inputs and takes no branch on their contents. That is
a property of the code as written, and `CryptoVerifyCodegenTests` pins it against the compiler's
own output so that a change which introduced an early exit fails a test rather than shipping.

**Not promised**: that the machine executes it in constant time. sysl has no way to *state* that
requirement — there is no annotation for it and no check — so nothing here stops a future
optimizer, or a processor with a data-dependent instruction, from reintroducing a signal. The
emitted code was read at 0.0.79 on aarch64 and the loop is branchless with the verdict taken by a
conditional set; anyone wanting to confirm that again on another target can, with
`SYSL_RELEASE=1 sysl build` and a disassembler.

**Where a hardware-backed guarantee is the requirement** rather than a careful implementation, the
instruments are the processor's own — AArch64's `DIT`, x86's `DOITM` — and a vetted C
implementation such as Monocypher's `crypto_verify*`, which the org binds as a package.

## Types

### `Fault`

```sysl
enum Fault
    NotStarted
    DigestTooSmall
    NoIterations
    TooMuchOutput
```

| Member | Signature | Description |
|---|---|---|
| `describe` | `describe(self) -> string` |  |

### `Md5`

```sysl
struct Md5
    private[crypto] inner: Sha[Md5C]
```

An MD5 hash in progress. **MD5 is broken** -- see `md5` for what that does and does not rule out.

| Member | Signature | Description |
|---|---|---|
| `update` | `update(*self, data: []const u8)` | Takes `data` into the hash; may be called as often as you like, with pieces of any length (empty too). |
| `finish` | `finish(*self, digest: []u8) -> Result[unit, Fault]` | Pads the message and writes the digest into the front of `digest`, answering `Err(DigestTooSmall)` if `digest` is shorter than the hash's digest size (and writing nothing). |

### `Sha1`

```sysl
struct Sha1
    private[crypto] inner: Sha[Sha1C]
```

A SHA-1 hash in progress. **SHA-1 is broken** -- see `sha1` for what that does and does not
rule out.

| Member | Signature | Description |
|---|---|---|
| `update` | `update(*self, data: []const u8)` | Takes `data` into the hash; may be called as often as you like, with pieces of any length (empty too). |
| `finish` | `finish(*self, digest: []u8) -> Result[unit, Fault]` | Pads the message and writes the digest into the front of `digest`, answering `Err(DigestTooSmall)` if `digest` is shorter than the hash's digest size (and writing nothing). |

### `Sha224`

```sysl
struct Sha224
    private[crypto] inner: Sha[Sha2Narrow]
```

A hasher for one of the four digests.

**The genericity stops here, deliberately.** `Sha[C]` is one implementation serving every hash in
this module, and that is worth having — but it is a fact about how they are *written*, not
something a caller should have to know. A public generic would drag its bound into the public
surface with it, and `Compression` and `Word` declare names general enough that the standard
library claiming them would collide with the next program that wanted one. So the four widths are
four ordinary types, and the traits behind them are the module's own business.

Each is `update` as often as you like, then `finish` into storage the caller owns. Copying a
hasher copies the hash in progress, so a common prefix can be hashed once and finished several
ways.

| Member | Signature | Description |
|---|---|---|
| `update` | `update(*self, data: []const u8)` | Takes `data` into the hash; may be called as often as you like, with pieces of any length (empty too). |
| `finish` | `finish(*self, digest: []u8) -> Result[unit, Fault]` | Pads the message and writes the digest into the front of `digest`, answering `Err(DigestTooSmall)` if `digest` is shorter than the hash's digest size (and writing nothing). |

### `Sha256`

```sysl
struct Sha256
    private[crypto] inner: Sha[Sha2Narrow]
```

| Member | Signature | Description |
|---|---|---|
| `update` | `update(*self, data: []const u8)` | Takes `data` into the hash; may be called as often as you like, with pieces of any length (empty too). |
| `finish` | `finish(*self, digest: []u8) -> Result[unit, Fault]` | Pads the message and writes the digest into the front of `digest`, answering `Err(DigestTooSmall)` if `digest` is shorter than the hash's digest size (and writing nothing). |

### `Sha384`

```sysl
struct Sha384
    private[crypto] inner: Sha[Sha2Wide]
```

| Member | Signature | Description |
|---|---|---|
| `update` | `update(*self, data: []const u8)` | Takes `data` into the hash; may be called as often as you like, with pieces of any length (empty too). |
| `finish` | `finish(*self, digest: []u8) -> Result[unit, Fault]` | Pads the message and writes the digest into the front of `digest`, answering `Err(DigestTooSmall)` if `digest` is shorter than the hash's digest size (and writing nothing). |

### `Sha512`

```sysl
struct Sha512
    private[crypto] inner: Sha[Sha2Wide]
```

| Member | Signature | Description |
|---|---|---|
| `update` | `update(*self, data: []const u8)` | Takes `data` into the hash; may be called as often as you like, with pieces of any length (empty too). |
| `finish` | `finish(*self, digest: []u8) -> Result[unit, Fault]` | Pads the message and writes the digest into the front of `digest`, answering `Err(DigestTooSmall)` if `digest` is shorter than the hash's digest size (and writing nothing). |

## Implementations

### Display for Fault

```sysl
impl Display for Fault
```

A fault shows as what `describe` says, which is what a caller printing one means.

### Display for Md5

```sysl
impl Display for Md5
```

A hasher in progress shows as how many bytes it has taken in, `Md5(bytes: 3)`, as the SHA
hashers do.

### Display for Sha1

```sysl
impl Display for Sha1
```

A hasher in progress shows as how many bytes it has taken in, `Sha1(bytes: 3)`, as the SHA-2
hashers do.

### Display for Sha224

```sysl
impl Display for Sha224
```

### Display for Sha256

```sysl
impl Display for Sha256
```

### Display for Sha384

```sysl
impl Display for Sha384
```

### Display for Sha512

```sysl
impl Display for Sha512
```

### Word for u32

```sysl
impl Word for u32
```

### Word for u64

```sysl
impl Word for u64
```
