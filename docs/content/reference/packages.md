---
title: Packages
summary: sysl.hocon, dependencies on other people's code, version selection, and what a fetched package's modules are called here.
weight: 105
---

A project's configuration and its list of dependencies are **one file, `sysl.hocon`, at the
project root**. It says who this package is, what machines it is built for, what those machines
provide, and what it depends on. `sysl init` writes a first one.

**The file used to be called `package.hocon`.** A directory holding only that name still builds,
with one warning saying to rename it to `sysl.hocon` (`sysl config fix` does it, and so does
`git mv package.hocon sysl.hocon`); a directory
holding both names is refused, since two manifests are ambiguous. A later release will stop reading
the old name.

**The file is optional.** A single-file program has none, and gets the defaults: the project root is
the directory the compiler was given, the target is the machine it is running on, and that target
provides everything. `sysl run hello.sysl` needs no ceremony.

```hocon
package {
  name    = "geom"
  version = "1.4.2"
}

targets {
  default = "aarch64-macos"
}

capabilities { heap = false }

requires { os = true }

dependencies {
  json  { git = "github.com/edadma/sysl-json", version = "1.4.0" }
  regex { git = "github.com/edadma/sysl-regex", version = "0.4.0", mount = "re" }
  local { path = "../experiment" }
}
```

## What a project is called

**`package.name` is what a directory project's executable is called.** A directory is a project
because it holds `.sysl` files, not because anybody said so, so a project has no identity of its own
unless this block gives it one. Without a name the output takes the directory's:

```
myproj/main.sysl        ->  myproj/myproj
myproj/sysl.hocon       ->  myproj/tool
  package { name = "tool" }
```

Requiring the file was the other way to answer this, and it is deliberately not what happens: it
would give every project an identity and charge every project the ceremony, when a scratch directory
holding one `.sysl` file is the cheapest thing in the toolchain and worth keeping cheap.

A **file** project is outside this. `sysl build foo.sysl` writes `foo` beside the caller, whatever a
`sysl.hocon` sitting in the same directory says — the name came from the path you typed, and a
config quietly moving the executable would be a worse surprise than anything it fixed.

The name reaches the filesystem, so it has to be a single path segment. `.`, `..`, anything holding a
separator, and the empty string are refused when the file is read, rather than being sanitized into
something that would build a differently-named executable without saying so.

**And it may not be the name of a module directory beside it**, since the binary would be written
over one:

```
error: this project builds an executable named 'slate', and 'slate' is a directory — the two
       cannot both have that name. Rename the package or the directory, or say where the binary
       goes with '-o <path>'
```

Naming the package for its own module is the obvious layout and reaches this without trying. `sysl
run` never does, writing to a temporary file of its own, so a project can carry the collision until
the first time somebody asks for a binary.

## A package that builds for some targets only

**`package.only_targets` lists the targets a package builds for**, and on any other it is
unavailable. A board's program, a chip's drivers and a CPU family's start-up code are written for one
kind of machine, and on a laptop they are not wrong, only somewhere else:

```hocon
package {
  name         = "pico2"
  version      = "0.1.0"
  only_targets = ["thumb*"]
}
```

Each entry is a target's whole name, as [`sysl targets`](/getting-started/cli/) lists it, or a
prefix ending in `*`, which stands for the rest of any name:

| entry | takes |
|---|---|
| `"thumb*"` | every Cortex-M target: `thumb-freestanding`, `thumbv6m-freestanding`, `thumbv7em-freestanding-dp`, … |
| `"wasm32*"` | `wasm32-freestanding` and `wasm32-wasi` |
| `"thumb-freestanding"` | that one alone — a whole name is never a prefix, so `thumb-freestanding-soft` is not taken |
| `["riscv32-freestanding", "thumb*"]` | either |

A package with no `only_targets` builds for every target.

**On a target the list leaves out, every command refuses the package before reading a line of it**
— `sysl build`, `run`, `test`, `build-c`, `-p`, a path inside a workspace member, a lone project —
naming the targets it does build for:

```text
error: 'pico2' builds only for thumb* ('package.only_targets'), and this build is for 'aarch64-macos'
— name one of its targets with '--target': thumb-freestanding, thumb-freestanding-softfp, …
```

**A project taking such a package is refused the same way**, with the package named, once its
dependencies are resolved and before anything is analyzed:

```text
error: 'board' takes 'armv8m', which builds only for thumb* ('package.only_targets'), and this build
is for 'aarch64-macos' — name one of 'armv8m''s targets with '--target': thumb-freestanding, …
```

A dependency whose [`if`](#a-dependency-only-some-machines-take) leaves it out on this machine is not
taken, so it makes nothing unavailable: `armv8m { workspace = true, if = "thumb" }` is how a
portable package takes a board-only one where it can. At a workspace root, `sysl test` skips an
off-list member and every member taking one, rather than failing them
([Commands](#commands)).

### What the list refuses

The list is checked against the targets sysl knows when the file is read, so a misspelling never
reads as a package that builds nowhere:

| written | refused because |
|---|---|
| `only_targets = "thumb*"` | it is not a list |
| `only_targets = []` | no target builds it — leave the key out for every target |
| `only_targets = ["*"]` | it is every target — leave the key out |
| `only_targets = ["th*mb"]` | a `*` may only end an entry |
| `only_targets = ["thumbv9*"]`, `["thumb"]` | no target begins so, or is called that; the refusal lists every target sysl knows |
| `only_targets = ["thumb*", "thumb*"]` | an entry is written twice |

**The manifest may not contradict its own list.** A `targets.<t>` block, a feature's
`targets.<t>` block or `targets.default` naming a target the list leaves out describes a build the
package refuses, so it is refused:

```text
'targets.aarch64-macos' names 'aarch64-macos', which 'package.only_targets' leaves out (this package
builds only for thumb*) — drop it, or add 'aarch64-macos' to the list
```

A [feature's `if`](#a-feature-that-exists-only-on-some-machines) is not held to the list. The list
decides first whether the package builds at all; on a listed target, a feature's `if` decides
whether the feature exists there, as it always has. A condition that holds on no listed target is not
refused, because `libc` in it is the root project's to grant, not the triple's.

## A package may carry examples

**`examples/` at a project root is not part of the tree.** Everything else under a root compiles
*into* it, which is what makes the exclusion necessary rather than convenient: a `.sysl` file with no
`module` header is the anonymous root module wherever it sits, and a library may not have one — so
without this a package could not carry a runnable demo at all, and every one of them would be a
fenced block in a README that nothing compiles.

```
mypkg/sysl.hocon
mypkg/sh/sysl/mypkg/mypkg.sysl     the library
mypkg/examples/demo.sysl           a program, and not part of it
mypkg/examples/bigger/main.sysl    a program of several files
```

The directory is left out of the library build, out of the C the package carries, out of the modules
the package offers, and out of the walk `sysl test .` makes — that walk takes every `.sysl` under the
root and refuses one that declares no module, so the exclusion has to reach it too or the feature
does not work.

**A directory holding a `sysl.hocon` of its own is left out the same way, wherever it sits** — it
is another project ([workspaces](#a-directory-holding-its-own-manifest-is-another-project)). A demo
that wants dependencies of its own, or is more than a few files, is better as a project in
`examples/<name>/` with its own manifest and the package as a workspace member it depends on.

**A program in it compiles against the package with nothing on the command line.** `sysl run
mypkg/examples/demo.sysl` and `sysl run mypkg/examples/bigger` both find the package they sit under
and use it as a library, exactly as a `--lib` naming it would — so the manifest's own dependencies,
its C and its search paths all reach the demo.

That is a rule about the shape of a path rather than a search: exactly two levels up, only where the
intervening directory is literally `examples`, and only where a `sysl.hocon` is there. A manifest
is looked for **beside** the sources everywhere else in this system, deliberately, because a search
that walked upward would make a build depend on directories above the one it was given.

**The exclusion is at the root and nowhere else.** `sh/sysl/mypkg/examples/` is an ordinary module
named `sh.sysl.mypkg.examples`, so a package that wants the word still has it.

## A package may build several executables

**`bin/<name>.sysl` at a project root builds an executable called `<name>`.** A toolchain — an
assembler, a linker, an emulator — is one package with one binary per tool, all of them sharing the
package's modules, rather than a workspace member per tool:

```
bitty/sysl.hocon
bitty/sh/bitty/isa/isa.sysl     the library the tools share
bitty/bin/asm.sysl              ->  bitty/asm
bitty/bin/ld.sysl               ->  bitty/ld
bitty/bin/emu.sysl              ->  bitty/emu
```

Each file in `bin/` is a program: it declares `main` or has statements at the top, as a root
`main.sysl` may, and it reaches the package's modules exactly as a root `main.sysl` does. **A binary
is compiled as the package's modules and its own file** — not the root's own files, which are the
root program's, and not another binary's — so two binaries may each declare a function of the same
name.

**A root `main.sysl` is still the executable named for the package**
([what a project is called](#what-a-project-is-called)), built beside the others. Every executable is
written where `sysl build` writes the root one — at the project root, under its own name.

**A `binaries` block in `sysl.hocon` names more, or renames one.** Each key is an executable's name
and each value the path of the file that begins it, from the package root:

```hocon
binaries {
  objdump = "tools/objdump.sysl"
  asm     = "tools/asm2.sysl"
}
```

A name the block lists replaces the `bin/` file of that name, and a `bin/` file the block names under
another name is built only under that one. A path is held to what an [`exclude`](#directories-a-walk-leaves-out-testdata-and-exclude)
entry is held to — below the root, no `..`, not absolute — and must name a `.sysl` file that is
there; a name is held to what `package.name` is. A file the block names is no module of the package,
wherever it sits.

### Picking one

`sysl build` with no flag builds every executable; `--bin <name>` builds one, and `-o` with several is
refused. `sysl run` runs one: the one `--bin` names; else the one `default_run` names; else, where
there is a `binaries` block, the first name in it; else the only one; else none, and it says how to
pick:

```hocon
default_run = "emu"
```

```text
sysl: error: this project builds 3 binaries, so 'sysl run' needs to be told which — pick one with '--bin <name>' or set 'default_run' in sysl.hocon; its binaries are 'asm', 'emu', 'ld'
```

An unknown name is refused with the list (`there is no binary called 'lnk' — its binaries are 'asm',
'emu', 'ld'`), and so is a `default_run` naming no binary, by every command that builds one. Two
binaries of one name — a `bin/` file named for the package beside a root `main.sysl` — are refused
rather than one written over the other.

**At a workspace root**, `sysl build` builds every member's executables, and `--bin` finds the one
member with a binary of that name; where several have one, it is refused naming them, and `-p
<member>` picks.

### Tests in a binary

**`sysl test` compiles each binary whose file holds a `@test` function into a suite of its own**, run
after the package's, under a line naming it:

```text
testing binary 'asm' (bin/asm.sysl)
```

A binary's suite holds that file's tests and none of the package's, so each test runs once.
`--file asm.sysl` narrows to that binary's suite; a binary with no tests costs nothing.

### `bin/` holds programs, and nothing else

**A file in `bin/` declaring a module is refused**, by every command that reads the package, since
`bin/` is no part of the tree a module could be found in:

```text
sysl: error: 'bin/util.sysl' declares a module, but 'bin/' holds the package's programs, one executable to a file — move it to a module directory
```

As with `examples/`, the rule is about the root's `bin/` only: `sh/sysl/mypkg/bin/` is an ordinary
module. A file the block names elsewhere declaring a module is refused the same way.

### A package with binaries is a library to its consumers

**A dependency's binaries are not built for the package depending on it**: its `bin/` and the files its
block names are left out of the walk, so a package carrying tools beside its modules is an ordinary
library to a path dependency, a coordinate or a workspace member that names it. A root `main.sysl`
is another matter — it is a program, and a package holding one is still
[refused as a dependency](#dependencies), naming the file. `sysl build-lib` checks the library and leaves `bin/` alone.

## The root's `.sysl/` is a working directory, not source

**`.sysl/` at a project root is left out of the tree** on the same terms as `examples/`: out of the
library build, out of the C the package carries, out of `sysl test .`'s walk, and out of what the
run cache keys a build on. It is where the toolchain keeps what it derives beside a project (the
standard module's artifact, on a machine with no cache directory) and where a package's tests keep
their scratch files, so it belongs in `.gitignore` and nothing in it is compiled. A test that writes
there while another test's build is running changes nothing that build reads.

```
mypkg/sh/sysl/mypkg/mypkg.sysl     the library
mypkg/.sysl/c-tests/case.c         a test's scratch, not part of it
```

As with `examples/`, the exclusion is at the root only; a `.sysl/` further down is an ordinary
directory.

**A tree that changes while it is walked is read as it stands.** A file or directory that another
process removes between the walk listing a directory and looking at the entry — a lock directory, a
temporary file — is absent, and the build goes on with what is there. A directory that is present
and cannot be read is still refused, naming it, since the modules below it would otherwise drop out
of the build unannounced.

## Directories a walk leaves out: `testdata/` and `exclude`

**`testdata/` at a project root is left out of the tree by convention**, on the same terms as
`examples/`: nothing in it is a module, nothing in it is compiled, and a `.c` file there draws no
warning. It is where a package keeps what its tests read — sample inputs, fixtures, C programs a
script builds into test binaries — and a test finds those files at run time exactly as before. As
with `examples/`, the exclusion is at the root only; a `testdata/` further down is an ordinary
directory.

**Any other directory is left out by naming it**, with the package-level `exclude` key:

```hocon
exclude = ["fixtures", "tools/gen"]
```

Each entry is a path from the package root, naming a directory; that directory and everything under
it is left out of the sysl walk, the C the package carries, `sysl doc`, and what the run cache keys a
program on, so an edit there rebuilds nothing. It is what ends the warning a directory of C with no
sysl draws when that C is built by a script of the package's own rather than by sysl — a hand-built
benchmark in `bench/`, test programs in `tests/linux/` — and the warning names the entry to add:

```text
sysl: warning: '/…/mypkg/bench' holds C and no sysl, so it is not a module and its '.c' files are compiled by nothing — a directory becomes one by holding the '.sysl' that declares those 'extern's; add "bench" to 'exclude' in sysl.hocon if that is intended
```

**An excluded directory that does hold sysl is not a module either**, and says nothing about it:
leaving it out is what the entry asks for.

- **Entries are plain paths, not patterns.** `*`, `?` and `[` are refused, so a later release can give
  them a meaning without changing what a manifest already written does. A leading `./` and a trailing
  `/` are ignored.
- **A directory that is not there is warned of, by name** — a misspelling would otherwise leave out
  nothing and say nothing:

  ```text
  sysl: warning: 'exclude' names 'fixtuers', which is not a directory under '/…/mypkg', so it leaves nothing out
  ```

- **The package itself cannot be left out**:

  ```text
  sysl.hocon: 'exclude' names '.', which is the package itself — an entry is a directory below the root, and the root's own module cannot be left out of it
  ```

  and an absolute path, or one with `..` in it, is refused as not below the manifest.
- **The key is the package's own.** A workspace member's list applies to that member and the root's
  does not reach into it; a dependency's list is respected when the dependency is built; and inside a
  `test` block or a feature the word is an unknown key, with no effect.
- **A compiler before 0.5.7 does not know the key**, warns that it is ignored, and walks the
  directory as before.
- A package's `sysl.sum` tree hash still covers every file, excluded or not: it answers whether a
  fetched tree is the one that was published, which is not a question about what compiles.

## Sources under a directory of their own

**`package.root` names the one directory module names are read from**, for a repository that keeps
its sources apart from everything else it holds:

```hocon
package {
  name = "geo"
  root = "src"
}
```

```text
geo/sysl.hocon
geo/src/main.sysl          the entry file: the root module
geo/src/geom/area.sysl     module geom
geo/src/examples/demo.sysl an example, built against the package
geo/scripts/gen.sysl       outside the root: no module, never compiled
```

`src/geom/area.sysl` is in `geom`, not `src.geom`, so a consumer writes `geom.area(3, 4)` whether
the package keeps a root or not.

- **The entry file sits in the root**, since it is the root module's: `src/main.sysl` above.
- **Nothing outside the root is walked.** A stray `.sysl` at the top of the repository is not
  compiled, and the directories beside the root are the repository's own.
- **`examples/`, `testdata/` and `vendor/` are the root's**, left out where they sit inside it. A
  program in `src/examples/` finds the package above the root as one in `examples/` finds the
  package it sits in. `bin/` and the `binaries` block stay the manifest's, written from it.
- **`exclude` entries are still written from the manifest**: `exclude = ["src/gen"]` leaves out the
  root's `gen/`. A directory holding its own manifest still stops the walk.
- **The C the package carries is found as before**, by the walk from the manifest and by each
  `c.<library>.root`, which is already its own setting.
- **Every way a tree is reached honours its own manifest's root**: the project a command names (`build`,
  `run`, `test`, `build-lib`, `doc`), a fetched package, a `path` dependency, a workspace member, and a
  `--lib` root that has a manifest.
- **`root = "."` is the project itself**, the same as writing no key. A leading `./` and a trailing `/`
  are ignored.
- The key is part of the manifest, so the run cache keys it and a changed root is a rebuild;
  `sysl.sum` hashes the manifest with the rest of the tree.

What a root may not be, each refused with the manifest named:

```text
sysl.hocon: 'package.root' names '../src', which leaves the project — the root is a directory inside it, written with no '..'
sysl.hocon: 'package.root' names '/opt/src', which is an absolute path — the root is written from this file, as 'root = "src"'
sysl.hocon: 'package.root' names 'src', but there is no 'src' in '/…/geo' — the root is the directory holding the package's modules
sysl.hocon: 'package.root' names 'src', which is a file, not a directory — the root is the directory holding the package's modules
sysl.hocon: 'package.root' is not a path — it is written 'root = "src"', the directory below this file that holds the package's modules
```

## Embed roots

The `embed_roots` block names the directories that
[`embed("@name/…")`](/reference/arrays/#a-file-another-build-made-named-roots) reads from. Each key
is a root's name, and each value is a directory, written from the package root or as an absolute
path:

```hocon
embed_roots {
  programs = "scratch/programs"
  fonts = "assets/fonts"
}
```

- **Each package's roots are its own.** A file is read through the roots of the package it belongs
  to, so a dependency's `@fonts` is the dependency's `fonts` directory, wherever it is used.
- **`--embed-root <name>=<dir>` replaces a root for one build.** It reaches the project being built
  and none of its dependencies ([the flag](/getting-started/cli/#--embed-root-names-where-another-builds-output-is)).
- **The directory need not exist when the manifest is read.** A root is usually where another build
  puts its output. An `embed` that reads through the root refuses a file that is not there, and names
  the path it tried.
- The whole block is part of every cache key, as the rest of the manifest is.

What the block refuses, with the manifest named:

```text
sysl.hocon: 'embed_roots' is a block naming each root and its directory — it is written 'embed_roots { programs = "scratch/programs" }', each path from the package root
sysl.hocon: 'embed_roots' names '1st', which an embed path writes as '@1st/…' — a root's name is letters, digits, '_' and '-', starting with a letter
sysl.hocon: 'embed_roots.programs' is not a path — 'embed_roots' is a block naming each root and its directory — …
sysl.hocon: 'embed_roots.programs' is empty — it is the directory '@programs/…' reads from, from the package root
```

## A package may test what it refuses

**`tests/refused/` at a project root holds programs that `sysl test` requires the compiler to
refuse.** A `@test` function can only say what code does once it compiles. What a package promises
its users *cannot* compile — moving a value C holds pointers into, building a type through a
constructor it keeps to itself — needs a program that is refused, and a run that notices the day it
stops being refused.

```
mypkg/sysl.hocon
mypkg/sh/sysl/mypkg/mypkg.sysl          the library
mypkg/tests/refused/move.sysl           a program the compiler must refuse
```

Each file is one program, and its leading comment says what the refusal must say, in one or more
`// error:` lines:

```sysl
// A mounted filesystem is never moved: C holds pointers into it.
// error: 'sh.sysl.mypkg.Fs' is '@pinned'
// error: binds a copy of it
import sh.sysl.mypkg.Fs

var fs: Fs = Fs(0)

moved() -> int
    var copy = fs
    copy.open
```

where the library declares

```sysl
module sh.sysl.mypkg

@pinned
struct Fs
    open: int
```

**The file passes when compiling it is refused and some diagnostic *contains* every `// error:`
text** — a substring, the rule a page's `error` block is held to, so a line may quote one clause of a
message rather than the whole of it. The `// error:` lines are read from the comment at the head of
the file, up to its first line of code.

- **It compiled** is a failure: `tests/refused/move.sysl was expected to be refused, but it compiled`.
- **It was refused in other words** is a failure that names the text no diagnostic contained and
  shows, under the row, everything the compiler did say.
- **A file with no `// error:` line, or one with nothing after the colon, is a failure too** — a
  refused test that asks nothing of the refusal would pass whatever the compiler said.

**Each file is compiled on its own, with the package it tests**: as a file of the package's root
module (so it writes no `module` header), for the run's target, features and optimization, with the
package's own modules and its dependencies in scope, exactly as a consumer's program would see them.
One file being refused cannot hide another that compiles, and two files may declare the same names.

**The rows are tests like any other.** Each is named by its path — `tests/refused/move.sysl` — counted
in the summary, and selected by `--filter`. A package whose only tests are refused programs runs
them and links nothing.

**Only `sysl test` reads the directory.** Every build, the library build and the walk that collects a
tree's modules leave `tests/refused/` out, as they leave out `examples/`; the rest of `tests/` is an
ordinary module directory.

## How a package's suite is run

**`sysl test` runs several tests at once**, as many as the machine has processors, and holds each
test to 300 seconds ([the CLI](/getting-started/cli/#test)). A package whose suite needs something
else says so in a `test` block, so that everyone who runs the suite — its author, a contributor, CI —
gets it without a flag:

```hocon
package {
  name    = "pg"
  version = "0.4.0"
}

test {
  jobs    = 4
  timeout = 600
  alone   = ["listen_", "sh.sysl.pg.server"]
}
```

| key | what it says | the flag it is the default for |
|---|---|---|
| `jobs` | how many tests may run at once, a whole number from 1 up | `--jobs` |
| `build_jobs` | how many of the suite's build compiles may run at once; `jobs` where it is not said | `--build-jobs` |
| `timeout` | the seconds each test may run, 0 for no limit | `--timeout` |
| `alone` | the tests that run with no other test beside them | — |
| `features`, `options` | what the package's own suite is built with ([below](#testing-a-package-under-its-options)) | `--features`, `--option` |
| `runs` | the suite run more than once, each run with its own `features`, `options` and `filter` ([below](#running-the-suite-more-than-once)) | — |

**`alone` is for the test that cannot share the machine**: one that binds a fixed port, drives a
device there is one of, opens a database every test of the package opens, or measures time and is
thrown by a busy machine. Each entry is a text a test's name **or module** holds, read as `--filter`
reads one, so naming a module makes all of its tests alone. Such a test waits until nothing else is
running, and nothing starts beside it until it is in; the rest of the suite still runs at once around
it. A suite whose every test is like that says `jobs = 1` instead.

**The flag beats the key, and the key beats the default**, as with
[`optimization`](#the-optimization-level-a-project-is-built-at). The build's count is the one that
falls back further: `--build-jobs`, then `build_jobs`, then whatever settled `jobs`. A test's own
[`@test(timeout: n)`](/reference/attributes/#a-test-may-be-given-a-limit) beats both limits. In a
workspace, each member's suite is run by its own block.

**The block is about this package's own suite**, so a dependency's is never read: its tests are not
run by a consumer's `sysl test`. A value the block cannot mean is refused, and a key it does not know
is [warned about and ignored](#a-key-this-compiler-does-not-know-is-reported-and-ignored):

```
sysl.hocon: 'test.jobs' is how many tests may run at once, a whole number from 1 up
```

## Testing a package under its options

**A package's features and options are set by its consumer, and `sysl test .` has none**, so the
defaults are all a plain run ever tests. A path that is not the default (`cores = 2`) and a choice
that has two sides (`rp2350` or `h7`) would need a separate test package. The `test` block says what
the package's own suite is built with:

```hocon
features {
  rp2350 = []
  h7     = []
}

choices { board { of = [rp2350, h7], default = rp2350 } }

options { cores { type = usize, default = 1, range = [1, 8] } }

test {
  features = [h7]
  options { cores = 2 }
}
```

The suite then sees `feature_h7` in `#if`, and `option_cores` is 2. They go through the same
resolution a consumer's do — the choice, the feature's `c` and `defines`, the cache key — so a
different setting is a different build, and the same setting reuses its own.

**The block applies to `sysl test` run on the package itself, and to nothing else**: not when the
package is someone's dependency, and not to `sysl build` or `sysl run`, which build it as its
consumer would. A block that names no `features` leaves a silent `sysl test` to turn every feature
on, as it always did.

**The command line overrides the block for one run**, with the flags `sysl build` already spells
for features and one new one:

```
sysl test . --features rp2350
sysl test . --features h7,usb --option cores=4 --option trace=true
```

- `--features` **replaces** the block's list; it does not add to it.
- `--option name=value` overrides that one option and leaves the block's others. It can be given
  more than once, and the last of one name wins.

Both are held to what a consumer's would be, and a refusal says whether the block or the command line
wrote the value:

```
error: the command line asks for the feature 'nope', which this project does not declare
error: the 'test' block of sysl.hocon sets the option 'cores' to 99, outside the option's range [1, 8]
error: the command line: sysl.hocon of this project: the features 'rp2350' and 'h7' are both on, and both are members of the choice 'board'
```

### Running the suite more than once

**One build tests one setting.** A kernel built for one core has no path between cores in it, and
one built for three has no single-core path, so its suite has to run once for each. `runs` lists
them:

```hocon
options {
  cores { type = usize, default = 1, range = [1, 8] }
  trace { type = bool, default = false }
}

test {
  runs = [
    { filter = "skiff.kernel" }
    { options { cores = 3 }, filter = "skiff.cores" }
    { options { trace = true }, filter = "skiff.kernel" }
    { options { cores = 3, trace = true }, filter = "skiff.cores" }
  ]
}
```

A run is a block of any of three keys:

| key | what it says |
|---|---|
| `features` | the features this run is built with, in place of the block's own `features` |
| `options` | options set over the block's own `options`, one key at a time |
| `filter` | the tests it runs: a text, or a list of them, read as `--filter` reads one; none is every test |

`sysl test` runs the suite once for each, in order, each under a heading that names what the run sets,
and the package fails where any run failed:

```text
testing kernel (kernel) [filter skiff.kernel]
testing kernel (kernel) [cores=3; filter skiff.cores]
```

Each run is its own build, with its own entry in the run cache, so a second `sysl test` replays every
run's binary and a run never replays another's. Two runs that differ only by `filter` build the same
program, and share it. The block's `jobs`, `build_jobs`, `timeout` and `alone` hold for every run.
`-p <member>` and a path inside the member run the same runs, since the runs are the member's suite.

**The command line names one build, or narrows the runs.** `--features`, `--option`,
`--no-default-features` and `--all-features` say how to build the suite, which is what a run says,
so they replace the runs with one run of the block's own settings under the command line's, as with no
`runs` at all. `--filter` says which tests, so it narrows each run: a test runs where both the run's
filter and the command line's keep it. A run that the command line's filter leaves nothing in says
`no test matches` and passes, as it would on its own.

```text
sysl test kernel --option cores=3 --filter skiff.cores
sysl test kernel --filter trace_
```

The first runs the one build it names. The second runs each of the four runs, each only for its
`trace_` tests.

A run that cannot be meant is refused when the manifest is read, and so is a key a run does not
take. Where the block's own keys are warned about and ignored, a run's are refused, because a
misspelled `filter` would run the whole suite under that run's options:

```text
'test.runs' is empty, so the suite would never run — leave the key out to run it once, under the block's own 'features' and 'options'
'test.runs' entry 2 has 'fliter', which a run does not take — a run says its 'features', 'options' and 'filter'; 'jobs', 'build_jobs', 'timeout' and 'alone' are the whole suite's, in the 'test' block itself
'test.runs' entry 2 is the same run as entry 1 — it would run the same tests, built the same way, twice
```

A run whose own `filter` keeps no test of the suite fails, since that is a block left behind by a
renamed module:

```text
run 2 of the 'test' block chooses the tests 'gone', and none of the 2 is one — its 'filter' names no test of the suite
```

## A key this compiler does not know is reported and ignored

A manifest is read by whatever compiler is in hand, which may be older than the manifest. So an
unrecognized key is **warned about and skipped**, and the rest of the file still takes effect:

```
sysl.hocon: 'profiles' is not something this sysl understands, and is ignored — either it is a
               misspelling, or it was added by a newer compiler
```

That is the middle of three, and the other two are worth naming because the choice is permanent —
whatever the first stable release does with an unknown key is the compatibility floor every later
manifest has to clear. **Refusing** would mean no key could ever be added without breaking every
released compiler, which for a format whose consumers pin coordinates is a promise not to grow.
**Ignoring silently** is the failure that reads as success: a mistyped `dependencis` block does
nothing and says nothing.

**A key inside a `targets.<name>` block is held to the same rule**, a misspelling and a block nested
under a name this compiler does not know alike, and the path says which block it was in:

```
sysl.hocon: 'targets.aarch64-freestanding.linker_scrpt' is not something this sysl understands,
               and is ignored — either it is a misspelling, or it was added by a newer compiler
```

A **dependency's** unknown keys are reported with the package root in front of them, because that is
the case a manifest cannot report for itself — a package written against a newer sysl, being built by
an older one:

```
/…/cache/github.com/sysl-lang/thing@0.2.0: sysl.hocon: 'profiles' is not something this sysl
understands, and is ignored — …
```

**Inside `dependencies` and `allocator` an unknown key is still refused**, and the asymmetry is the
point: those are a closed vocabulary rather than a growing one. Somebody who wrote
`versoin = "1.0.0"` believes they have pinned a version, and resolving whatever the default branch
happens to be while they believe it is worse than stopping. The same judgement applies to a
misspelled capability.

## The oldest compiler a package builds with

**`package.sysl` states a floor**, and a build stops there rather than somewhere inside the package:

```
package {
  name    = "sdl3"
  version = "0.2.6"
  sysl    = "0.0.62"
}
```

```
package sdl3 v0.2.6 cannot be built because it requires sysl 0.0.62 or newer,
while the compiler in hand is 0.0.61
```

**The whole of what it buys is that sentence.** A package using something the language grew builds
or does not depending on what the consumer happens to have installed, and when it does not, the
diagnostic points at a line **inside somebody else's package** with nothing to say the compiler is
what is wrong. `sdl3` is the live example: v0.2.6 writes a bare `None` as a method default, which
needs 0.0.62, and a consumer on 0.0.61 gets a type-inference error inside `video.sysl`.

It is a **version** like every other version here — three numbers, no range and no pre-release, which
is [the version rule](#the-major-version-rides-in-the-coordinate) and not a second one. A range would
be a claim about compilers that do not exist yet, and the field is a floor precisely because nobody
can make that claim.

**Both kinds of manifest are held to it**: the project being built, and every package it depends on.
Saying nothing is the ordinary case and is never an error.

**A compiler's own version is ordered as semver orders it**, pre-release included. A release
numbered `0.1.0-alpha.1` sits above every `0.0.x` and below `0.1.0` itself, and alphas order by
their number — `alpha.2` before `alpha.10` — so every `0.0.x` floor in the org is met by the alpha,
and a floor of `0.1.0` is not:

```
this project cannot be built because it requires sysl 0.1.0 or newer, while the compiler in hand is 0.1.0-alpha.1
```

**A development build checks no floor at all.** A compiler built from a checkout rather than cut as
a release says `0.0.1`, which makes no claim about what it has, so no floor is too high for it.

**An older compiler cannot report this**, and nothing can change that: it does not know the key, so
it reads the manifest, ignores the field, and fails wherever it was going to fail. The field starts
paying from the release that understands it — which is also why adding one to a published package is
safe, since every compiler that came before simply passes over it.

**What it deliberately does not do is feed the resolver.** A dependency whose newest version is too
new is refused rather than resolved to an older one. Cargo added `rust-version` in 1.56 and only
taught the resolver about it thirteen years later, behind an opt-in; and here there is no registry to
ask — a dependency is a git coordinate plus a tag, and "the newest tag whose floor I satisfy" means
fetching and reading several tags' manifests, which is a different algorithm and a different fetch.

## The optimization level a project is built at

**`optimization` names the level handed to clang**, spelled as clang spells one after the `-O`, and
it applies to every command that builds the project — `build`, `run`, `test`, `build-lib` and
`build-c` alike:

```hocon
package {
  name    = "mimic"
  version = "0.3.0"
}

optimization = "2"
```

It is a top-level key rather than something inside `package`, because it is a decision about how this
project is built rather than a statement of who it is — the same tier as `targets`, `capabilities`
and `allocator`.

**The default is `1`, and a project that says nothing gets it.** That is the interesting half of the
default and it is written up in [the CLI's optimization
section](/getting-started/installation/#optimization): `-O0` is a different instruction selector
rather than merely a slower one, and a miscompile was found living there.

### The flag beats the key, and the key beats the default

`-O` on the command line is for **this invocation** and wins over a manifest that speaks for all of
them:

```
sysl build .            the project's level, or 1 where it names none
sysl build . -O0        0 — what was typed wins
```

Which is why naming the default and naming nothing are two different things: `sysl build . -O1`
against a project that says `optimization = "2"` builds at `1`, because somebody typed it.

**Nothing repeats itself as a consequence.** A project measured at `2` is built at `2` by every
consumer, every CI job and every `sysl test` without a flag anywhere, and dropping to `0` for an
afternoon's debugging is still one word on one command line.

### Only the root project's key applies

**A dependency's `optimization` is read and not used.** The level reaches every object a build
produces, so a package that could set it would be deciding how its consumer's whole program is
compiled — including the half it has nothing to do with, and against a judgement the consumer is the
only one able to make.

It is not an error and draws no warning, exactly as a dependency's `targets { default }` is not — a
package says which machine *it* is built for, and the build is for the machine the project asked for.
A package that states the level it is developed at has said nothing wrong either. It is simply not the
project being built, and the key is the root's or nobody's.

### A level clang does not have is refused when the file is read

The levels a manifest may name are `0`, `1`, `2`, `3`, `s` and `z` — the six every clang has:

```
sysl.hocon: 'optimization = "9"' names no level clang has — it is one of 0, 1, 2, 3, s, z
```

**`--optimize` is checked the same way, before anything is built, against a list two longer**: the
six, plus `fast` and `g`, which a build somebody is standing in front of may reasonably ask for and a
manifest every consumer inherits may not. Anything else is refused with the whole list:

```
sysl build . -O2        built at 2
sysl build . -Og        built at g — a command-line level a manifest may not name
sysl build . -O7        '-O7' names no level clang has — it is one of 0, 1, 2, 3, s, z, fast, g
sysl build . -O4        '-O4' names no level clang has — it is one of 0, 1, 2, 3, s, z, fast, g
```

**It is refused before the compiler touches its cache**, because the level names the directory the
standard module is compiled into. Clang answers `-O7` with a warning that it is using `-O3` instead,
not with a refusal, so a flag passed straight through would build a whole standard module under a
key naming a level that does not exist — and report success.

The two lists differ because of who is watching: a flag is typed at one build, while a manifest is
written once and read by every build afterwards — including a consumer's, who did not write the file
and should not inherit a level chosen for one afternoon's debugging.

**`sysl run` notices a change to the key.** What it keeps is keyed on the level the build resolved
among everything else that reaches the bytes, so raising `optimization` rebuilds rather than replaying
a binary compiled at the old level from a tree that did not move.

## Link-time optimization

**`lto` asks the linker to optimize across every object**, which is the second of the two things a
project states about how it is compiled:

```hocon
package {
  name    = "slate"
  version = "0.1.2"
}

optimization = "2"
lto          = "thin"
```

`thin` keeps a summary per module and links at close to an ordinary link's cost; `full` merges every
module into one and is the thorough, slower one. `lto = true` means `thin`, which is the answer for a
project that has not thought about it, and `lto = false` says the same as saying nothing. The
command-line spelling is `--lto thin`, and it beats the key exactly as `-O` beats `optimization`.

### Why a whole-program language has anything to gain from it

A sysl program is lowered into **one** LLVM module, so the cross-translation-unit inlining that LTO
exists to give a C project is already available to sysl's own code at `-O2`. What is not in that
module is everything reached over the FFI: the C a package vendors, the shims beside the standard
library, and whatever a `@link` names. Those are separate objects compiled by a separate clang, and
LTO is the only thing that lets a call into one of them be inlined.

So `lto` is not a second way of asking for what `-O` already does. It decides whether the seam
between sysl and its C is an optimization barrier — and it decides it for the whole link, which is
also why it is the root project's key and never a dependency's.

**It is worth measuring rather than assuming, and on one real program it was worth a great deal.**
The slate interpreter — a sysl program of some size, linking seven packages' vendored C — was built
at `-O2` and then at `-O2` with `lto = "thin"`, and measured over its own benchmark suite by
alternating best-of-9:

| | geomean | binary |
|---|---|---|
| `-O2` | — | 5,978,856 bytes |
| `-O2`, `lto = "thin"` | **−21.5 %** | 6,013,000 bytes |
| `-O2`, `lto = "full"` | −11.0 % | 5,767,024 bytes |
| `-O3` | −2.2 % | 6,177,768 bytes |

Every one of the 64 programs checked answered byte-identically under all of them, and the build took
the same time to within the noise (110–114 s). **`thin` beat `full`**, which is the result to take
from the table rather than the exact percentages: `full` is not a stronger `thin`, it is a different
set of inlining decisions, so a project that wants the most out of this measures both.

**The `-O3` row is there to be argued with.** It is the lever reached for first, it is a tenth of
what the row above it is worth on this program, three of the twenty-three benchmarks came out
*slower* under it, and it costs 3 % of binary size. Raising the level is worth measuring; it is not
worth assuming.

### A mode clang does not have is refused when the file is read

```
sysl.hocon: 'lto = "thick"' names no kind of link-time optimization clang has — it is thin or
full, or 'true' for thin
```

The reasoning is `optimization`'s: a manifest is read by builds nobody is watching, so a typo that
clang would report arrives at a consumer with nothing naming the file or the key. `sysl run`'s cache
carries the answer too, so adding `lto` to a tree that did not otherwise move rebuilds rather than
replaying the ordinary link's output.

## Linking a library statically

**`link` says which of the libraries a build found through `pkg_config` are linked from their static
archives** rather than as shared libraries — the third thing a project states about how it is built:

```hocon
package {
  name    = "slate"
  version = "0.1.6"
}

optimization = "2"
link         = "static"
```

`"static"` means every library any `requires { pkg_config { … } }` names anywhere in the build — the
project's own and every package's, however deep — **taken from its archive wherever it has one**. A
list names some of them, each of which *must* come from its archive, and leaves the rest as they
were:

```hocon
link = ["openssl", "libuv"]
```

The names are the ones the manifests write under `pkg_config` — `libuv`, not the `uv` its `@link`
says — because that is the name a reader can see. `"dynamic"`, and an empty list, say the same as
saying nothing. The command-line spelling is `--link static`, `--link openssl,libuv` or
`--link dynamic`, on `build`, `run` and `test`, and it beats the key exactly as `-O` beats
`optimization`. **Only the root project's key applies**, for `lto`'s reason: how a program is linked
is decided once for the whole of it, and a package that could decide it would be deciding for code it
never sees.

### What it buys

A program linking a dozen shared libraries pays for loading them every time it starts: the dynamic
loader maps each one, binds its symbols and runs its initializers before `main` runs a line. For a
program that runs for milliseconds, that is most of its run — the slate interpreter spends about
2.7 ms of each short benchmark there. An archive is copied into the binary at the link instead, once.

### What reaches the link line

**A `Requires.private` package that is not installed matters only to a static link.** A shared
library records its own private dependencies, which is why a plain `pkg-config --libs` leaves them
out, so a dynamic link does not need them: one the machine lacks (`sdl3-mixer`'s chain reaches
`fluidsynth`, whose `readline` is a keg-only Homebrew formula with no `.pc`) is skipped, its `-l`
is not taken, and where it is installed its compile flags still are. A missing **public** `Requires`
is refused in every mode, and a library marked static is refused when one of its private
requirements is missing — the refusal says an archive carries none of the libraries it links
privately — except under `"static"` over the whole build, which links that one library dynamically
and traces it.

For each library marked static, sysl asks `pkg-config --static --libs`, which adds what the library
links *privately* — a shared library carries those inside itself and an archive does not — and
`--variable=libdir`. Every `-l<name>` of that answer with a `lib<name>.a` in its `-L` directories,
its `libdir` or a `--link-path` directory is replaced by **the archive's path**:

```
-L/opt/homebrew/Cellar/libuv/1.52.1/lib … /opt/homebrew/Cellar/libuv/1.52.1/lib/libuv.a -lpthread -lm
```

**The path, because `-l` cannot be made to mean the archive on macOS.** Apple's `ld` takes a `.dylib`
over a `.a` it finds in the same directory, and Homebrew installs both side by side, so the file
itself is the only spelling that reaches the archive. The same spelling works unchanged on Linux.

`otool -L` is the check. The program above, built with `link = ["libuv"]`:

```
out:
	/usr/lib/libSystem.B.dylib (compatibility version 1.0.0, current version 1359.0.0)
```

### What stays dynamic

**The platform's own libraries are never taken from an archive**, whatever the key says: `libSystem`
on macOS, and `libc`, `libm`, `libpthread`, `libdl` and the C++ runtime everywhere; a `-framework`
is never touched either. Linking one of those statically is not a faster program but a different one: on macOS
`libSystem` is the only supported way into the kernel, and on Linux a static `libc` beside the dynamic
loader is two copies of `malloc`.

A library only `--static` added — a private dependency of the one that was asked for — stays an `-l`
where it has no archive, since nobody named it and it may well be a system library installed without
one.

**Under `"static"`, so does a library the program links directly and nobody named.** The key is
written once over a dozen libraries, and one of them is often the system's own — macOS's `sqlite3`
lives in `/usr/lib` with no archive beside it — so "every library" can only mean *every library that
can be*. Such a library is linked exactly as a dynamic build links it, and `--verbose` says so:

```
static: 'sqlite3' has no 'libsqlite3.a', so -lsqlite3 is linked dynamically — looked in /usr/lib
```

### A library a list names with no archive is refused

A library the program links directly, **named in the list**, with no archive anywhere it was looked
for stops the build, naming the file and the directories:

```
'libuv' is to be linked statically, and there is no 'libuv.a' to link it from — looked in
/opt/homebrew/Cellar/libuv/1.52.1/lib. Install its static archive there, or leave 'libuv' out of
'link' to link it dynamically
```

A build that named a library and quietly got its `.dylib` would be the very program the key exists to
prevent, with nothing to say so. For the same reason a name no `pkg_config` requirement answers to is
refused rather than ignored, since a misspelling would otherwise link dynamically and say nothing:

```
'link' names 'libvu', and no pkg_config requirement in this build is called that — the names are the
ones the manifests write under 'requires.pkg_config', which here are libuv
```

**A name that only a [feature](#features) this build leaves off requires is not a misspelling**, and is
left out rather than refused. The list is written once for every build of the project, and a build
with `--no-default-features` that does not link `lmdb` at all has nothing of it to link statically:

```
link: 'lmdb' is required only under a feature this build leaves off, so there is nothing of it to link
```

Telling the two apart takes the packages behind the features that are off, which this build never
read — so where a name matches nothing, the build is resolved a second time as `--all-features`
would resolve it, and the name is checked against every requirement found there. That is also the
list the refusal offers, so a misspelt `lmbd` is shown `lmdb` among the names whether or not its
feature is on.

And a single name written as a string, which is the likeliest slip:

```
sysl.hocon: 'link = "libuv"' is neither "static" nor "dynamic" — to link one library statically,
name it in a list: 'link = ["libuv"]'
```

`sysl run`'s cache carries the choice, so changing `link` over a tree that did not otherwise move
relinks rather than replaying the other kind of binary.

## Leaving the bounds locations out

A failed bounds check [says what failed and where](/reference/errors/#what-stopping-looks-like),
and the *where* is a `file:line:column` string per check carried in the image. A board short of
flash can drop them:

```hocon
bounds_locations = false
```

The report keeps its values — `index 5 out of bounds for length 3` — and loses only the location;
no location string reaches the module at all. `--no-bounds-locations` on the command line does the
same for one build. The key is `true` or `false` and nothing else, and anything else is refused when
the file is read.

## Leaving the error return trace out

Every failure a `?` hands on [records where it came from](/reference/errors/#where-a-failure-came-from),
at every optimization level. A build that wants none of it — no site strings in the image, no
records on a failing path, nothing put back after a handled one — says so:

```hocon
error_traces = false
```

`main`, `unwrap` and `expect` then report the error alone. `--no-error-traces` on the command line
does the same for one build. Like `bounds_locations`, the key is `true` or `false`, is read from the
root project only, and anything else is refused when the file is read.

## Overflow that traps in every build

A plain integer overflow [stops a debug build and wraps in a release one](/reference/types/#arithmetic-wraps).
A package whose overflow is a fault however it is built says so once:

```hocon
checked_overflow = true
```

Every plain integer `+`, `-`, `*`, unary `-`, compound assignment, `++` and `--` and every written
integer conversion in the package's own files is then checked in every build, exactly as
[`@checked`](/reference/attributes/#checked--integer-overflow-that-traps-in-every-build) checks one
function: the same report, nothing made to wrap that did not, `+%`, `+|` and `T.wrap(n)` keeping
their meaning, and a `const` function of the package refusing a constant whose evaluation overflows.

**Unlike the keys above, a dependency's `checked_overflow` is read, and covers that dependency.** It
is a statement about the package's code rather than about how the consumer's program is built, so a
package that says it keeps its promise inside any program, and its files only: the program using it,
and the other packages it uses, keep the mode's meaning unless they say so too. A root that says it
does not reach a dependency that does not. A file belongs to the package whose root holds it.

The key is `true` or `false` — `false`, the default, leaves overflow to the mode — and anything else
is refused when the file is read.

## A function's stack frame

**`frame_limit` is the most bytes one function's stack frame may take**, and a build in which a
function's frame is larger fails:

```hocon
package {
  name    = "keel"
  version = "0.4.0"
}

frame_limit = 2048
```

```
error: 'deep' needs a stack frame of 65584 bytes, over its limit of 2048 bytes, set by
'frame_limit = 2048' in sysl.hocon — move what makes it large off the stack, onto the heap or into
module storage, or give this function a limit of its own with '@frame_limit(n)' above it
 --> main.sysl:1:1
```

It is the check Linux makes with `-Wframe-larger-than`, and it is made the same way: LLVM lays the
frame out, every function given a limit carries LLVM's `warn-stack-size` attribute, and the report
LLVM makes is the build's error, every function over its limit named at once. A thread, an interrupt
handler or a task on a microcontroller runs on a stack somebody sized by hand, and this is how a
build says which function would not fit before a run finds out. **The frame is the one function's**
— its locals, the registers it saves, what it passes on the stack — and not the frames of what it
calls.

`--frame-limit <bytes>` on the command line holds one build to a limit, and beats the root's key as
`-O` beats `optimization`. `build`, `run`, `test`, `build-lib` and `build-c` all take it.

### Which limit holds a function

The nearest one, in this order:

1. `@frame_limit(n)` above the function, or `@frame_limit(none)` for none
   ([attributes](/reference/attributes/#frame_limitn--the-most-stack-one-call-of-a-function-may-take));
   a closure or nested function takes the mark of the function it is written in;
2. the `frame_limit` key of the package the function is written in — **a dependency's key holds that
   package's functions and no others**, so a package that knows its own code needs more than its
   consumers allow says so once, for itself;
3. the build's own: `--frame-limit`, or else the root project's `frame_limit`, which holds every
   function nothing nearer speaks for — the project's, and every dependency's that names no limit of
   its own.

A function's package is the one it was *written* in: an instance of a generic is held to the limit of
the package that declared the generic, whichever package asked for the instance. **The standard
module's functions are held to none**, being compiled once into an artifact every build shares.

The key is a whole number from 1 to 4294967295, and anything else is refused when the file is read:

```
sysl.hocon: 'frame_limit' takes the most bytes one function's stack frame may take, a whole
number from 1 to 4294967295, and 'big' is not one
```

**The level decides the frame.** `-O0` keeps every local in its own slot, so a frame there can be
many times what it is at `-O1`; a kernel built at `-O0` for debugging is the build most likely to
need the check. Under link-time optimization the frames are laid out by the link, where no linker
reports one, so the program's text is compiled once more without it to an object nothing uses, and
that compile is the one checked.

### The frame of every function

**`--stack-usage <file>` writes a line for every function the build compiles**, largest frame first:
its frame in bytes, `static` where the frame is all it takes or `dynamic` where it grows at run time,
the function as the program names it, and where it was written — the equivalent of Linux's
`make checkstack`, read from what LLVM's `-fstack-usage` writes:

```
sysl build . -O0 --stack-usage frames.txt
```

```
65632	static	deep	main.sysl:1
768	static	sysl_bounds_fail	-
112	static	sysl.bounds.num	-
64	static	sysl.bounds.put	-
16	static	main	-
16	static	main	main.sysl:6
16	static	sysl.trap	-
```

The four columns are separated by tabs, and the place is the file as the build named it. A
generic's instance is named with its arguments (`first[int]`), a closure after the function it is
written in (`load.<closure>`), and what the compiler adds itself — the bounds check's reporter, the
C entry point that calls the program's `main` — by the symbol it is emitted under, with `-` for its
place. An `@export`ed function's entry point is held to the function's limit and reported under
its name, since the optimizer inlines the body into it. A
`run` or `test` asking for the report compiles rather than replaying a kept binary, and a `--lib`
root is compiled into the build rather than linked from its kept artifact, so every frame the report
lists is one this build laid out. **The standard module's precompiled functions are not in it**;
`--no-std-lib` compiles them into the build, and into the report.

A frame is one function's; the stack a call needs is the frames added up the whole way down, which
[`sysl stack`](/getting-started/cli/#stack) prints for each way into a program and
[`@stack(n)`](/reference/attributes/#stack--a-bound-on-the-stack-a-call-needs) holds a function to.

## Linking a freestanding image

A kernel, or a board's firmware, is an ELF image nothing loads: an emulator or a debug probe puts it
at the address its linker script names and jumps to its entry. The three questions a hosted program
leaves to the platform — which linker, what layout, where it starts — are the project's, and it
answers them in the block for the machine they are about:

```hocon
package { name = "keel", version = "0.0.1" }

targets {
  aarch64-freestanding {
    linker_script = "link.ld"
    entry         = "_start"
  }
}
```

With that, `sysl build --target aarch64-freestanding -o keel.elf .` is the whole build — no archive
to link by hand and no flags in the environment.

| key | says | default |
|---|---|---|
| `linker` | the program that links the image: a name, looked for beside the clang the build drives and then on the `PATH`, or a path relative to `sysl.hocon` | `ld.lld` |
| `linker_script` | the script the image is laid out by, relative to `sysl.hocon`; handed over as `-T <script>` | [one generated from the manifests](#a-script-made-from-the-manifests) where a package of the build declares `memory`; otherwise none — the linker's own layout |
| `entry` | the symbol the image starts at; handed over as `--entry`, and required to be defined | the script's `ENTRY` where there is a hand-written script; `main` where there is none, or the script is generated |
| `layout` | which regions of the chip's memory the program's code, data, stacks and heap go in | the first region of a fitting kind |

**A freestanding target never reaches the host's linker, whether or not the block says anything.**
Its image is linked with `-nostdlib` through `ld.lld` (or the `linker` named), so no start file, no
libc and no compiler runtime is on the line; a library is there only because a `@link` directive or a
`pkg_config` block named it. WebAssembly is the exception and keeps its own link: `wasm-ld` has no
script, and a module starts at `main`.

**An image whose block names neither a script nor an entry starts at `main`**, and `main` is
required in the same way a named entry is. The link collects the garbage, and an executable's only
roots are its entry and what a script keeps, so with neither the linker would look for a `_start`
nothing defines and drop every section — an empty image starting at address zero. A function
exported as `main` is that `main`, so the smallest board program needs no block at all:

```sysl build=c target=thumbv6m-freestanding
@no_os

@export("main")
probe_main() -> int = 7
```

`sysl build --target thumbv6m-freestanding -o probe.elf .` writes an image whose entry is `main`;
it is laid out by the linker's own defaults, which say nothing about a board's flash, so an image a
board is to run names its `linker_script` too. Where there is a script and no `entry`, the script's
`ENTRY` decides and the command line names none.

### A feature may set a target's keys again

One program built for two cores of one chip, or for two memory layouts of one board, links by two
scripts from one manifest. **A feature's own `targets` block sets that target block's keys again
while the feature is on**. The two cores are a [choice](#choices-features-of-which-exactly-one-is-on),
because one image is built for one of them:

```hocon
choices {
  core { doc = "which core of the STM32H747 this image runs on", of = [m7, m4], default = m7 }
}

features {
  m7 { targets.thumb-freestanding.linker_script = "m7.ld" }
  m4 {
    targets.thumb-freestanding {
      linker_script = "m4.ld"
      entry         = "m4_reset"
    }
  }
}
```

`sysl build --target thumb-freestanding --features m4 .` links by `m4.ld` and starts at `m4_reset`;
`--features m7`, or no feature at all, links by `m7.ld`. A feature's block sets only what it names,
and the top-level `targets.<t>` block's own keys stand for every key no enabled feature sets.

A feature's target block may set **every key a target block takes**: `triple`, `linker`,
`linker_script`, `entry`, `layout`, `capabilities` and `codegen` (a capability or a code generation
setting each counting as one key, and a `layout` replacing the target block's whole). What it may not
do is be ambiguous:

- **two enabled features that set the same key are refused**, naming both, since the build would be
  told two things about one link:

  ```text
  the features 'm7' and 'm4' are both on, and both set 'targets.thumb-freestanding.linker_script' —
  'features.m7.targets.thumb-freestanding' and 'features.m4.targets.thumb-freestanding' would each
  lay out the same key, so turn one of the two off, make them a 'choices' group, or set the key in
  only one of them
  ```

  Only the block for the machine being built is held to this, so `sysl test`, which turns every
  feature on and builds for the host, is not refused over a board's block;
- **a feature that is not declared cannot be configured**, because the feature block *is* the
  declaration: there is no target block that names a feature from outside.

As with the top-level target block, **only the root project's feature blocks apply**, and a
dependency whose feature sets a linker, script, entry or layout is refused as its target block would be.

**The 0.4.0 spelling, `targets.<t>.features.<f> { … }`, is refused** with the block rewritten the new
way round. A key written in `features.<f>.targets.<t>` that this
sysl does not know is warned about and ignored, as in a top-level target block.

### A script made from the manifests

A hand-written script restates the chip's memory map, which is a fact about the chip, and the stack
sizes, which are facts about the program — and when the program's options change, the script does not
follow. **Where a package of the build declares `memory` and the root names no `linker_script`, `sysl
build` writes the script itself**, to `.sysl/out/<target>/link.ld`, at every build. It is a build
output like the [config header](#the-config-header): never written beside the sources, and keyed in the
run cache with the manifests and options it is made from.

**The chip's memory comes from whichever package knows the chip**, and where the program goes in it is
the root's:

```hocon
// pico2-board/sysl.hocon
package { name = "pico2-board", version = "0.1.0" }

memory {
  flash     { origin = 0x1000_0000, length = "option:flash_bytes", kind = rom }
  sram      { origin = 0x2000_0000, length = 512K, kind = ram, tags = [dma] }
  scratch_x { origin = 0x2008_0000, length = 4K,   kind = ram, tags = [core0] }
  scratch_y { origin = 0x2008_1000, length = 4K,   kind = ram, tags = [core1] }
}
sections {
  image_def { contents = [".embedded_block"], region = flash, first = true, keep = true }
}
options { flash_bytes { type = usize, default = 4194304 } }
```

```hocon
// the application's sysl.hocon
package { name = "blink", version = "0.1.0" }
dependencies { board { git = "github.com/sysl-lang/pico2-board", version = "0.1.0" } }

targets {
  thumb-freestanding {
    layout { code = flash, data = sram }
  }
}
```

`sysl build --target thumb-freestanding -o blink.elf .` links by a script holding the four regions,
the IMAGE_DEF at the start of flash, the vector table after it, `.data` stored in flash and run in
SRAM, and a stack of 4K.

| block | where | says |
|---|---|---|
| `memory { <region> { origin, length, kind, tags } }` | any package, or the root | the chip's regions: where each starts, how long it is, `kind = rom` (what the image is stored in) or `kind = ram` (what it runs in), and the tags a section may ask for |
| `sections { <name> { contents, region \| wants, zero \| load \| noload, keep, first, align } }` | any package, or an enabled feature of one | a section of its own: the input sections it gathers, the region it goes in or the tag it wants, and what start-up does with it |
| `symbols { <name> = <generated> }` | any package | the names a vendor's start-up expects, each one of the script's own |
| `targets.<t>.layout { code, data, stack, heap, place }` | the root, or an enabled feature of it | which region the program's code, its data, its stacks and its heap go in, and where a section of a package's is moved to |

**A size or an address is a number or one whole option.** A number is decimal, `0x`, `0b` or `0o`,
with underscores between digits as in sysl, and a `K` or `M` after it (binary). `"option:flash_bytes"`
is an option of the package that wrote it and `"option:kernel.stack_bytes"` one of its dependency
`kernel`'s, at the value the build settled on — so a consumer's `options = { flash_bytes = 2097152 }`
moves the end of flash, and `cores = 2` on a kernel sizes both the kernel's tables and its stacks from
one value. There is no arithmetic in a manifest.

**The layout.** Each key left out takes the first region of a fitting kind, in the order the manifests
declare them (the root's, then each package's): `code` a `rom` region, `data`, `stack` and `heap` a
`ram` one. A stack and a heap are written as a region, or as a block:

```hocon
layout {
  code  = flash
  data  = dtcm
  stack { region = dtcm, bytes = "option:kernel.stack_bytes", per_core = "option:kernel.cores" }
  heap  { region = ram_d1, bytes = rest }
  place { tinyusb_dma = ram_d2 }
}
```

A stack with no `bytes` is 4K, and one with no `per_core` is one core's. A heap is there only where
the layout names one, and `bytes = rest` (or a heap written as its region alone) runs from what the
region already holds to its end. A layout is the program's: a dependency that names one is refused,
as one naming a `linker_script` is.

**A section a package places** names the input sections it gathers — the ones `@section` and C's
`section` attribute put things in — and either the `region` it goes in or the tag it `wants`, which
takes the first region carrying the tag. In a `ram` region it says what start-up does with it, exactly
one of `zero = true` (cleared), `load = true` (its values copied from the image) or `noload = true`
(left as a warm reset found it); in a `rom` region it says none of them. `first = true` puts it at
the start of its region, `keep = true` keeps it from the linker's collection, and `align` is the
boundary it starts on. TinyUSB on an STM32H7 is the case tags exist for: the OTG controllers' DMA
cannot reach DTCM, so the package's `stm32h7` feature asks for any region tagged `dma` without knowing
which board it is on:

```hocon
features {
  stm32h7 {
    sections { tinyusb_dma { contents = [".sysl.tinyusb.dma"], wants = dma, zero = true, align = 32 } }
  }
}
```

**A declaration placed by `@section` and referenced by nothing is kept**, so the IMAGE_DEF the boot ROM
looks for is a `val` of the board package, in a module nothing imports:

```sysl build=c target=thumb-freestanding
@no_os

// The minimal Arm secure executable IMAGE_DEF the RP2350 datasheet gives (§ 5.9.5).
@section(".embedded_block")
val image_def: [5]u32 = [0xffffded3, 0x10210142, 0x000001ff, 0x00000000, 0xab123579]
```

#### What the script holds

In this order: each `first` section at the start of its region; the vector table (`.vectors`,
`.isr_vector`, kept) first in `code`; `.text`, ending with the copy table and the zero table;
the sections placed in `rom` regions; `.rodata`; the thread-local template (`.tdata`, `.tbss`) and the
[`@per_cpu`](/reference/attributes/#per_cpu--one-copy-per-processor-core) image (`.percpu`), which are read and never written, in `code`; `.data`,
run in `data` and stored in `code` unless the two are one region; the sections placed in RAM; `.bss`
and `.noinit`; the stacks, core 0's lowest; the unwinding tables; and the heap, last in its region.

**The start-up symbols are sysl's**: `__sysl_<section>_start` and `_end` around every section, and
`__sysl_<section>_load` where one is stored somewhere other than where it runs; `__sysl_stack_top`
(core 0's) and `__sysl_stack_top_<n>` for each core; `__sysl_heap_start` and `_end`; and the two tables,
`__sysl_copy_table` (a load address, a start and an end per section) and `__sysl_zero_table` (a start
and an end), each ending at its `_end`, in words of the target's pointer width. A `symbols` entry
names a vendor's symbol and the generated one it is — `_estack = stack_top` is `_estack` for
`__sysl_stack_top` — and is defined where something refers to it. A board's start-up is then one loop
over each table, however many regions the program uses:

```sysl build=c target=thumb-freestanding
@no_os

import sysl.raw.ptr_cast

// The two tables the generated script lays out, each ending at its `_end`.
extern "__sysl_copy_table" copy_table: u32
extern "__sysl_copy_table_end" copy_table_end: u32
extern "__sysl_zero_table" zero_table: u32
extern "__sysl_zero_table_end" zero_table_end: u32

private word(at: usize) -> u32
    val p: *u32 = ptr_cast(at)
    *p

private put(at: usize, v: u32)
    val p: *u32 = ptr_cast(at)
    *p = v

// Copies every section stored somewhere other than where it runs, then clears every one start-up
// zeroes.
@export("sysl_start_up")
start_up()
    var row = usize(&copy_table)

    while row < usize(&copy_table_end)
        val (load, start, end_at) = (usize(word(row)), usize(word(row + 4)), usize(word(row + 8)))

        for i in 0..<((end_at - start) / 4)
            put(start + i * 4, word(load + i * 4))

        row += 12

    row = usize(&zero_table)

    while row < usize(&zero_table_end)
        val (start, end_at) = (usize(word(row)), usize(word(row + 4)))

        for i in 0..<((end_at - start) / 4)
            put(start + i * 4, 0)

        row += 8
end start_up
```

**The script uses only what GNU ld and lld both implement** — `MEMORY`, `SECTIONS`, `> region AT>
region`, `KEEP`, `ALIGN`, `NOLOAD`, `PROVIDE` and `LONG` or `QUAD` — so `linker = "arm-none-eabi-ld"`
links it as `ld.lld` does, every symbol at the same address but the end of `.ARM.exidx`, which lld
writes one entry longer. The generated script starts the image at the target block's `entry`, or at
`main`.

#### What a script refuses

Before anything is linked, a layout or a section naming a region nothing declares, two regions that
overlap, one region or one section declared by two packages, a section wanting a tag no region carries,
two `first` sections in one region, an input section two rules would gather (one the script's own
rules already gather, `.text.boot` among them, included), stacks or a heap larger than their region,
an option that does not exist, belongs to a feature that is off, or is not an integer, and a `symbols`
entry naming a symbol the script does not define are each refused, naming the key. So is a key
misspelled inside one of the blocks:

```text
'memory.ram.orgin' is not something a memory region says — it takes 'origin', 'length', 'kind' and 'tags'
```

**A section nothing gathers is refused at the link, never left to the linker's orphan placement.** A
`@section` the program writes is refused at its declaration, naming the module that wrote it:

```text
error: 'extra.fast' is placed in '.ramfunc' by '@section', and the generated linker script has no rule
that gathers it — a section no 'sections' entry claims would be left to the linker's orphan placement.
Give it a 'sections' entry, as 'sections { x { contents = [".ramfunc"], region = <region> } }', or use
one the script already has: '.vectors', '.text', '.rodata', …
```

and one that C or an assembler's `.section` made is refused once the image is read back, which is how
TinyUSB's buffers are caught on a build that leaves its `stm32h7` feature off.

**A region too small for what the build puts in it is reported in the manifest's terms.** The build
links again with every region widened, reads the sections and symbols of the image that link wrote, and
says what each overflowing region was asked to hold, with the option or the line that sized each piece;
the linker's own words follow. The measured image is the same whichever linker wrote it, so the report
is too:

```text
error: the region 'dtcm' (128 KiB, stm32h7-board) is 8,192 bytes too small for what this build puts in
it — data and stack, as layout.data and layout.stack say. The largest:
        65,536  ucHeap                     (freertos heap_bytes = 65536, set by this project)
        32,768  stack, core 0              (layout.stack)
        24,576  big                        (main.sysl:9)
        16,384  frame                      (main.sysl:7)
  move one with layout.data = ram_d1, or place a section of your own with @section
```

#### Seeing it, and writing your own

`sysl build --emit link` writes the script and prints its path (`--emit all` adds every config header),
and the build still runs, so what is shown is what was used; `-v` names the script every link uses.
**A `linker_script` in the root's target block, or in an enabled feature's, means none is generated**:
the memory a board package declares is then the hand-written script's business, which is the escape
hatch for a layout the grammar cannot say. A hosted build and a WebAssembly one are never given one.

### When the image has a `main`

A program's `main` is where its computed module storage is filled, its top-level statements run and
a declared `main` is called. **A freestanding image gets no `main` exactly when its block names an
`entry` other than `main` and there is nothing for one to do** — no top-level statement, no declared
`main`, and no module `val` computed at run time. A kernel whose entry is an assembly `_start` and
whose code is all functions links with nothing it never calls.

Where there *is* something to do, `main` is emitted whatever the entry is, and calling it is the
entry's job — a `_start` that sets the stack up and branches to `main` is the ordinary shape of a C
runtime's start file.

**Emitting `main` is not running it, and computed storage is where the difference is silent.** A
module `val` whose initializer does not fold — a table of function addresses, a call, a constructor
of a `new` type — is filled by the first stores in `main`. On an image whose `entry` is a symbol of
its own, the storage counts as filled only where something will run `main`: the program has
top-level statements or a declared `main` (calling it is then the entry's job), or a module-level
`asm` block names `main`, as a start file branching to it does. Otherwise nothing fills it, and
every way into the image — the entry itself where sysl defines it, an `@export`, a function a
`@section` or a calling convention places — that reaches such storage is refused, naming the entry:

```
'kstart' starts the image and reaches 'tables.N', which is module storage an initializer fills before the program's own statements run. 'main' is what fills it, and this image starts at 'kstart' ('targets.aarch64-freestanding.entry'), which never calls 'main' — so the function would read whatever the image left. Build the value where it is used instead: a local, a struct built once and handed to what reads it, or, for a table of functions, a 'match' that dispatches on the index; or make the initializer constant data, which is laid straight into the image
```

Storage that folds — literals, a struct over constants — is laid into the image and never asks;
computed storage nothing reaches is left alone. It is the same rule `build-c` holds a freestanding
archive to, which has no `main` of its own to fill it — except a C runtime's, whose start file fills
it by calling `sysl_init_modules` (below).

### A runtime written in sysl calls `main` through an `extern`

The entry's job of calling `main` need not be assembly. On an image whose block names an `entry`
other than `main`, an `extern` may name `main`, and the runtime calls the program through it as a C
start file does — passing the argument count and vector, and handing the answer to whatever ends the
program:

```hocon
targets {
  aarch64-freestanding {
    linker_script = "user.ld"
    entry         = "_start"
  }
}
```

```sysl
extern "main" program_main(argc: int, argv: **u8) -> int

@export("keel_start")
keel_start(argc: int, argv: **u8) -> never = exit(program_main(argc, argv))
```

`_start` (a few lines of module-level `asm` setting `x0` and `x1` from the stack) branches to
`keel_start`, and the call reaches the `main` this program defines: nothing is declared beside it,
and the call is enough to make the image carry a `main` and to count its computed storage as filled.

**On an image, `main` is emitted at C's signature whatever the program declared**, so the `extern` is
declared at it too — an `int` count (32 bits, signed), a pointer, an `int` answer (a measured `c type`
such as `c_int` reads as what it measures). Anything else would read arguments nobody passed, and is
refused:

```
'main' is defined at C's signature, '(int, **byte) -> int' — the argument count and the argument vector — so an 'extern' naming it takes those, where this one is '() -> int'
```

**In a `build-c` archive naming an `entry`, `main` is the C program's, and C accepts three shapes of
it**: `int main(void)`, `int main(int, char **)` and `int main(int, char **, char **)`, the last
taking the environment that every Unix start file passes beside the vector. The `extern` takes
whichever the program was written with — `() -> int`, `(argc: int, argv: **u8) -> int` or
`(argc: int, argv: **u8, envp: **u8) -> int` — and any other shape is refused, naming all three:

```
'main' is C's, and C accepts three signatures for it — '() -> int', '(int, **byte) -> int' and '(int, **byte, **byte) -> int', the argument count, the argument vector and the environment — so an 'extern' naming it takes one of those, where this one is '(int) -> int'
```

Everywhere else the name stays the platform's. A hosted program is started at `main` by its C
runtime, so the `extern` is refused where it is written:

```sysl
extern "main" again(argc: int, argv: **u8) -> int
```

```error
'main' is where the platform starts this program, so an 'extern' may not name that symbol
```

and a bare image that names no entry, or names `main` itself, starts there, so a call to it is
refused too:

```sysl target=aarch64-freestanding
extern "main" program_main(argc: int, argv: **u8) -> int

@export("kstart")
kstart() -> int = program_main(0, null)
```

```error
an 'extern' may name 'main' only on an image that starts somewhere else, whose entry calls it — and this image names no entry of its own ('targets.aarch64-freestanding.entry'), so 'main' is where it starts
```

An `extern` *variable* at `main`'s symbol is refused on every target, storage never being an entry.

### A C runtime written in sysl calls the C program's `main`

An archive `build-c` writes is ordinarily a library a C program calls into, and the program's `main`
is none of its business. **A C runtime is the exception** — the crt0 a C program is linked against,
whose `_start` sets the machine up and calls the program's `main(argc, argv)`. The archive says it is
one the way an image does, by naming the symbol it starts at:

```hocon
targets {
  aarch64-freestanding {
    entry = "_start"
  }
}
```

Then an `extern` may name `main`, and it declares the C program's — the archive defines none, and the
link finds the one the C program brings. The signature is held to C's, as above:

```sysl
extern "main" program_main(argc: int, argv: **u8) -> int
extern halt(code: int) -> never

@export("libc_start")
libc_start(argc: int, argv: **u8) -> never = halt(program_main(argc, argv))
```

`_start` is a few lines of module-level `asm` that set the stack and branch to `libc_start`; module
`asm` and an `@export` are never pruned, so both are in the archive, and the linker pulls them in
because the image's entry names `_start`. Only `entry` is read for an archive — `linker` and
`linker_script` are the C program's link's to say.

**An image `sysl build` links itself keeps only what its `entry` reaches.** Its text is compiled a
section per function and the link collects the garbage, so an `@export` nothing reached from the
entry calls is dropped there — the archive keeps it, the image does not — and with it any
thread-local storage only it touched. An export an image must keep anyway takes a `@section`, which
marks it for the linker (see [attributes](/reference/attributes/)).

An archive naming no entry, or naming `main`, is refused, with the way to declare it:

```
an 'extern' may name 'main' in an archive only where the archive is the C program's runtime, whose entry calls it — and this archive names no entry other than 'main', so 'main' is the C program's and nothing here starts before it. A C runtime says so with 'targets.aarch64-freestanding.entry' in its sysl.hocon, naming the symbol it starts at
```

### A C runtime fills its storage by calling `sysl_init_modules`

A runtime has state of its own to set up before the C program runs — a heap's arena, a stream's
buffer — and module storage computed at run time is where sysl keeps it. A program's `main` fills that
storage and a hosted archive's constructor does; a freestanding machine has neither a `main` of the
archive's nor a loader to walk a constructor list. **So an archive naming an `entry` defines one more
function, `sysl_init_modules`, which fills every computed `val` the archive carries, in the order a
`main` would, and its start file calls it before the C program's `main`.** It takes nothing and answers
nothing, and it is defined whether or not anything needs filling, so a start file may always call it.

The call is made the way `main` is called — through an `extern` naming the symbol, which the archive's
own definition answers:

```sysl
extern "main" program_main(argc: int, argv: **u8) -> int
extern "sysl_init_modules" init_modules()
extern halt(code: int) -> never

private sum_to(n: int) -> int
    var total = 0

    for i in 0..<n
        total += i

    total

val base: int = sum_to(3)

@export("libc_start")
libc_start(argc: int, argv: **u8) -> never
    init_modules()
    halt(program_main(argc, argv) * 10 + base)
```

or from the start file's `asm`, as a `bl sysl_init_modules` ahead of its branch to `libc_start`.
**Either one is what lets an export read the storage**: an export reaching computed storage is
accepted in an archive whose start file calls `sysl_init_modules`, and refused, with the name to call,
in one that never does:

```
'libc_start' is exported and reaches 'base', which is module storage an initializer fills before the program's own statements run. This archive is a C runtime ('targets.aarch64-freestanding.entry'), and 'sysl_init_modules' is what fills it — but nothing here calls it, so the function would read whatever the image left. Call it from the start file before the C program's 'main' — a 'bl sysl_init_modules' in its 'asm', or a call through an 'extern' naming it
```

An archive naming no entry is a library the C program calls into and still has nobody to fill its
storage, so it is refused as before.

**What the compiler can see is that the call is made, not when.** The storage reads as the image left
it — zero, where the start file cleared `.bss` — until `sysl_init_modules` returns, so the start file
calls it after the stack is set and `.bss` is cleared (clearing it afterwards would wipe what it
wrote), and before anything that reads the storage: the runtime's own code ahead of the call, and an
interrupt handler enabled before it, read zeros. Calling it twice fills the storage twice, taking a
second count of every reference among it.

Why a function the start file calls rather than the ELF `.init_array` a C runtime walks: the call is
something the compiler can check, so the archive that forgets it is refused rather than reading zeros;
and walking `.init_array` needs the linker script to keep the section and define its bounds, which is
the C program's link's to say rather than the archive's.

Everywhere else nothing defines the symbol, and an `extern` naming it is refused where it is written —
in a program, whose storage `main` fills:

```sysl
extern "sysl_init_modules" init_modules()

init_modules()
```

```error
'sysl_init_modules' is defined only in a C runtime's archive — a 'build-c' archive for a freestanding machine whose sysl.hocon names the symbol it starts at — and this program's storage is filled by 'main'
```

and at any signature but `() -> unit`.

### What is refused

- **The keys in a dependency.** How an image is linked is the program's own to say; a library's
  script would be laid over a program it never saw. Only the root project's `sysl.hocon` may name
  them, and a dependency or `--lib` root that does is refused, naming the package and the key.
- **The keys for a hosted target, or WebAssembly**, when that is the machine being built — a hosted
  program is linked by the platform's own linker and started at `main` by its C runtime. A block for a
  machine the build is not for is not consulted, so a kernel can keep its image block beside a host
  target it runs its tests on.
- **A script, or a linker named by path, that is not there** — refused before anything is compiled,
  naming the key and the file it looked for.
- **An entry nothing defines.** `--entry` alone only warns and links an image that starts at address
  zero, so the symbol is required as well; the refusal names `targets.<machine>.entry` above the
  linker's own line.
- **A value that is not a non-empty string**, and an `entry` holding a space, a comma or `=`, when the
  file is read.
- **Computed module storage read from an image whose entry never runs `main`**, or from a C
  runtime's archive whose start file never calls `sysl_init_modules` — described above.
- **An `extern` naming `sysl_init_modules` anywhere but a C runtime's archive**, or at a signature
  other than `() -> unit` — described above.
- **An `extern` naming `main` where nothing else starts the image**, or at a signature other than
  C's `main` — described above.
## What the generated code may use of the machine

A kernel wants two things a program does not: code that never touches the floating-point and SIMD
registers — so exception entry and a context switch need not save that file, and code that runs before
the unit is switched on cannot trap on it — and code whose every access is aligned, since with the MMU
off all memory is Device memory and an unaligned access faults. The `codegen` block says so:

```hocon
codegen {
  general_regs_only = true
  strict_align      = true
}
```

They are clang's `-mgeneral-regs-only` and `-mstrict-align`, and they reach **every** place code is
generated for the build: the LLVM text's function attributes (`emit-llvm` shows
`"target-features"="+strict-align,-fp-armv8,-neon"` on aarch64), every clang that compiles that text,
a package's carried C and a `c const` probe, and the standard module, which is compiled under the same
settings and kept in a cache directory of its own (its name ends `-gro`, `-sa` or `-gro-sa`).
`--general-regs-only` and `--strict-align` turn a setting on for one build; nothing on the command
line turns one off.

The block may also be written inside a [`targets`](#capabilities) entry, where it layers over the
project's as `capabilities` does — useful when the same tree is tested on the host and built for a
board:

```hocon
targets {
  aarch64-freestanding {
    codegen {
      general_regs_only = true
      strict_align      = true
    }
  }
}
```

### A processor's extensions

A row names an architecture, and the code generated for it uses only what that architecture
guarantees. `aarch64-freestanding` is Armv8.0, so every atomic read-modify-write is a
load-exclusive/store-exclusive loop — even on a core that has Armv8.1's LSE instructions and could do
it in one `ldadd`. A project whose cores all have more says which, in the same block:

```hocon
codegen {
  extensions = ["lse", "rcpc"]
}
```

Each name is the extension as LLVM names the feature — `lse`, `rcpc`, `crc` on AArch64, `popcnt` or
`bmi2` on x86_64, `zbb` on RISC-V — and it reaches the same places the settings do: the function
attributes (`"target-features"="+lse,+rcpc"` on aarch64 and x86_64), every clang line, the standard
module's artifact (whose directory name ends `-ext+lse+rcpc`) and the run cache. A target's own list
**replaces** the project's for that machine, and an empty one, `extensions = []`, takes them away.
**It is a list rather than a setting per extension** because the set of extensions is the back end's
and moves with every LLVM release; the compiler asks the clang that will build the program whether it
knows each name, once per build, and refuses one it does not — clang itself would only warn and build
without it:

```text
error: 'codegen.extensions' names 'lsee', which the aarch64 back end does not know — an extension is
spelled as LLVM spells the feature ('lse' or 'rcpc' on AArch64, 'popcnt' on x86_64, 'zbb' on RISC-V)
```

A name is written alone: `"+lse"` is refused, every entry being an extension the code may use, and so
is `"lse,rcpc"`, one entry naming two. Turning the processor's own features *off* is not this list's
job — `general_regs_only` is. Where both are given, `general_regs_only` wins: an extension that brings
the SIMD registers with it is closed again. A machine whose code LLVM does not generate (`craft`)
refuses the list.

### Only the root project's block applies

What registers an image may touch is a property of the whole image, so a dependency cannot turn them
back on under its consumer, and its own `codegen` block is ignored, as its `optimization` is.

### What each machine does with it

| | `general_regs_only` | `strict_align` |
|---|---|---|
| aarch64 (every system) | no FP/SIMD register: `-fp-armv8,-neon` | `+strict-align` |
| x86_64 | no x87, MMX or SSE register | refused — x86 has no strict mode |
| Thumb | refused — build for a row with no unit | `-mno-unaligned-access` |
| RISC-V | refused — the F and D extensions are the triple's ABI | `-mstrict-align` |
| wasm32 | refused | refused |

`extensions` applies on every machine whose code LLVM generates, as `-target-feature` on each clang
line and, on aarch64 and x86_64, in the function attribute too.

A setting a machine has no meaning for is **refused**, before anything is built, rather than
dropped. On Thumb the floating-point unit is part of the calling convention the row names, so turning
it off is a different machine — and the registry has it: `thumb-freestanding-soft` and
`thumbv6m-freestanding` already never touch a floating-point register.

### A float under `general_regs_only` is refused

With the unit's features off, LLVM does not complain: it quietly moves every float to the soft-float
convention, a multiply becomes a call to `__muldf3`, and the image fails to link or links against code
built for the other convention. So the compiler refuses instead, once per function, at its signature
where a parameter or the result is a float and otherwise at the first floating expression in its body:

```text
error: 'scale' computes with 'real' here, and this build keeps to the general-purpose registers
('codegen.general_regs_only' in sysl.hocon, or '--general-regs-only') — a floating-point value has
no register to live in. Compute in integers or fixed point, or build without the setting
 --> main.sysl:3:13
  |
3 |     val x = real(n) * 1.5
  |             ^^^^^^^^^^^^^
```

Every function the build emits is asked, the standard module's included. A struct that merely holds a
float and is copied whole is not a float use; reading the field out is.

## Capabilities

**Whether the machine has a heap, an operating system, POSIX or a C library is a project engineering
decision, and this is where it is stated.** The compiler's registry of targets deliberately carries no
capabilities: a target's ABI is measured and its capabilities are policy, so the ABI is the registry's
and the policy is yours.

```hocon
capabilities { heap = false }
```

That is the project's own statement and it applies to **every** target the project builds for. A
capability the file does not mention is provided — the prior is that a machine can do everything,
which is what every build had before there was a file to say otherwise, so what a config records is
what a machine *cannot* do. The one exception is `libc` on a freestanding target, which the file
grants rather than takes away ([below](#libc-the-one-a-freestanding-target-starts-without)).

**A target block layers over it, per capability, for the one machine that differs:**

```hocon
capabilities { heap = false }

targets {
  default = "thumbv7em-freestanding"
  aarch64-macos { capabilities { heap = true } }
}
```

Only the capabilities a target block names are overridden; everything else still comes from the
project's own block. Writing the statement only inside target blocks — which was once the only place
it could go — keys it to a machine's name, so a project building for three targets says it three
times and cannot say it at all for a target the registry already has without a block that reads as
redefining the machine.

### `capabilities` against `requires`

The two blocks point in opposite directions and neither substitutes for the other:

| block | says | about |
|---|---|---|
| `capabilities` | this machine **has** these | the target being built for |
| `requires` | this package **cannot be built without** these | the host it needs |

`requires { heap = true }` buys one clean error when the package is built for a machine without one,
instead of an error at every `&T`. A `false` there says nothing — a package does not need a facility
*not* to exist — and is refused rather than quietly dropped, naming the two places that do mean it.

### `heap`, and the module's own `@no_alloc`

The capability is `heap`, a **facility** the machine either has or has not. A module's promise that
its own code does not use one is spelled [`@no_alloc`](/reference/modules/#capabilities-are-a-module-property),
a **conduct**. They are two words because they are two statements, and each is refused where the other
belongs.

For compatibility with packages already published, `alloc` is still accepted in this file and read as
`heap`. Write `heap`.

### `libc`, the one a freestanding target starts without

The fourth capability is **a C library under the program**, and it is the exception to the prior
above: a hosted target has one, and a freestanding target does **not** until the file grants it.
Whether a board has one is the build's business, not the triple's — a Pico SDK build links newlib, as
Zephyr and FreeRTOS builds link theirs, while a bare image links nothing — so the project says so:

```hocon
targets {
  thumb-freestanding-softfp { capabilities { libc = true } }
}
```

What it makes legal is **C's own functions** and nothing more. Text needs no C library either way:
every [formatted string](/reference/strings/) specifier, and every integer and float written or read,
is rendered in sysl. What it does decide is storage aligned beyond what `malloc` promises under
libc's pair: where `libc` stands it comes from `posix_memalign` and goes back to `free`; where it
does not, the program names a heap of its own, which is handed every block's boundary.

**It is not an operating system, and it is not POSIX.** The three say different things: `os` is a
machine with an environment to hand a program (files, variables, processes), `posix` is that
environment behaving as POSIX says, and `libc` is a library of C functions to link against. newlib's
`read` and `fopen` are stubs a board answers, not a filesystem, so a program reaching
[`sysl.fs`](/library/fs/) or reading a descriptor through [`sysl.io`](/library/io/) still answers
their hooks with its own `@export`s, `libc` granted or not — the refusal says so where it was.

**A module that calls C by symbol requires `libc`**, and so does a declaration — `@needs(libc)` on
an `extern`. A program reaching one on a freestanding target is refused at the reference, before any
C, rather than at the link:

```sysl target=aarch64-freestanding
@needs(libc)
extern "strlen" c_strlen(s: *u8) -> usize

@export("count")
count(s: *u8) -> usize = c_strlen(s)
```

```error
which needs 'libc', and 'aarch64-freestanding' does not provide it — a freestanding target starts without a C library, so either this reference cannot be made on this machine or 'sysl.hocon' grants one with 'capabilities { libc = true }'
```

**Every module under `sysl.posix` requires `posix` and `libc` together, and the pair is a POSIX
system's own C library** — `nanosleep`, `pthread_create`, `tcsetattr` and `getentropy` to link, and
the C a `sysl.posix` module carries under its `__posix__` directory, which is compiled for a POSIX
operating system and nowhere else. A board's newlib is a C library and a kernel answering hooks is
POSIX's behaviour, and neither is that. So a module requiring both is refused on any machine that is
not a POSIX operating system however its manifest is written — `libc = true` granted or not — at the
reference, rather than at a link naming a symbol no line of the program contains:

```sysl target=aarch64-freestanding
import sysl.posix.time.nanosleep

@export("tick")
tick() -> long = nanosleep(1000)
```

```error
this reaches 'sysl.posix.time', which requires 'posix' and 'libc', and 'aarch64-freestanding' is not a POSIX operating system
```

The waiting, the clocks and the terminal modes a board wants are [`sysl.time`](/library/time/)'s and
[`sysl.tty`](/library/term/)'s, which go through hooks the board answers.

**The modules whose every call goes through a hook require only what the hooks are about** — the
answer underneath is the one that may need a C library, and a kernel answering them needs none:

| module | requires | its hosted answer requires |
|---|---|---|
| `sysl.fs`, `sysl.env`, `sysl.signal`, `sysl.net` | `os` | `os, libc` (`sysl.fs`, `sysl.env`); `posix, libc` (`sysl.signal`, `sysl.net`) |
| `sysl.process` | `posix` | `posix, libc` |
| `sysl.tty` | `os` | `os, libc` |
| `sysl.io` | nothing | `libc` |
| `sysl.time` | nothing — its clocks and `sleep` are seams | `posix, libc` (`sysl.posix.time`) |
| `sysl.posix.time`, `.tty`, `.threads`, `.rand` | `posix, libc` | — |

So a bare program answering `sysl.env`'s or `sysl.process`'s hooks builds with no C library, and the
library's own hosted answer is taken only where `libc` stands. A program's own module may state it
too, `@requires(libc)` on a file or `@needs(libc)` on an `extern`; there is no `@no_libc`, a module
that calls no C saying nothing. Like the others it is part of the run cache's key.

## One heap, and the package that names it

Having a heap is one question; **which** heap is another. A program allocates through one pair of C
functions, and a package that brings its own says which:

```hocon
allocator {
  alloc = "pvPortMalloc"
  free  = "vPortFree"
}
```

Saying it settles the pair for the whole program, not for the package that said it. Every allocation
the compilation emits calls that pair — a string concatenation, a `Buf` growing, a box the reference
counter builds, a closure's captures, a task's frame — and every release gives the storage back to it.
Declare nothing anywhere and the pair is libc's `malloc` and `free`, which is what a program depending
on nothing that says otherwise gets.

**A pair the manifest names is told every block's size and boundary, on both calls:**

```
alloc(size: usize, align: usize) -> *u8
free(p: *u8, size: usize, align: usize)
```

`alloc` answers `size` bytes beginning on `align` — a power of two, never less than the machine's
word — or null, which stops the program at the allocation. `free` is handed back exactly the `size`
and `align` the block was taken with, so a heap that keeps no headers of its own (a slab, an arena, a
pool of fixed sizes, a C API shaped `free(ptr, size, align)`) is the pair as it stands. libc's pair is
called as libc declares it, `malloc(size)` and `free(p)`.

A program writing the pair itself writes it in that shape, and one of another shape is refused at its
definition rather than handed arguments it does not take:

```
'my_free' is exported as 'my_free', the half of the program's heap giving back every block, which is
called as 'free(p: *u8, size: usize, align: usize)' — told the size and boundary the block was taken
with. This one takes 1 parameter, so its arguments would not be the ones it is passed
```

**The manifest is all a program needs.** The module that defines a pair written in sysl is part of
every program the pair is settled for, whether or not anything imports it: a dependency, a dependency
of a dependency, a `--lib` root or the program's own package may hold it, and depending on the package
is what puts its heap in the program. What the pair calls comes with it, the storage it reads is filled
before any other module's, so an initializer may allocate, and what its module requires is asked of the
machine as for a module the program imports:

```
'pool_alloc' is a half of the program's heap, and 'pool.heap', which defines it, requires 'os', and
'thumbv7em-freestanding' does not provide it
```

A program that allocates nothing still has the pair, for the linker to drop; a machine whose
manifest says `heap = false` has nothing to call it and gets none. A pair defined in C, or by the C
library, is the linker's to find as it always was, and two modules defining the same half are refused as
[two suppliers of one symbol](/reference/ffi/#a-module-may-supply-another-modules-extern) are.

Counting proves it: a pair that records each block it hands out and checks every free against the
record sees every free match, whether the program is a program, a `build-c` archive or a `--shared`
library a C host links. `SYSL_COUNT_ALLOCS=1` builds a program on such a pair of the compiler's own,
which stops a program whose free names another size or boundary than its allocation did.

**It is the program's pair rather than the package's, because there is one heap.** Ownership is
settled by reference count, so which code frees a thing is not knowable when a package is written: a
`Buf` filled inside an RTOS package and handed back is freed by the application, and one built by the
application and passed in is freed by the package. Two allocators would make every one of those
crossings a heap boundary that no signature marks.

A package declares it rather than a target, and that is deliberate. The obvious alternative is a
target fact — the machine knows it is a Cortex-M — and it does not survive contact: `thumbv7em` does
not imply FreeRTOS, two RTOSes on one chip want different pairs, and a bare-metal program on that chip
wants libc's. What knows the answer is the package carrying the heap.

### Two that disagree, and two that agree

Two packages naming different pairs is refused when the dependency graph is resolved:

```
two packages name different allocators, and a program has one heap — 'freertos' names
pvPortMalloc / vPortFree; 'arena' names arena_alloc / arena_free. Drop one of the
declarations, or depend on only one of them
```

Refused there rather than at the link, because the link will not refuse it: both symbols resolve, the
program builds, and it hands one allocator's storage to the other's `free` at run time.

Two packages naming the **same** pair unify to it. That is the ordinary case rather than a coincidence
— a kernel package and a driver built on it both name the kernel's allocator, and neither has to know
whether the other did.

Both halves are said or neither is; half a pair is refused, since storage taken from one heap and
given back to another is the one outcome worse than not building. The project's own manifest may
declare a pair too, which covers an application with its own arena and no dependency that has one.

**Whichever road the package arrived by.** A package named in `dependencies` and the same package
handed over as a `--lib` source root declare the same thing and settle the same question — this is a
property of the package, not of the flag that reached it.

### A type aligned beyond what `malloc` promises

A box, a buffer or a task's frame holding a type that asks for a wide boundary (an
[`@align(n)`](/reference/attributes/#alignn--where-the-aggregate-begins) struct, or a `u128` on a
32-bit machine) needs nothing more from a pair the manifest names: the boundary is the `align` its
`alloc` is handed.

libc's `malloc` promises only two words — sixteen bytes on a 64-bit machine, eight on a 32-bit one.
Under libc's pair a block asking for more is taken from the C library's aligned allocation instead,
`posix_memalign` on a POSIX system and WASI and `_aligned_malloc` on Windows, and given back to the
matching free. A machine with no C library under libc's pair has nothing to answer the boundary
with, so a program that puts such a type on the heap there is refused when it is compiled, naming
the storage and the way out:

```
a box of 'Page' asks for the 4096-byte boundary its type is aligned on, and the allocating pair
('malloc' and 'free') promises only 16 — 'aarch64-freestanding' has no C library with an aligned
allocation to answer it. Name a heap of your own in sysl.hocon's 'allocator' block: its
'alloc(size: usize, align: usize) -> *u8' and 'free(p: *u8, size: usize, align: usize)' are handed
every block's boundary
```

### The compiled standard module is built for one allocator

The [standard module's compiled half](/reference/modules/#separate-compilation) is object code, and
it calls the pair by name. So the compiler's cache keeps one for each pair exactly as it keeps one for
each machine — the allocator's two symbols are in the cache key beside the target and the
optimization level — and a program that allocates another way is linked against a standard module
compiled for its own heap rather than handed one that frees into somebody else's. A library reaches a
build as source, so it is compiled against the program's pair along with everything else.

The standard module is under the same rule and needs nothing done about it — its cache is keyed by the
pair among the other things it is keyed by, so a program that names an allocator gets a standard
module built for that allocator, built on demand and announced on stderr.

### A freestanding target has nowhere to take the default from

Declaring nothing gets libc's `malloc` and `free`, which is the right default everywhere there is a
libc. A freestanding target has none — so a package that `requires { heap = true }`, built for one by
a command that links, is asking for two symbols nothing will define:

```
this package requires a heap and 'wasm32-freestanding' is freestanding, so nothing supplies
'malloc' and 'free' — the link would answer with an undefined symbol for each. Name a heap of
your own in sysl.hocon's 'allocator' block, or build for a target that has a libc
```

The `allocator` block above is the way out, and it is the whole of the way out: naming libc's own pair
explicitly is refused by the same rule, because writing `malloc` down does not make a machine that has
one.

**This is not the capability check, and cannot be.** `requires` is answered against what the *project*
says a target provides, and a capability the manifest does not mention is provided — the prior is that
a machine can do everything, and what a manifest records is what a machine cannot do. Whether an
allocator exists is exactly the kind of engineering decision that prior is right about: a Cortex-M
program linked against newlib has `malloc`, one linked against nothing has not, and the target cannot
tell you which. So what is asked here is not what the machine has. It is **who is doing the link**.

That is why `build-c` and `build-lib` are untouched. They write an archive for somebody else's build
system to link, and the allocator arrives from a `CMakeLists.txt` the compiler never sees — which is
how every board project works. Only where sysl invokes the linker itself is there nothing left to
supply the pair.

### What it does not do

Naming the pair says which functions the program uses. It says nothing about **where** the program may
use them, and that distinction matters on a real RTOS: `pvPortMalloc` suspends the scheduler and is
not usable from an interrupt handler, while sysl allocates implicitly — a string operation, a growing
buffer, a box. Code reachable from a handler is the caller's to bound, and `@no_alloc` is how it is
bounded.

## Headers a package needs and does not carry

A capability is answered by the target, and there is nothing for anybody to go and do. **A header is
answered by a path on a machine the package has never seen**, and that is the other thing a package
may need of its environment.

Most bindings carry the C they include — sqlite3, qcbor, monocypher and termbox2 all vendor their
library's source, so a relative include resolves and no flag is involved. A package binding something
the *consumer's* build system owns cannot do that. `pico2` is the case: lwIP's headers live in an
81 MB pico-sdk clone that only the consuming project has, and vendoring a copy would be vendoring the
thing the package exists not to reimplement.

```hocon
requires {
  headers { lwip = "lwIP's headers — the pico-sdk carries them at lib/lwip/src/include" }
}
```

The consumer says where they are:

```
sysl build . --include-path lwip=$PICO_SDK_PATH/lib/lwip/src/include
```

**The package names the requirement and the driver supplies the path.** That is the same split as
[`@link("png")` and `--link-path`](/reference/ffi/#where-the-library-is-where-its-headers-are-and-what-they-are-configured-with):
a path in a committed file would be one machine's directory layout published as though it were a
property of the package.

### A requirement may name the variable its path conventionally lives in

Some libraries have an agreed name for where they are installed. The pico-sdk's is `PICO_SDK_PATH` —
its own CMake reads it, and every project that uses it sets it. Where such a name exists the package
may say so, and then a consumer who has it set needs no flag at all:

```hocon
requires {
  headers {
    pico_sdk = { note = "the pico-sdk's headers", env = "PICO_SDK_PATH" }
  }
}
```

**A variable's *name* is not a path.** `PICO_SDK_PATH` is the same string on every machine in the
world, so it is a property of the library's ecosystem rather than of whoever is building — which is
exactly the test the paragraph above applies, and it passes it where a directory does not.

**A flag still wins, and an unset variable still refuses.** The variable is consulted only where
nothing on the command line named that requirement, so it can turn a failure into a success and can
never turn one success into a different one — and `--include-path` remains the way to build against
something other than what the variable points at. An empty variable counts as unset.

The `note` stays required, because it is what a consumer *without* the variable is shown, and the
refusal names both:

```
this project needs the 'pico_sdk' headers and nothing supplied them — the pico-sdk's headers.
Set PICO_SDK_PATH, which is where this package's own ecosystem looks for it, or say where they
are with '--include-path pico_sdk=<dir>'
```

**Most requirements have no such variable and take the bare string**, which means exactly what it
always meant. `FreeRTOSConfig.h` is the application's own file and no convention names it; there is
no agreed variable for lwIP either.

**The value is the reason, not a path.** It is prose for a person — what the headers are and where
they come from — quoted back at whoever has to find them. A name on its own would report that
something called `lwip` is missing and leave the reader to work out what that is.

### What it buys is the refusal

`--include-path` always worked, and a consumer who passed it always built. What did not exist was any
way for the *package* to say it needed one, so a build without the flag failed inside a C compiler
that names the header and knows nothing about sysl, the package, or the flag:

```
fatal error: 'lwip/tcp.h' file not found
```

Now the build stops before clang runs, naming all three:

```
github.com/sysl-lang/pico2 needs the 'lwip' headers and nothing supplied them — lwIP's headers,
the pico-sdk carries them at lib/lwip/src/include. Say where they are with
'--include-path lwip=<dir>'
```

A **bare** `--include-path` is not an answer, deliberately. The check is about what a build says it
has rather than what it might happen to find; reading a bare path as an answer would let a consumer
satisfy the requirement by accident and never learn they had.

It is asked only where C is actually compiled, so `emit-llvm` and `prove` are not held up by a path
they would never open.

**`build-lib` compiles C, so it is asked too — and it is asked for its own manifest and nothing
else.** That is the narrowest scope of any command here, and it follows from the same rule rather
than being an exception to it: `build-lib` compiles the C of the tree it was handed and no other, so
a `--lib` source root's declaration is not charged to a library built against it. That build never
opens the root's header, and the root is asked for it when the root is built itself.

This is the road a package is *packaged* by, so it is the one that matters most to whoever is
publishing one — and it was the last to be asked. Until it was, building a declaring package into an
artifact answered with `fatal error: 'lwip/tcp.h' file not found` out of the package's own shim, and,
worse, a **bare** `--include-path` satisfied the requirement in effect, because nothing was asking.
A requirement that can be met by accident on the machine that built the artifact and nowhere else is
exactly what the paragraph above exists to prevent.

### It is asked whichever way the package arrived

A package reaches a build by two roads, and the declaration is worth the same on each:

| how the package arrived | what happens |
|---|---|
| named in `dependencies` | its manifest comes with the graph, and the requirement is asked |
| given as a `--lib` source root | its manifest is read for this, and the requirement is asked |

A library is always handed over as source, so there is no third road on which its C would arrive
already compiled and its headers could be skipped.

**The header requirements, the allocator and the `dependencies` are read from a `--lib` root.** That
flag names a *source root*, which need not be a package at all, and one that is not has nothing to
declare — so a root with no `sysl.hocon` goes on building exactly as it always did.

All three are read for one reason: each is a property of the *package* rather than of the road the
package arrived by. A directory handed over with `--lib` is the same package as one named by a
coordinate, so it brings its heap, its header requirements and what it is written against either way.
Where a manifest names that coordinate as well, the directory is the copy that is built and the
coordinate is never fetched ([§ A source root stands in for the package it is](#a-source-root-stands-in-for-the-package-it-is)).

The allocator used to be read only from a coordinate, and the two roads then disagreed **in silence**:
the package's own objects came out of its heap and every string, `Buf` and box in the same program out
of libc's, with nothing said at any point. A silent mixed heap is worse than a rule somebody has to
know, which is what decided it.

The `dependencies` were the last of the three. Read only by coordinate, the same directory gave a
build the package's sysl and nothing it was written against, and what came back was a page of
unresolved names pointing into a package you did not write — naming neither the missing dependency nor
a flag. They are fetched now, into the **same** graph the project's own go through, so version
selection sees every claim at once and a package two roots share is one copy at one version. What a
root's manifest binds is reachable from your own files as well, which is no more true of a
dependency's name than it always was of the root's own modules.

`build-lib` resolves them too, through the same resolver as `build-c` and `test`: a `path` dependency
is read where it is, a coordinate a `--lib` root or a path dependency
[stands in](#a-source-root-stands-in-for-the-package-it-is) for is never fetched, and any other
coordinate is fetched into the cache (or the project's `vendor/`) and checked against `sysl.sum`. A
dependency an `if` leaves out for the target being checked is not fetched either, so a freestanding
check of a board package fetches the packages that target takes and no others.

What is still not read is the rest of the manifest. A root's capabilities are the program's to state,
and they have none of the one-answer-per-program character that makes the allocator settle for
everybody.

## A library the machine already has, found by asking it

A `headers` requirement puts the path in your hands, which is right when the headers belong to your
build — lwIP's live in your pico-sdk clone and nothing else could know where that is. **It is more
than is needed for an ordinary installed library**, because most of them answer the question
themselves. `pkg-config` is how: a `.pc` file installed beside the library says where its headers are
and what its link line is, on this machine.

```hocon
requires {
  pkg_config { sdl3 = "SDL3 — brew install sdl3, or Debian's libsdl3-dev" }
}
```

```
sysl run .
```

That is the whole command. Before this, the same program wanted the layout of your machine typed out —
and typed out correctly, which for the box2d demo meant knowing that cairo's headers are in
`include/cairo` while SDL3's want the directory *above* `SDL3`:

```
sysl run . --link-path /opt/homebrew/lib \
           --include-path cairo=/opt/homebrew/include/cairo \
           --include-path sdl3=/opt/homebrew/include
```

**The split is the same one as before: the package names the requirement and something else supplies
the path.** What changed is who that something else is — the machine, rather than a person copying its
layout onto a command line. Nothing the package wrote is a path, and no code the package supplied is
run; the compiler asks a well-known tool a question, exactly as it already asks clang what a
[`c const`](/reference/ffi/) measures to.

**One declaration answers both halves.** A package binding an installed library needs its headers to
compile *and* its library to link, and having one of those is not a build. `--cflags` feeds every C
compilation in the tree and `--libs` feeds the link line — including the `-Wl,-rpath` that decides
whether a dynamically-linked program finds its library at **run** time.

**What `--cflags` says only to a C++ compiler is left out, because every compilation it feeds is C.**
A C++ library with a C API names its own language standard: Manifold's `manifold.pc` says
`Cflags: -I${includedir} -std=c++17`, and clang refuses `-std=c++17` on a C file outright. So a
`-std=` or `--std=` naming a `c++…` or `gnu++…` standard (one word or two) is dropped, as is
`-stdlib=`, which clang calls unused on C and `-Werror` makes a refusal. A C standard (`-std=c11`),
every `-I`, every `-D` and everything else reach clang as `pkg-config` printed them.

**A hand-written `--link-path` used to leave that last part out, and no longer does.** Until 0.0.104
it emitted `-L` and nothing else, so a library whose install name is `@rpath/…` — what CMake writes
for any library given a `SOVERSION` — linked cleanly and then failed to start, naming a library
sitting exactly where the flag had said it was. It now emits the run-time search path as well. What
`pkg-config` still supplies that a typed path cannot is the rest of the answer: which library, what
its headers need, and the exact rpath *that library* asked for rather than a guess made on its
behalf.

### The name is the one pkg-config files it under

It cannot be derived, and the two things it might have been derived from are both wrong. The `@link`
directive is one: the sdl3 package writes `@link("SDL3")` and the module is `sdl3`, because `-lSDL3`
and `sdl3.pc` are two naming conventions that happen to share a word. A `headers` requirement's name is
the other, and worse: a name that happened to match some `.pc` file on your machine would satisfy a
requirement nobody answered — met by accident on the machine that built it and nowhere else.

**So it is not yours to choose, and what it may hold says so.** A `headers` name is one you invent, and
it is held to a plain word: letters, digits, `_` and `-`, starting with a letter. A `.pc` name may also
hold a `.` and a `+`, because a great many libraries file under one with a version in it — libyaml is
`yaml-0.1` on macOS, Debian and Arch alike, GLib is `glib-2.0`, GTK 3 is `gtk+-3.0`. A rule that
refused those would not be asking for a better name; it would be refusing to bind the library.

**A name with a `.` in it has to be quoted**, because an unquoted dot is HOCON's path separator and
`yaml-0.1 = "…"` would declare a `1` inside a `yaml-0`:

```hocon
requires {
  pkg_config { "yaml-0.1" = "libyaml — brew install libyaml, or Debian's libyaml-dev" }
}
```

What the name may **not** hold is a separator or an `=`, and that bound is the flag rather than
taste: the name is written back to you as `--include-path <name>=<dir>`, and one holding either
could not be told from the directory beside it.

### What happens when it cannot be answered

**Your own flags win and stop the probe.** `--include-path <name>=<dir>` answers this exactly as it
answers a header requirement, so a hermetic build, a hand-built prefix or a machine with a broken `.pc`
is never at the mercy of what happens to be installed.

**A build for another machine is not asked at all.** `pkg-config` answers for the machine it runs on,
and a cross build's headers and library are the target's. A freestanding program compiled against your
laptop's `/opt/homebrew` would link and be wrong somewhere you cannot see it, and an iPhone's would not
link at all, so a target that is not this machine is refused rather than answered:

```
this project needs the 'sdl3' library and this is a build for 'thumbv7m-freestanding' rather than
for this machine, so there is nothing to ask where it is — SDL3 — brew install sdl3. Say where it
is with '--include-path sdl3=<dir>' and '--link-path <dir>'
```

**A machine without `pkg-config` is exactly where it was before**, with the refusal the previous
section describes plus a sentence naming what was looked for. The two failures are told apart, because
they send you to different places: `pkg-config` missing is one install away and says nothing about the
library, where a `pkg-config` that does not know the module means the library itself is not there.

macOS ships no `pkg-config` and the libraries do not bring one — `brew deps cairo` lists fifteen
packages and it is not among them — so `brew install sysl` installs it as a dependency of the compiler.

## Dependencies

A dependency is **a git repository and a version**. There is no registry, no account to create, and
no name to reserve.

```hocon
dependencies {
  json { git = "github.com/edadma/sysl-json", version = "1.4.0" }
}
```

The coordinate is cloned over HTTPS and the tag `v1.4.0` is what gets read. A `path` dependency names
a directory instead, for a package being developed alongside its consumer:

```hocon
dependencies {
  helper { path = "../helper" }
}
```

**A path dependency may name paths of its own**, each read against the manifest that wrote it, so a
tree of packages checked out side by side builds with no [workspace](#workspaces) around it. A
directory reached twice is read once, under whatever labels it is reached by. Two different
directories reached under one name are two packages: each consumer's imports find the one it declared
or inherited, by [the precedence below](#imports-are-transitive), and the build keeps their modules,
types and symbols apart. A path written from a label, `obj.bobj`, means the package that file's
manifest labelled `obj`, even where the other `obj` holds a `bobj` too; where the labelled package
has no such path, the name is undefined rather than answered by the other. A *fetched* package may
not name a path: it would be relative to a checkout that exists only on the machine that published it.

A third kind names **a member of the workspace the project is in**, by its `package.name`, and is
resolved to that member's directory ([workspaces](#workspaces)):

```hocon
dependencies {
  kairos { workspace = true }
}
```

**A dependency is a library, and every file of it is in a module**, whichever of the three names
it, and a `dev_dependencies` entry included — the rule `build-lib` holds a library's own tree to. A
file declaring no module is in the anonymous root module, which no consumer can write a path to and
whose names would be the consumer's own, so the package is refused when its tree is read, naming the
file by its path in the package:

```text
'geom' is a dependency, and its helpers.sysl declares no module — a library is reached by naming its modules, so each of its files belongs in a module's directory, under that directory's 'module' line
```

A file that begins a program — declaring `main`, exporting a function as `main`, or carrying
statements that run — would be a second beginning in every program depending on it, and is told so:

```text
'emu' is a program (its main.sysl declares 'main'), so it cannot be a dependency — move what others need into a library package, and have the program depend on it too
```

The file is asked about as the dependency's features leave it, but a file emptied by a feature that
is off is still a file in no module, and still refused. A program that belongs beside a library goes
in `bin/` ([several executables](#a-package-may-build-several-executables)), in `examples/`, or in a
workspace member of its own; `bin/`, `examples/` and `testdata/` are no part of the package's tree,
so what they hold is never asked about.

`sysl build` fetches whatever the machine has not got, so adding a dependency is an edit to this file
and nothing else. Fetched packages are cached under the machine's cache directory and shared by every
project on it.

**A coordinate is identity, not a URL.** `https://` on the front is refused rather than stripped:
the coordinate is what a package's module names are derived from, so two spellings of one package
would link as two incompatible copies of it.

### The major version rides in the coordinate

From the second major version on, a breaking change makes a **new coordinate**:

```hocon
dependencies {
  json { git = "github.com/edadma/sysl-json/v2", version = "2.1.0" }
}
```

A module's name is part of every symbol it emits, so two versions of a module named `json` would emit
the same symbol names for different code. One version per module is where the linker puts things
whether or not anyone plans for it, and `/v2` is what planning for it looks like. `0.x` and `1.x`
ride in the bare path.

### Which version you get

The version chosen for a package is **the highest minimum anybody asked for** — not the newest that
exists:

```text
your project     depends on json 2.1.0
       json 2.1.0 depends on buf  1.2.0
       text 3.0.0 depends on buf  1.4.0
                                  ------
                       buf resolves to 1.4.0
```

Three things follow from that, and they are the reason for it:

- **Adding a dependency cannot silently upgrade an unrelated one.** The only versions in play are
  ones some manifest names.
- **Builds are reproducible without a lockfile**, because the selection is a pure function of the
  manifests.
- **Upgrading is an edit.** Nothing quietly walks everything forward; you raise a minimum here and
  the graph is recomputed.

The cost is the honest one: you do not automatically get the newest patch release.

**When your own version is the one that got raised, the build says so:**

```text
sysl: note: 'plutovg' is named at 0.2.0 and the build selected 0.2.1, which syslui asks for
```

A note and not a refusal, because the higher version is the right answer and the build is correct.
Selection is otherwise silent by design — it raises floors constantly, and a line for each would be a
wall of them about packages nobody typed. What is different here is that the version came from *your*
manifest: you wrote one number, the build used another, and nothing in the file you are reading says
so.

**Where the note does not fire and you want to know anyway, ask**:
[`sysl deps`](/getting-started/cli/#deps) prints the whole graph — every package, the version settled
on, and every claim that was made on it, including the ones that lost. That is the only place a
losing claim survives: selection keeps the maximum and forgets the rest, so once a build is over
there is nothing left to reconstruct it from.

### Pinning a commit

A git dependency may name **a commit** in place of a version — a fix not yet released, or a package
that has never been tagged:

```hocon
dependencies {
  orbits { git = "github.com/edadma/orbits", rev = "3f9c2e1" }
}
```

`rev` is the commit's sha in lowercase hex, whole or shortened to at least seven digits; a branch name
is refused, since a branch moves and a pin is a promise about one tree. **Exactly one of `version`
and `rev` is written** — both together are refused, and so is a `rev` beside a `path`. `features`,
`default_features`, `optional` and `mount` read exactly as they do beside a version.

**What is recorded is the whole sha.** A shortened `rev` is lengthened against the repository's
commits the first time it is resolved, and `sysl.sum` gets a line naming the whole sha where a
version line names its tag, so later builds lengthen it from the file without asking the network:

```text
github.com/edadma/orbits 3f9c2e1a7d04b6c58e1f0a9b2c3d4e5f60718293 h1:…
```

The package is fetched at that commit and cached under it, beside the tagged versions of the same
coordinate. A short sha that two commits start with is refused with both shas listed — the
shortening is what lost which one was meant — and one no commit starts with is refused by name:

```text
'orbits' pins github.com/edadma/orbits at '3f9c2e1', and no commit of https://github.com/edadma/orbits.git starts with it
```

**A pin outranks every version.** Selection takes the highest minimum, and a commit cannot be ordered
against a tag without the repository's history, so where any manifest in the graph pins a coordinate
the pinned commit is what every claimant gets — the decision a pin exists to make. **Two pins of one
coordinate at different commits are refused**, naming both claimants, since nothing orders two
commits and the build holds one copy of a package.

### The keys of an entry

| key | says |
|---|---|
| `git` | the repository, as a coordinate: `github.com/you/thing` |
| `version` | the release, read at the tag `v<version>` — or, beside `member`, `<member>/v<version>` |
| `rev` | a commit in place of a version ([below](#pinning-a-commit)) |
| `member` | one member of the repository's workspace, by its `package.name` ([depending on one member](#depending-on-one-member-of-another-repository)) |
| `path` | a directory beside the consumer, in place of `git` |
| `workspace` | `true`: a member of the workspace the consumer is in ([workspaces](#workspaces)) |
| `features`, `default_features` | what is asked of the package ([features](#features)) |
| `optional`, `if`, `mount`, `options` | whether and where it is taken, and what it is set to |

### Dependencies a test alone needs

A package's own suite often reaches for something no consumer of it should have to install — a second
implementation to check answers against, a driver for a database, a fixture generator.
`dev_dependencies` is where those go, and it reads exactly as `dependencies` does:

```hocon
dependencies {
  parsing { git = "github.com/sysl-lang/parsing", version = "0.5.0" }
}

dev_dependencies {
  quickjs { git = "github.com/sysl-lang/quickjs", version = "0.1.0" }
}
```

The difference is entirely in **who resolves them**:

- `sysl test` on this project resolves them, exactly like an ordinary dependency;
- `sysl build`, `sysl run`, `sysl build-c`, `sysl emit-llvm` and `sysl build-lib` do not — every
  build but `sysl test` drops the project's tests (each `@tests` file, and every `@test` function,
  hook and `@test_only` declaration or import) after the parse and before it analyzes anything, so a test's
  import of one is never read and fetching the package would compile something the compilation
  cannot refer to;
- **anything that depends on this package does not resolve them at all**, at any command. They are
  not fetched, not built, and not on the link line.

That last one is the point of the block. A test-only dependency declared in `dependencies` is a
package every consumer clones, builds, and — for a binding to a system library — has to have
installed before your package will build for them at all.

**A dev dependency may only be imported from a `@tests` file, a `@test` function or a
[`@test_only`](/reference/attributes/#test_only--one-declaration-of-scaffolding) declaration** (in its
body, as a `@test` imports one), **or by a top-level import marked `@test_only`**, which is the same
line the resolution is drawn along: those are what an ordinary build strips, so they are exactly the
source a consumer never compiles. A marked import is how a helper names a dev dependency's type in
its signature:

```text
@test_only
import sh.sysl.quickjs.{Engine}

@test_only
fixture() -> Engine = Engine.fresh()
```

`sysl test` gives it to the file's test code alone; every other build drops it unread, so the package
is not resolved for them. A plain import of one in an ordinary module is refused:

```text
error: 'sh.sysl.quickjs' comes from 'sh.sysl.quickjs', which this project declares in
'dev_dependencies' — that is not fetched for anything depending on this project, so only a
'@tests' file, a '@test' function or a '@test_only' declaration may import it. Mark the import
'@test_only' if only the tests use it, or declare the package in 'dependencies' if the library
itself needs it
```

Without that check the mistake is invisible to the person making it: `sysl test` resolves the package,
the ordinary module importing it compiles, the suite passes, and every consumer is refused at a module
that was never fetched for them.

**A package may not be named by both blocks.** They say opposite things about one package — that a
consumer gets it, and that a consumer does not — and there is no reading under which both are meant,
so it is refused the way a `git` beside a `path` is.

[`sysl deps`](/getting-started/cli/#deps) lists them with the rest, marked `(dev)`, since what a
project takes is a property of its manifests rather than of any one build.

### A dependency only some machines take

Some packages belong under a program on one kind of machine and must not be there on another. The
plainest is a C library written for boards: a filesystem package needs `strlen` and `memcpy` from
somewhere, a bare board has nothing to give them, and a hosted machine already has them from its own
C library — where a second copy collides at the link. **An `if` on the entry says which machines take
it:**

```hocon
dependencies {
  cstd { git = "github.com/sysl-lang/cstd", version = "0.3.0", if = "!libc" }
}
```

The condition is [`#if`](/reference/attributes/#if--gating-lines-before-the-lexer)'s, in its own
language — symbols, `!`, `&&`, `||` and parentheses — so the two places a project names a machine read
one way. It knows every symbol `#if` does (each operating system, `freestanding`, `hosted`, `posix`,
`bsd` and each processor) and one more, **`libc`**: true where the machine has a C library under the
program. That is the [capability](#libc-the-one-a-freestanding-target-starts-without), as the **root
project** states it, rather than a fact of the triple, because what a C library collides with is
whatever is actually linked: a Pico SDK build that grants `libc` links newlib, and `!libc` keeps the
second copy out there as it does on a Mac.

| `if` | taken on |
|---|---|
| `"!libc"` | a machine with no C library under the program |
| `"freestanding"` | every bare machine, whatever the board links |
| `"hosted"` | every machine with an operating system |
| `"freestanding && thumb"` | a bare Cortex-M |
| `"linux \|\| macos"` | either system, on any processor |

**The machine is the one being built for** — `--target`, or `targets.default`, or this one — and the
entry is dropped before anything is fetched, exactly as an
[optional dependency nobody turns on](#an-optional-dependency-nobody-turns-on-is-not-in-the-build) is:
on a machine the condition leaves out, the package is not cloned, not asked for the libraries and
headers its manifest requires, not walked for C, not on the link line, and not written to
`sysl.sum`. A package that names a conditional dependency of its own hands the condition on with it:
**imports are transitive** where the dependency is present, and nowhere in the graph where it is not.

The two keys compose rather than compete. `optional = true` with an `if` is taken where a feature
turns it on **and** the machine meets its condition; a feature cannot name a machine, and a condition
cannot name a feature — `feature_x` is refused in an `if`, since a feature reaches a dependency by
naming it. A [pinned commit](#pinning-a-commit) is a version and a condition is a machine, so `rev`
and `if` sit side by side, and the sum a freestanding build recorded is left alone by a hosted one.

**A question about the manifests takes every machine's dependencies.** `sysl deps`, `sysl tidy` and
`sysl vendor` answer for every machine a project may be built for, as they answer for every feature,
so a vendored tree or a tidied `sysl.sum` serves a board build made on a laptop.

**An import of a dependency the machine leaves out says so.** Its tree was never fetched, so what
modules it offers is unknown; the refusal of `import cstd.answer` on a Mac names what is known
instead:

```text
error: no module is called 'cstd.answer', and nothing declares it — 'cstd', which this project
takes only where 'freestanding' holds, is left out: 'aarch64-macos' is not such a machine, and
nothing of it is in this build
```

Source that reaches such a dependency is gated by the same condition, `#if freestanding`, so the
lines and the package come and go together.

**The condition is checked when the file is read**, every symbol of it, whichever machine the build
turns out to be for — a misspelling that read as false would leave the dependency out of every build
with nothing said:

```text
'dependencies.cstd.if' is "frestanding", and 'frestanding' is not something a dependency's
condition can ask about the machine — it knows aarch64, bsd, ..., freestanding, hardfloat, hosted, libc, ...
```

A target's name is refused with the condition it means (`"thumb-freestanding"` is written
`"thumb && freestanding"`), as `#if` refuses it; so are a value that is not a string and an empty
condition, which is a dependency every machine takes written without `if`.

## Features

A package often has a part not every consumer wants — a server, a desktop window, a second codec —
and the cost of that part is a dependency somebody has to install. **A feature is a name for one of
those parts**, and what the name turns on is a list of optional dependencies and other features:

```hocon
features {
  server {
    doc     = "an HTTP server"
    default = true
    enables = [llhttp, nghttp2]
  }
  desktop = [webview]
}

dependencies {
  llhttp  { git = "github.com/sysl-lang/llhttp",  version = "0.2.0", optional = true }
  nghttp2 { git = "github.com/sysl-lang/nghttp2", version = "0.3.0", optional = true }
  webview { git = "github.com/sysl-lang/webview", version = "0.1.0", optional = true }
}
```

A feature is a block, and `desktop = [webview]` is the short form of one: **the list form stays valid
and is exactly `desktop { enables = [webview] }`**. A feature block takes these keys:

| key | meaning |
|---|---|
| `doc` | what the feature is, shown in refusals |
| `default` | `true` makes the feature part of what a build gets when nobody asks for anything else |
| `if` | the machines the feature exists on, written as a dependency's `if` is; asking for it elsewhere is refused |
| `enables` | the optional dependencies and other features it turns on, as the list form names them |
| `requires` | a list of features that have to be on whenever this one is; the build is refused if one is off |
| `targets` | the target keys the feature sets while it is on ([above](#a-feature-may-set-a-targets-keys-again)) |

`macro`, `options`, `c`, `defines`, `config` and `sections` are accepted in a feature block and
**ignored with a warning** until the C layer reads them. A key this sysl does not know is warned about
and ignored. A manifest using a feature block or `choices` names `package.sysl` at least `"0.5.0"`
where it names one: an older compiler would mis-read it.

**What a build gets by default is the features marked `default = true`**, which every consumer
asking the ordinary way turns on and `--no-default-features` or `default_features = false` turns off.
A feature named `default` is refused, and so is the 0.4.0 entry `default = [a, b]` that listed them
in one place; the refusal quotes the rewrite:

```text
'features.default' is the spelling of 0.4.0, which listed the features on by default in a feature of
that name — a feature now says so itself, and no feature is named 'default'. Drop 'default' from
'features' and write a { default = true }; b { default = true } (keeping whatever each already
enables)
```

A feature may share its name with the dependency it turns on — `lmdb { enables = [lmdb] }`, or
`lmdb = [lmdb]`, is the ordinary way to spell "the `lmdb` feature takes the `lmdb` package". **Inside
a feature's list, a bare member names the feature it spells, whenever a feature of that name is
declared** — Cargo's rule. The one exception is a self-reference: inside `lmdb`'s own list, the `lmdb`
in `lmdb = [lmdb]` is the one spelling that means the dependency, since a feature cannot name itself.
To name a dependency unambiguously anywhere else, quote it as `"dep:lmdb"` — HOCON reads a bare colon
as a separator, so the quotes are required.

A path key nests, as HOCON says: `targets.thumb-freestanding.linker_script = "m4.ld"` is the entry
`linker_script` of the block `thumb-freestanding` of the block `targets`, and two blocks of one name
are one block. A quoted key is one name, dots and all.

### A feature that exists only on some machines

`if = "thumb && freestanding"` on a feature says it **exists** on those machines and nowhere else; it
never turns the feature on. Asking for it, or enabling it from another feature, on a machine that
lacks it is refused:

```text
sysl.hocon of this project: the feature 'arm' exists only where 'thumb' holds, and this build is for
'aarch64-macos' — leave 'arm' out of 'features' (and out of anything that enables it) on this machine;
`--all-features` and `sysl test` skip a feature that is not there instead
```

A feature marked `default = true` that does not exist on the machine is simply not part of the default
there. `--all-features` and `sysl test` turn on every feature that does exist on the machine.

### Choices: features of which exactly one is on

A `choices` block groups features of which **exactly one** is on wherever the group applies:

```hocon
choices {
  port  { doc = "which USB controller to drive", of = [rp2040, stm32h7] }
  speed { doc = "the root port's fastest speed", of = [full_speed, high_speed], default = full_speed }
}
```

The members are ordinary features. A consumer picks one by naming it in `features`, which beats the
group's `default`. The group applies where at least one member exists, so a group of chip ports does
not apply to a build for the host. Three things are refused, each naming the choice:

- two members on at once, whether asked for or enabled by another feature (`the features 'm7' and
  'm4' are both on, and both are members of the choice 'core' — exactly one of a choice is on`), and
  two consumers picking two members of one dependency's choice the same way;
- a group that applies, has no `default`, and was given no pick (`the choice 'port' applies on
  'thumb-freestanding', has no default, and nothing picked one of 'rp2040', 'stm32h7'`);
- a malformed group: an unknown member, a `default` that is not a member, an empty `of`, a feature in
  two groups, or two members that are both `default = true`.

`--all-features` and `sysl test` turn on each applying group's default, or its first member. A
constraint a choice cannot say (a chip with one controller cannot be both device and host) is the
package's own check, an `#error` in its C configuration or an `@assert`.

### An optional dependency nobody turns on is not in the build

`optional = true` says an entry is taken only where some enabled feature names its label, and the
pruning happens before anything is fetched. So a dependency nothing turned on is **not cloned, not
asked for the libraries and headers its own manifest requires, and not on the link line**.
[`sysl deps`](/getting-started/cli/#deps) prints the graph the build resolved, which is where that is
visible:

```text
sysl deps .
```

```
app 0.1.0

helper  ../helper
```

Turning off the feature that named it leaves nothing behind:

```text
sysl deps . --no-default-features
```

```
app 0.1.0

this project depends on nothing
```

That is what the whole block is for. A binding whose `pkg_config` requirement would stop a build on a
machine that has not installed the library costs nothing at all to a consumer who never asked for it,
and the check that would have refused is never reached rather than being suppressed.

### Gating source on a feature

An enabled feature is a symbol the [`#if`](/reference/attributes/#if--gating-lines-before-the-lexer)
directive reads, named by putting `feature_` in front of it:

```text
#if feature_server
serve(port: int) -> Result[unit, Error] = listen(port)
#endif
```

The prefix is what keeps the two vocabularies apart. What a target says about itself is the
compiler's vocabulary and the set is closed; a feature's name is whatever a manifest chose, so a
package declaring a feature called `linux` would otherwise gate on a word that already means
something else. Writing the bare name says exactly that:

```
'server' is not something a target says about itself — sysl knows aarch64, android, bsd, craft,
crc32c, debug, fma, fma_dp, fpu, fpu_dp, freestanding, hardfloat, hosted, ios, ios_simulator, linux,
macos, posix, ptr16, ptr32, ptr64, riscv32, riscv64, sanitize_address, sanitize_thread, softfp,
thread_local, thumb, wasi, wasm32, windows, x86, x86_64. A feature this package's manifest declares is
named 'feature_server'
```

**A file is gated against its own package's features and nobody else's.** The root project's
`feature_server` is invisible in a dependency's source and a dependency's is invisible in the root's,
because a feature exists only because a manifest said so, and the manifest that says so is the one
beside the file.

**And `feature_x` where no `x` is declared is false rather than refused**, which is the same answer a
declared feature nobody turned on gives. This is the one place the closed-set rule the `#if` chapter
states does not reach: a condition naming a feature is asking a question about a manifest, and *no* is
an answer to it. A program stays readable while a feature is being added, and a file copied between
packages gates rather than stops.

### What a consumer asks for

A dependency entry says which of that package's features this project wants:

```hocon
dependencies {
  webview { git = "github.com/sysl-lang/webview", version = "0.1.0", features = [desktop] }
  json    { git = "github.com/edadma/sysl-json",  version = "1.4.0", default_features = false }
}
```

`features` names the ones it wants; `default_features = false` leaves that package's `default` off,
which is how a consumer takes a package's core and none of what it ships enabled. An entry that says
neither gets the package its author meant to ship, and that is why `default_features` is true where
nothing writes it.

**A `-` member takes one default feature away for this consumer**: `features = [-timers]` asks for
every feature the package marks `default = true` but `timers`. Another consumer that leaves `timers`
on keeps it on, as the union below says. It is refused when the feature is not declared, is not on by
default, or the entry already says `default_features = false` (there is nothing to take away):

```text
this project asks 'lib' for '-extra', but 'extra' is not on by default in 'github.com.e.lib' — a '-'
member takes away one of the features that package marks 'default = true'. Drop the member
```

Those two keys are claims about the package being *depended on*, where `optional` is a claim about the
package being described. A feature the named package does not declare is refused, and the refusal
names who asked for it:

```
this project asks 'helper' for the feature 'fancy', which 'helper' does not declare — a consumer
may only ask for a feature that package's own manifest names, and it declares none
```

### A feature may turn on a feature of a dependency

A dependency entry's `features` is asked for whatever this package's own features are; a member of a
feature's list written **`"<dependency>/<feature>"`** asks only while that feature is on. It turns on
`<feature>` of the dependency this manifest labels `<dependency>`, and turns the dependency itself on
too where it is `optional`:

```hocon
dependencies {
  kairos { git = "github.com/sysl-lang/kairos", version = "0.1.1", optional = true }
}

features {
  async { default = true, enables = ["kairos/uv"] }
}
```

A build with `default` on takes `kairos` with its `uv` feature; one with `--no-default-features`
takes neither. The quotes are required, as they are for `"dep:"`. The request joins every other one
made of that package — the entries' `features` and other members alike — and the union is what the
package gets.

The first half has to be a dependency this manifest declares in `dependencies`, which is checked when
the file is read. **A `dev_dependencies` entry is refused**: a feature is read by every build of the
package, and a dev dependency is resolved only by `sysl test` on the package itself, so every other
build would be naming a package it does not have. The second half is checked once the dependency's
own manifest is read, and the refusal lists what it offers:

```
the feature 'async' of this project names 'kairos/uvx', but 'github.com.sysl-lang.kairos' declares
no feature 'uvx' — a '<dependency>/<feature>' member may only name a feature that package's own
manifest names. It declares 'uv'
```

Cargo's weak form, `"kairos?/uv"` — the feature only if something else turned the dependency on — is
not supported, and is refused saying so.

### Every request is added together, and a feature only ever adds

A package reached by two consumers gets the features **both** of them asked for. Each is compiled
against a surface it believes is there and neither can be told it was wrong, so unification is a
**union** — and `default` survives unless *every* consumer turned it off, since one consumer saying
what it does not need is not a decision about a sibling that took the package the ordinary way.

**So a feature is additive by contract: enabling one may add declarations, and may never remove or
change one.** Two projects in one build share a package, and the copy they share is the union of what
they asked for — so a feature that removed a declaration, or gave one a different meaning, would break
whichever of them did not ask for it. A feature that has to take something away is a second package.

Enabling a feature can pull an optional dependency into the graph, that dependency is a consumer of
its own with requests of its own, and those can enable a feature somewhere the first pass had already
settled. The resolution therefore runs again against the answer the round before it produced, until a
round changes nothing. Every round can only add, so it climbs to an answer rather than circling; a
graph that somehow did not settle is refused rather than built against whichever round it stopped at.

### Choosing them on the command line

Three flags, and [`run`, `build`, `build-c`, `build-lib`, `test` and
`deps`](/getting-started/cli/#the-feature-flags) take them, and so does `vendor`:

| | |
|---|---|
| `--features <a,b>` | turn these on, beside `default`; comma-separated, and may be given more than once |
| `--no-default-features` | leave `default` off |
| `--all-features` | turn on every feature this manifest declares |

They are about the **root project**. Which features a dependency gets is decided by the manifest that
depends on it, because a package's author is the one who knows which parts of it their own code needs,
so there is no spelling here that reaches past the project being built.

A name the manifest does not declare is refused rather than quietly selecting nothing, and the refusal
lists what is on offer:

```
this project has no feature 'quick' — a feature has to be declared in sysl.hocon's 'features'
block before it can be asked for. It declares 'default', 'extra'
```

**`sysl test` on the project itself enables every feature the manifest declares**, because gated code
that no build compiles is gated code nobody is testing:

```text
sysl test .
```

```
running 2 tests

/…/app/main.sysl
  ok    the_helper_greets       4ms
  ok    arithmetic_still_works  3ms

2 passed, 0 failed — 7ms
```

**Naming anything explicitly turns that off**, since a command line that asks for a configuration is
asking for that one rather than asking for the default to be widened:

```text
sysl test . --no-default-features
```

```
running 1 test

/…/app/main.sysl
  ok    arithmetic_still_works  3ms

1 passed, 0 failed — 3ms
```

### What the manifest refuses

Four things, and each names what to write instead. **A feature naming a dependency that is not
optional**, which reads as a feature that turns something on and is not one, the entry being taken
whatever anybody asks for:

```
sysl.hocon: 'features.greeting' names the dependency 'helper', which is not optional — a
feature turns an optional dependency on, and this one is taken whatever is asked for. Write
'optional = true' in that dependency's entry, or drop it from the feature
```

**An optional dependency no feature names**, which nothing could ever reach:

```
sysl.hocon: 'helper' is an optional dependency no feature names — an optional dependency is
reached only by the feature that turns it on, so nothing would ever build it. Name it in a
'features' entry, or drop its 'optional = true'
```

**A member that is neither a dependency of this package nor a feature of it**, which is what a
misspelling looks like from here:

```
sysl.hocon: 'features.server' names 'llhttp', which is neither a dependency of this package nor
a feature of it — a feature turns on things this manifest declares, so 'llhttp' would select
nothing
```

**Features that turn each other on**, since following the implications has to reach an end:

```
sysl.hocon: the features here turn each other on — 'server' turns on 'tls', which turns on
'server'. A feature may imply another, but following the implications has to reach an end
```

All four are read when the manifest is, so they stop a build before anything is fetched — which is
the same point as the pruning: what a feature decides is decided before the network is touched.

## Options

A feature turns a part of a package on. **An option sizes or tunes a part that is always there** — how
many tasks a kernel schedules, how deep a queue is, whether a driver logs — and it has a value rather
than being on or off. A package declares each of its options with a type and a default:

```hocon
package { name = "kernel", version = "0.1.0" }

options {
  max_tasks { type = usize, default = 16, range = [2, 256], doc = "how many tasks may exist at once" }
  trace     { type = bool,  default = false }
}
```

| key | says | |
|---|---|---|
| `type` | an integer type (`usize`, `u8`, `int`, `i64`, any `iN` or `uN`), `bool` or `string` | required |
| `default` | the value the package is built with where no consumer sets one | required |
| `range` | `[low, high]`, both ends included; integer options only | optional |
| `values` | the only values the option may have, `[8, 16, 32]`; integer and string options, not with `range` | optional |
| `macro` | the C macro the [config header](#the-config-header) gives the option's value | optional |
| `doc` | what the option is for | optional |

**The package's own files read each option as a constant, `option_<name>`, of the declared type.**
It is a constant in every sense the language has: it can size an array, appear in an `@assert`, and
fold wherever a literal would:

```text
module kernel

val tasks: [option_max_tasks]u32 = [0; option_max_tasks]

@assert(option_max_tasks % 2 == 0, "max_tasks must be even")

capacity() -> usize = tasks.len
tracing() -> bool = option_trace
```

As with a feature's `feature_x`, **the name is visible in the package that declared the option and
nowhere else**. A consumer that writes `option_max_tasks` is told that no such name exists, because
the constant belongs to the package's files rather than to its interface.

### What a consumer sets

A dependency entry sets values by name:

```hocon
dependencies {
  kernel { path = "../kernel", options = { max_tasks = 8 } }
}
```

```text
println(kernel.capacity(), kernel.tracing())
```

```
8 false
```

The entry sets only what it names; `trace` keeps its default. **A package's own manifest gives
defaults and never values** — `options` in its own file is a declaration, and the only place a value
is chosen is a consumer's entry.

### The project being built decides

A package is compiled once per build, so each option has one value across the whole graph. **The root
project's entry wins** wherever it sets one. An intermediate package's value applies only where the
root sets none, and where two intermediate packages set different values with the root silent, the
build is refused and both are named:

```
'github.com.e.mid_a' sets the option 'slots' of 'kern' to 4, and 'github.com.e.mid_b' sets it to 6 —
a package is built once, with one value for each option, so this project decides: set it in this
project's own entry for 'kern'
```

**The root configures a package it does not import directly by giving it an ordinary dependency
entry.** The entry is matched to the package by its coordinate, or by the directory a `path` names —
never by the label — so `kernel2 { git = "github.com/e/kernel", version = "0.1.0", options = { … } }`
configures the same package a dependency reaches as `kernel`.

### Hex, binary and octal, and `values`

An integer is written in decimal or as `0x…`, `0b…` or `0o…` (a leading `-` is allowed), in a
default, a range, a `values` list and a consumer's entry alike: `vid = 0x2E8A` is 11914 wherever it is
read. `values` lists the only values an integer or string option may have, and the default and every
setting are held to it:

```hocon
options {
  ep0_size { type = u8, values = [8, 16, 32, 64], default = 64, macro = "CFG_TUD_ENDPOINT0_SIZE" }
}
```

```
this project sets the option 'ep0_size' of 'usb' to 12, which is none of the option's values [8, 16, 32, 64]
```

### An option inside a feature

A feature block may declare `options`. **Such an option exists only while its feature is on.** Outside
the feature it is named `<feature>.<option>`, so `cdc.ports` and `host_cdc.ports` do not collide; the
package's source reads it as `option_cdc_ports`.

```hocon
features {
  cdc { options { rx_buffer { type = u16, default = 256, range = [64, 4096], macro = "CFG_TUD_CDC_RX_BUFSIZE" } } }
}
```

```hocon
dependencies {
  usb { path = "../usb", features = [cdc], options = { cdc.rx_buffer = 512 } }
}
```

Setting one while its feature is off is refused, naming the feature, and an option of a feature that
is off writes nothing to the config header, so the C's own `#ifndef` default stands. A suite sets one
the same way (`--option cdc.rx_buffer=512`).

### Options in `#if`

A `bool` option that is `true` is an `#if` symbol, `option_<name>`, beside `feature_<name>`; one that
is `false`, or belongs to a feature that is off, is false. The other types stay constants, which `if`,
`match`, array sizes and `@assert` already fold.

```text
#if option_trace
tracing() -> bool = true
#else
tracing() -> bool = false
#endif
```

### The config header

A package whose manifest names a `macro` (on an option or a feature) or has a `config` block gets a
generated header, `sysl/<package>.h`. It is a build output: written at each build into
`.sysl/out/<target>/include/<configuration>`, a directory named by a digest of the headers' text (so two
builds of one project under different features or options never share a file; `--emit config` prints
the path used), never into the sources, and that directory is on the include path of every C file in
the build, so a package's C and its consumers' read the same values (they are ABI:
`configUSE_16_BIT_TICKS` changes `TickType_t`). The package's own config header `#include`s it where it
likes:

```c
#include "sysl/usb.h"
#if CFG_TUD_CDC_RX_BUFSIZE > 1024
#error "usb: the serial buffer is too large for this part"
#endif
```

The header holds, in this order: the package's options that name a `macro`; each feature that names
one, as `1` while it is on and `0` while it is off; the options of the enabled features; and the
`config` lines of the package, then of the target being built, then of each enabled feature. A `bool`
is written `1` or `0`, an integer as a decimal literal, a string as a C string literal, and a `config`
value as the C tokens it is written with (`"\"x.h\""` for a string). A macro set by two enabled
features is refused, even to one value.

```hocon
config {
  CFG_TUSB_OS = OPT_OS_NONE
  CFG_TUSB_MEM_ALIGN = "__attribute__((aligned(4)))"
}
```

```c
/* written by sysl from usb 0.1.0's settled configuration */
#define CFG_TUD_ENABLED 1
#define CFG_TUD_CDC_RX_BUFSIZE 512
#define CFG_TUSB_OS OPT_OS_NONE
#define CFG_TUSB_MEM_ALIGN __attribute__((aligned(4)))
```

`sysl build --emit config` prints the path of every header the build wrote and `--emit
config:<package>` one of them; the build still runs, so what is shown is what it used. `--emit link`
prints the [generated linker script](#a-script-made-from-the-manifests)'s, and `--emit all` both.

### What is refused

Everything is checked when the manifests are read, before anything is compiled. A value is held to
the declaration: **a name the package does not declare**,

```
this project sets the option 'max_task' of 'kernel', which 'kernel' does not declare — a consumer
may only set an option that package's own manifest names. It declares 'max_tasks', 'trace'
```

**a value of the wrong type** — an integer is a decimal number without quotes, a `bool` is `true` or
`false`, a `string` is quoted — and **a value outside the range**:

```
this project sets the option 'max_tasks' of 'kernel' to 512, outside the option's range [2, 256]
```

A declaration is held to itself the same way: a type an option cannot be, a default its type cannot
hold or that falls outside its range, a range on a non-integer, and a range whose low end is above its
high end are all refused, naming the key. A key an option does not know (`defualt`) is refused rather
than ignored, as one in a dependency entry is: somebody who wrote it believes they set a default.

A value inside the range can still be one the package does not accept, and the package says so in its
own words — the range is the manifest's check, and an `@assert` is the source's:

```
error: assertion failed: max_tasks must be even — the left side is 1
```

### Values and the caches

Two builds of one tree with two values are two programs. The run cache and a source root's kept
artifact each keep one entry per value, so changing a value rebuilds, and changing it back replays the
entry already made. **The key is over the values as the graph settled them, and over every manifest
in the graph whole**, so it does not matter which manifest set a value: one an intermediate package
sets with the root silent moves the key exactly as one the root sets, and so do the features a
dependency entry asks for anywhere in the graph and the version selection settles on. The complete
list is in [the command line § run](/getting-started/cli/).

Options are set only through dependency entries. The root project's own options always take their
defaults — except for its own suite, where
[a `test` block and `sysl test --option`](#testing-a-package-under-its-options) set them.

## What a dependency's modules are called

A package is a tree of modules, and **its modules come in under their own names**. A module is a
directory of source files, so a package holding `sqlite/` is reached exactly as its own documentation
shows it:

```text
sqlite.open("db.sqlite")
```

The name is the *module's*, not the package's — sqlite3's package is called `sqlite3` and its module
is `sqlite`, and reaching the second does not mean saying the first.

**A name is a module path, not a first segment.** Every package published under `sysl-lang` puts its
source under a reverse-DNS prefix, so what it offers is a dotted path:

```text
sh/sysl/table/table.sysl       →  sh.sysl.table
```

`sh/` and `sh/sysl/` hold no source, so neither is a module and neither is a name that package
offers. Two packages laid out this way therefore do not collide, which is the point of the
convention: a project may depend on `sqlite3`, `linenoise` and `table` at once and import all three
under the names their own documentation shows.

A binding covers the module it names and everything below it, so `sh.sysl.table.Style` reaches the
same package and keeps its tail.

### Local names are a decision, and the alternative is a real one

**Nothing in an import line names a coordinate**, and that is chosen rather than incidental. The
alternative — modules qualified by where the package came from, as Go's import paths and Java's
reverse-DNS packages both do — is a serious design and not a strawman: it makes a collision
impossible by construction rather than by refusal.

What it costs is that the coordinate then appears in **every import line in every file**, so
moving a package, forking it, or vendoring it edits every consumer's source instead of one line of
its manifest. sysl takes the half of that design which pays and leaves the half that does not: the
reverse-DNS *layout* convention above is what keeps `sh.sysl.table` and `sh.sysl.sdl3` apart, and it
costs nothing at the import, because the prefix is the module's own name rather than an address.

**What makes a local name safe is the rest of this section.** A collision is refused rather than
resolved silently; a nearer name wins over a name nobody asked for; and `mount` renames a package
for the one consumer that needs it. Those are what a global scheme would have bought, obtained a
different way.

**The cost of the choice is the transitive import**, stated where it arises above: a program may
import through a package that never promised to keep depending on what it depends on. That is the
price of not writing addresses down, and it is the one being paid deliberately.

### Imports are transitive

**A package reached through another is importable too.** Naming one dependency brings its own
dependencies with it, and theirs, however far down the graph they are — so a manifest names what a
project *takes* rather than everything it can see:

```hocon
dependencies {
  syslui-sdl { git = "github.com/sysl-lang/syslui-sdl", version = "0.1.0" }
}
```

is enough to `import sh.sysl.ui`, `import sh.sysl.plutovg` and `import sh.sysl.sdl3`, because the
driver depends on all three.

The reason is that **a package's public surface is made of its dependencies' types**. `syslui-sdl`
hands out a `&Fn() -> &View` and `View` belongs to the toolkit it is built on, so a program that
could not name the toolkit could not call the one function that package exists for. Declaring it
anyway is a line that says nothing the build could not work out.

**Three levels of precedence:**

1. your own modules, and every `--lib` source root's;
2. what your manifest declared;
3. what arrived through something else.

A nearer name wins over one that **arrived through something else**, quietly — a project with its own
`json/`, or a dependency it mounted as `json`, keeps that name however many packages further down
offer one. A name nobody asked for never takes one somebody wrote, and refusing there would mean a
package you have never heard of could break your own module names.

**What the levels do not do is let a nearer name beat one your manifest declared.** A name of your
own and a declared dependency's are both names somebody wrote, so the two meeting is the collision
below rather than a win for the first level. The one way a source root replaces a declared
dependency is by **being** it, which is the override further down.

**Two packages at the *same* level wanting one name is the collision below**, and it is refused
whether they were declared or inherited. Naming one of them yourself is what settles an inherited
pair, since a declared name beats an inherited one.

**A `mount` does not travel.** It is a name its writer chose for their own import lines, so what an
inherited package offers is what its own documentation shows.

The cost is stated rather than hidden: a program may import through a package that never promised to
keep depending on what it depends on, so a library dropping one of its own dependencies can break a
consumer that never named it. Every language with a class path has this, and the ceremony of the
alternative is what people actually complain about.

**Two packages cannot quietly share a name.** If two dependencies both offer a `json`, or one offers
a `json` and your own project has a `json/` directory of source, the build stops and says so rather
than picking one. So does one offering a path *inside* another's — a package offering `sh.sysl` and
one offering `sh.sysl.table` share no name, but an import of `sh.sysl.table` could be read as either,
and resolving it to the longer would be a rule nobody wrote down.

**"Your own modules" includes every `--lib` source root**, since a root's modules are filed under your
project's names rather than under a prefix of their own. So a root holding a module that a dependency
also offers — yours or the root's own — is refused in the same words, and the message names the root
as you gave it. Without that, the root's module answered, the dependency's was unreachable, and the
build was green — the silent winner the whole rule exists to refuse.

**Unless the root is that dependency's package** ([below](#a-source-root-stands-in-for-the-package-it-is)): then it is not a second
claim on the name but the package itself, handed over from a directory instead of a coordinate.

Write a `mount` to say what one of them is called here:

```hocon
dependencies {
  theirs { git = "github.com/edadma/sysl-json", version = "1.4.0", mount = "ejson" }
}
```

which hangs that whole package under one segment, so its `json` is `ejson.json` and your own `json`
is untouched. A mount is yours alone: another project may mount the same package differently, and
both still link one copy of it.

**Two major versions of one library are named as such**, because that collision reads very
differently from an ordinary one:

```text
'json' and 'json' cannot both be imported — github.com.e.json and github.com.e.json.v2 are two major
versions of one library and both are in this graph, and their modules have the same names
```

Selection cannot fold those together — a major above the first is a different coordinate, which is
the whole point of the suffix — while their module names are identical, because a module's name is
its directory. A `mount` is still the answer where you genuinely want both.

### A source root stands in for the package it is

**A `--lib` root that is a coordinate's package replaces that coordinate in the build.** It is the
loop for working on a dependency and the program that uses it at once — Cargo's `[patch]`, Go's
`replace` — and it needs no edit to the manifest:

```text
sysl build . --lib ../geom
```

over a project declaring `g { git = "github.com/e/geom", version = "1.0.0" }` compiles the checkout
in `../geom`, not the published 1.0.0.

**The coordinate is dropped before anything is selected, so nothing is fetched for it.** A package
that has not been published yet, a tag that does not exist, or no network at all does not stop the
build — the coordinate is never reached. Nothing is recorded in `sysl.sum` for it either, since
nothing was fetched to record.

**It wins wherever in the graph the coordinate is named.** A dependency that itself depends on
`github.com/e/geom` is built against the root too, so the program holds one `geom` — the one you
named — rather than your import reading the working copy and the dependency's reading the release.
What the root's own manifest depends on comes with it, as the coordinate's would have. And what could
import the coordinate can import the root: a dependency that reaches `geom` only through another
package, and never names it, still writes `import geom` ([§ Imports are
transitive](#imports-are-transitive)).

**A root is that package when its `package.name` is the coordinate's repository name** — the last
segment of the path, with a major-version suffix set aside, so a root naming itself `json` stands in
for `github.com/e/json` and for `github.com/e/json/v2` alike. That is the one identity both sides
state without anything being fetched: a coordinate names a repository, and a checkout of it — a
clone, a worktree, a fork — carries that repository's manifest. Comparing modules would need the
coordinate's tree, which is the fetch an override exists to avoid; and a dependency's label is a name
each consumer chooses for itself, so two manifests may spell one package two ways.

**Overriding is not the silent winner the collision rule refuses**, because nothing about it is
silent: `--lib` is something you typed, naming the directory that wins. A root that is **not** the
package — one that merely holds a module the coordinate also offers — is still refused, and the
refusal says what would have made it an override:

```text
'geom' is both a module of the source root '../shapes' and one github.com.e.geom offers — give the
dependency a 'mount' to say what it is called here. A source root stands in for a coordinate only when
it is that package — when its sysl.hocon names it 'geom'
```

A `mount` on the stood-in dependency still renames it for the manifest that wrote one.

**A `path` dependency stands in by the same rule.** A directory any manifest of the graph names, whose
`package.name` is a coordinate's repository name, is that package wherever the coordinate is named —
nothing is selected or fetched for it, and every edge naming it reaches the directory. A board
checked out beside the network stack and the C library both use names the two by `path`, and the
stack's own `cstd { git = "github.com/you/cstd", version = "0.1.0" }` reads the board's checkout:

```hocon
dependencies {
  lwip { path = "../lwip" }
  cstd { path = "../cstd" }
}
```

It is the same decision `--lib` makes, written in the manifest instead of on the command line, and it
holds for the same reason: the directory was named on purpose, and a graph holding two copies of one
package — the checkout and the published release — is the outcome nobody wanted. A `--lib` root that
stands in for the coordinate as well wins, being the later and more explicit of the two. A directory
naming itself anything else is not the package, and the coordinate is fetched as ever beside it.

## `sysl.sum`

`sysl.sum` sits beside `sysl.hocon` and **should be committed**. It records a content hash for
each package and version the project resolved, and a fetch whose content does not match is refused:

```text
github.com/edadma/sysl-json v1.4.0 sha256:6f1b…
```

What it protects against is the class of change a version number cannot describe — a tag moved to
point at different commits, a repository rewritten, a mirror serving something other than what the
author published. In all three the version number is exactly what it was.

The hash covers every file of the package except a `.git` anywhere in it and the root's own `.sysl/`,
which is what building the package leaves beside it: a package that has been built hashes the same as
one that has not. A `.sysl` further down is an ordinary directory and is covered.

It is the SHA-256 of a listing with one line per file, sorted by path: the file's own SHA-256, two
spaces, and its path from the package root. **A symbolic link has a line of its own**, and which line
depends on where it leads:

| the link leads to | its line opens with |
|---|---|
| a file | the SHA-256 of that file's contents, as if the file stood there |
| a directory | `link:` and the SHA-256 of the target as the link writes it (`../docs`) |
| nothing, or round to itself | the same: `link:` and the SHA-256 of the target |

A link to a directory is not followed, since the directory's own files are listed where they are.
Pointing it somewhere else changes the hash, and so does replacing it with a file holding the same
text. **A link that leads out of the package is refused unless it leads to a file**: a package is
fetched whole, and what is outside it was never published.

```text
cannot hash 'site/shared' — it is a link to '../../shared', which leads out of the package, and what a package is built from has to be inside it
```

A walk of a package or a project for its modules does follow a link to a directory, and reads the
directory under the link's own name. A link back to a directory that holds it is passed over.

It is **not a lockfile**: version selection is already a function of the manifests, so there is
nothing to record about which versions were chosen. The first time a package is seen it is trusted
and recorded; reviewing the line that appears is the part a person does. A `path` dependency gets no
entry, because a directory beside you is expected to change.

**A workspace has one `sysl.sum`, at its root**, covering every member: a member's build reads and
writes that file, and a [workspace member](#workspaces) depended on by name gets no line, being a
directory of the same checkout.

**A build only ever adds a line.** Move a dependency from 0.1.0 to 0.3.0 and the 0.1.0 line stays,
alongside every version any earlier build resolved. A build does not prune, because it resolves only
the part of the graph its `--features` turn on: it would drop the lines of every feature it was not
asked for, and the next build with that feature on would write them back.

`sysl tidy` is what removes them. It resolves the project's whole graph — every feature the manifest
declares, and `dev_dependencies` as well as `dependencies` — and rewrites `sysl.sum` to exactly the
packages that resolution reads, saying what it dropped:

```text
sysl tidy
removed github.com/sysl-lang/skitter v0.1.0
removed github.com/sysl-lang/sdl3 v0.3.0
```

A line that stays is the line that was there, hash and position unchanged, so the diff it makes is
removals and nothing else. It fetches only what a build of the same graph would fetch, a package
with no line yet is recorded exactly as a build would record it, and a file that is already tidy is
left alone with nothing printed. A version that resolution reads on its way to a higher one keeps
its line, since every build reads it again. A project that depends on nothing, or only on paths, is
tidy with no `sysl.sum` at all, which is what a build leaves for it.

`sysl tidy --check` asks the same question and writes nothing. It fails, naming the lines it would
remove or add, when the file is not tidy, which makes it the check a CI job runs:

```text
sysl tidy --check
would remove github.com/sysl-lang/skitter v0.1.0
sysl: error: sysl.sum is not tidy — 'sysl tidy' rewrites it to what this project resolves to
```

It is refused where there is no `sysl.hocon`, since only a project with a manifest resolves
anything to record.

## Adding one, and vendoring the lot

A dependency is a line in `sysl.hocon` and you may write it yourself, but `sysl add` is what
settles the two things you would otherwise go and look up — how the coordinate is spelled and what
the newest tag is:

```text
sysl add github.com/sysl-lang/sdl3
sysl add github.com/sysl-lang/sdl3@0.3.1
sysl add github.com/e/mono --member geom
```

`--member <name>` asks for [one member of the repository's
workspace](#depending-on-one-member-of-another-repository) by its `package.name`; it lands as `git`
and `member`, labelled by that name, at the member's own newest tag (`geom/v…`). A directory written
onto the coordinate (`github.com/e/mono//geom`) is refused, naming `--member`.

The version comes from `git ls-remote --tags`, so it works for any host a build can clone from. The
manifest is rewritten one run of bytes at a time, which is why your comments and layout survive it,
and the result is read back before it is written — a rewrite that produced something unreadable
leaves the file exactly as it was. Nothing is fetched; the next build does that. `sysl add` is
`sysl config dep add` under a shorter name; [`sysl config`](/reference/config/) edits the rest of the
manifest the same way.

`sysl vendor` puts everything the project resolves to into a `vendor/` directory beside the manifest:

```text
sysl vendor .
```

**It is the machine's package cache moved into the project** — the same layout, the same resolution,
the same `sysl.sum`. Each package is copied out of the machine's cache, fetched there first if it
was not, and the copy is checked against its `sysl.sum` line before it is put in place. A project that has a `vendor/` builds with the network off, and the directory
being there is the whole of what turns that on: nobody has to be told, and no flag has to be passed.
It is not part of the project's own source, exactly as [`examples/`](#a-package-may-carry-examples)
is not, so nothing in it is compiled as one of your modules.

Commit it where you want a build that an upstream disappearing cannot break; leave it out where you
would rather fetch. A `path` dependency is not vendored and cannot be — it is a directory you are
editing beside this one, which is why nothing keeps a sum for it either.

## Workspaces

**A workspace is several projects in one repository, resolved as one.** The root manifest lists
the members, and the list is the whole declaration:

```hocon
workspace = ["compiler", "tools/*", "examples/board-probe"]
```

Each entry is a directory relative to the file, and **each member is an ordinary project** with a
`sysl.hocon` of its own — built, tested and depended on exactly as it would be on its own. `*`
stands for one directory level and matches inside a name (`tools/*`, `tools/sysl-*`); a glob takes
the directories it reaches that hold a manifest and passes over the rest, so `tools/*` beside a
directory of images is the ordinary case. Nothing fancier is read: no `**`, no `..`, no absolute
path.

What the workspace adds is three things, and nothing else:

- **one version selection over every member's dependencies**, so no two members can be built against
  two versions of one package;
- **one `sysl.sum` and one `vendor/`, at the workspace root**;
- **members depending on each other by name**, with no fetch, no version and no `sysl.sum` line.

### The root may be a package too

A root manifest with a `package` block is a member itself — the first one — which is the shape of a
package that keeps a probe program or a starter beside it:

```hocon
package {
  name    = "kairos"
  version = "0.1.0"
}

workspace = ["examples/board-probe"]
```

A root with **no** `package` block compiles nothing of its own: it is a list and the files beside
it. It therefore takes no dependencies, since a dependency there would reach no code while a reader
believed every member had it:

```text
sysl.hocon: 'dependencies' in a workspace with no 'package' block reaches nothing — the root compiles nothing of its own, so name each dependency in the member that imports it
```

The list is a list and nothing else. A string, a block or a list of anything but directory names is
refused:

```text
sysl.hocon: 'workspace' is not a list of directories — a workspace is written 'workspace = ["compiler", "tools/*"]', each entry a member's directory relative to this file
```

### A directory holding its own manifest is another project

**A tree stops at any directory below its root that holds a `sysl.hocon`** — the rule Cargo keeps
for a nested `Cargo.toml`. It holds whether or not anything declares a workspace, because a nested
project is a different program either way:

```
kairos/sysl.hocon
kairos/sh/sysl/kairos/kairos.sysl            the package
kairos/probe/sysl.hocon                      another project: not part of the package's tree
kairos/probe/main.sysl
```

That one rule is what lets a repository hold more than one project, and it is also why a workspace
needs no second rule for its members: every member has a manifest, so the root's walk never swallows
one. The C walk stops at the same place. A member's own `examples/` and `vendor/` are left out of
its tree exactly as a root's are.

A project below a workspace root that the list does **not** name belongs to no workspace and builds
as it would anywhere else.

### Depending on another member

A member names another by its `package.name`, with `workspace = true`:

```hocon
dependencies {
  kairos { workspace = true }
}
```

That is resolved to the member's directory — nothing fetched, no version, no `sysl.sum` line — and
the member's own dependencies join the graph as a fetched package's would. `mount`, `optional` and
`features` mean what they mean on any other entry. A coordinate, a path or a version beside
`workspace = true` is refused, the workspace having already said where the member is:

```text
'dependencies.kairos' names 'workspace = true' and a 'git', 'path' or 'version' as well — a workspace member is the directory the workspace lists, at no version, so it is named by the workspace alone
```

**A member's modules are named by its `package.name`**, as a path dependency's are named by its
label: `kairos`'s `sh.sysl.kairos` is `kairos.sh.sysl.kairos` in every member that depends on it.
Two members may not share a name, so two members' modules never collide, and a member never meets
a fetched package of its name, whose modules carry the coordinate instead.

A member that is also published may say where, with `package.repository` — **the repository the
workspace is in** — and is then named exactly as a consumer fetching it names it ([what a
dependency's modules are called](#what-a-dependencys-modules-are-called)). The root package is the
repository itself: with `repository = "github.com/sysl-lang/kairos"` at the root, its module is
`github.com.sysl-lang.kairos.sh.sysl.kairos`. Any other member is the repository and its
`package.name`, as a consumer fetching it [with `member`](#depending-on-one-member-of-another-repository)
names it: `geom` in `github.com/e/mono` gives `repository = "github.com/e/mono"`, and its
`sh.e.geom` is `github.com.e.mono.geom.sh.e.geom`. So moving a package into or out of the workspace
renames none of its symbols. Nothing requires it; a workspace builds the same either way.

`package.repository` is written as a consumer writes `git`; a URL there is refused, and so is a
member written onto the coordinate, which the member's `package.name` already says:

```text
workspace member 'geom' gives 'package.repository' as 'https://github.com/e/geom', which is not a coordinate — it is the repository the workspace is in, written as a consumer writes 'git', 'github.com/you/thing', since it is what the member's modules are named by
```

### Depending on one member of another repository

A coordinate fetches a repository and names its **root** package. A repository that is a workspace
holds other packages too, and a consumer outside it asks for one of them with `member`, **by its
`package.name`**:

```hocon
dependencies {
  geom { git = "github.com/e/mono", version = "1.2.0", member = "geom" }
}
```

`member` is a name, never a directory. The fetch reads the repository's root `sysl.hocon`, expands
its `workspace` list and takes the member called `geom` — wherever it lives, `libs/geom` or
`geometry/core` — so the repository can move its members around without breaking a consumer.
`features`, `optional`, `mount`, `if` and `rev` read as they do on any other entry.

**Each member is released on its own, by a tag of its own**: `version = "1.2.0"` beside `member =
"geom"` is the tag `geom/v1.2.0`, Go's convention for a module in a subdirectory. The repository's
root package keeps its plain `v1.2.0`. So the tags of a repository releasing three members might be:

```text
v1.0.0
geom/v1.2.0
geom/v1.3.0
shape/v0.4.0
util/v0.1.0
```

**A member is a package of its own.** Its modules carry the repository's coordinate and its name:
`geom`'s module `sh.e.geom` is `github.com.e.mono.geom.sh.e.geom` in every consumer. Selection
treats each member as its own package, so two members of one repository may be in one graph at two
tags, each in its own clone under `<cache>/sysl/pkg/github.com/e/mono/@geom/v1.2.0/` and
`…/@shape/v0.4.0/`.

**`sysl.sum` records the repository at the member's tag** — the coordinate as written, the tag
that was fetched, and the hash of what was fetched — and is checked as any other line is:

```text
github.com/e/mono geom/v1.2.0 sha256:…
github.com/e/mono shape/v0.4.0 sha256:…
```

**A member's siblings come from the same repository at the same tag.** Inside its workspace `geom`
names `util { workspace = true }`; fetched, that edge is `util` as it stood at `geom/v1.2.0`, read
from the same clone and covered by the same `sysl.sum` line — what `geom` was released with is what
it is built with. It is a pin of that tag, and [a pin outranks every version](#pinning-a-commit): a
consumer asking for `util` 0.1.0 beside `geom` gets the `util` of `geom/v1.2.0`, and two members
that name `util` at two different tags are refused, since one build holds one copy of it:

```text
github.com/e/mono member util is pinned at two commits — github.com/e/mono member geom asks for geom/v1.2.0 and github.com/e/mono member ring for ring/v0.1.0, and one build holds one copy of a package
```

`sysl deps` lists a member by its repository and its name:

```text
app 0.1.0

github.com/e/mono member geom  1.2.0
    app asks for 1.2.0
github.com/e/mono member util  geom/v1.2.0
    github.com/e/mono member geom asks for geom/v1.2.0
```

**Moving a member in or out of its workspace renames nothing.** A member giving its repository,
`package { name = "geom", repository = "github.com/e/mono" }`, is named
`github.com.e.mono.geom` inside its own workspace too ([above](#depending-on-another-member)), which
is exactly what a consumer fetching it with `member = "geom"` names it.

`member` is a `package.name`, and only a `git` entry's. A directory, or `member` beside a `path` or
`workspace = true`, is refused when the manifest is read:

```text
'dependencies.g.member' is 'libs/geom', which is no package's name — 'member' names a member of the repository's workspace by its 'package.name', never by its directory; leave it out to name the root package
'dependencies.g' names a 'path' and a 'member' — a member is a package of the workspace a 'git' coordinate fetches, and a path dependency names its directory itself: write the member's directory into the 'path'
'dependencies.g' names 'workspace = true' and a 'git', 'path' or 'version' as well — a workspace member is the directory the workspace lists, at no version, so it is named by the workspace alone
```

A missing tag, a repository with no workspace, and a workspace with no member of that name are
refused when the member is fetched:

```text
github.com/e/mono has no tag 'geom/v1.9.9' — a member is released by a tag of its own, '<member>/v<version>', so 'member = "geom"' at version 1.9.9 is fetched at 'geom/v1.9.9'
github.com/e/plain x/v0.1.0 declares no workspace — 'member = "x"' names a member of the workspace a repository's root lists, and this root lists none; leave 'member' out to name the root package
github.com/e/mono nope/v1.0.0 has no member called 'nope' — its workspace's members are 'geom', 'ring', 'shape', 'util'; 'member' names one by its 'package.name'
```

`sysl add github.com/e/mono --member geom` writes the entry at `geom`'s newest `geom/v…` tag. A
`--lib` root or a path dependency stands in for a repository's root package by its `package.name`
([below](#a-source-root-stands-in-for-the-package-it-is)), never for a member.

### One resolution

**Minimal Version Selection runs once, over every member's `dependencies` and `dev_dependencies`
together**, with every optional dependency read — the answer has to hold for any build of any member
with any features. Each member's own build then takes the versions the workspace settled on, so a
member asking for `buf` 1.2.0 beside one asking for 1.4.0 is built against 1.4.0 — and `sysl deps`
of the first lists the second member's claim beside its own, since that is the line explaining a
version it never asked for.

A member's build still compiles **only what it reaches**: the workspace's selection sets floors, it
does not hand a member another member's packages, so a library one member links is never on
another's link line.

**`sysl.sum` and `vendor/` live at the workspace root**, read and written from whichever member is
being built. `sysl tidy`, run anywhere in the workspace, rewrites that one file to what the whole
workspace resolves to.

### Commands

| command | at the workspace root | inside a member | `-p <member>` |
|---|---|---|---|
| `sysl build` | every member, root package first; `-o` refused beside more than one | that member | that member |
| `sysl test` | every member, each suite under `testing <name> (<dir>)`, then one `workspace:` line; a member the target cannot build is skipped | that member | that member |
| `sysl run` | the root package; refused for a root with no `package` | that member | that member |
| `sysl deps` | every member's graph, one after another | that member | — |
| `sysl tidy` | the workspace's `sysl.sum` | the workspace's `sysl.sum` | — |
| `sysl add` | the root package; refused for a root with no `package` | that member's manifest | — |
| `emit-llvm`, `emit-typed`, `build-c`, `build-lib`, `emit-header` | the root package; refused for a root with no `package` | that member | — |

`-p` is also spelled `--package`, and without a path it means the workspace the working directory is
in. A member's build always resolves with the workspace — its versions, its `sysl.sum` — whichever
way it was reached.

```text
sysl test .
sysl test . -p kairos
sysl build -p board-probe
```

A failing member's suite fails the run and the others still run, unless `--fail-fast` was given:

```text
workspace: 3 members tested, 1 failed: probe
```

**A member the target cannot build is skipped at the workspace root.** A member says so in one of
two ways: its manifest's [`package.only_targets`](#a-package-that-builds-for-some-targets-only) leaves
the target out, or its code has an [`unavailable` arm](/reference/inline-assembly/) for it. A member
that takes such a package is unavailable too. The first is known from the manifests before anything
is compiled; the second, where every error a member's build reports is such an arm's. Either way the
member is skipped: its heading is followed by one line giving the reason, it is not counted as
tested, it does not fail the run, and the closing line names it.

```text
testing pico2 (/…/boards/pico2)
skipped — 'pico2' builds only for thumb* ('package.only_targets'), and this build is for 'aarch64-macos'
testing armv7m (/…/arch/armv7m)
skipped — this operation has no answer on aarch64: skiff.arch.armv7m is for Armv7-M cores
workspace: 3 members tested, every one passed; 10 skipped, unavailable on this target: armv7m, armv8m, …
```

Any other error beside the arm's is a mistake, and the member fails with every complaint shown. A
workspace whose every member was skipped tested nothing, says `workspace: no member tested; …`, and
exits 0. Only the whole workspace skips: `-p armv7m`, or a path inside the member, asks for that
member, and its build fails there as it would anywhere — for an off-list member, with the refusal
naming the targets it builds for.

### What is refused

Every one of these is refused by any command that builds any part of the workspace, a member's
included — a list naming a directory that is not there is wrong whichever member is being built.

```text
workspace member 'nope' does not exist — '/…/repo/nope' is not a directory
workspace member 'bare' has no sysl.hocon — a member is a project, and a project is a directory holding one
'workspace' names '../x', which is not a directory below the workspace — a member is written relative to the file declaring the workspace, inside it, with '*' standing for one directory level
workspace member 'a/inner' is inside member 'a' — each member's tree is its own, so one member cannot hold another
workspace members 'a' and 'b' are both named 'twin' — a member is picked and depended on by its 'package.name', so each needs its own
workspace member 'anon' has no 'package.name' — a member is picked with '-p' and depended on by that name
workspace member 'a' declares a workspace of its own — workspaces do not nest, so its members belong in the root's list
'app' names 'ghost' as a workspace dependency, and no member of the workspace is called 'ghost' — the members are 'app', 'geom'
'geom' is a workspace dependency, and '/…/app' is in no workspace — 'workspace = true' names a member of the workspace this project is listed in
```

**Members depending on each other in a cycle** are refused, where every edge of the cycle is a
`dependencies` entry:

```text
workspace members depend on each other in a cycle: a -> b -> a — a member is compiled into the one that depends on it, so one of these edges has to go
```

**A cycle with a `dev_dependencies` edge in it is allowed**, as Cargo allows it. The usual shape is a
library whose suite runs its output through a harness, where the harness is a library of its own that
depends on the one under test:

```hocon
// cc/sysl.hocon
package { name = "cc", version = "0.1.0" }
dev_dependencies { harness { workspace = true } }

// harness/sysl.hocon
package { name = "harness", version = "0.1.0" }
dependencies { cc { workspace = true } }
```

Only `sysl test` of `cc` reads the dev edge ([what a test alone
needs](#dependencies-a-test-alone-needs)); `sysl build`, `sysl run` and every dependent of `cc` never
read `harness` at all. In that test build **the `cc` that `harness` depends on is a second package,
compiled separately from the `cc` under test** — named by the member's prefix, as any member a member
depends on is, and with its own `dev_dependencies` unread, which is what ends the walk. So, exactly as
with Cargo:

- a test calls `harness`, `harness` calls `cc`, and the call reaches `cc`'s code;
- module state is two copies: a `var` the test bumps is not the one `harness` sees;
- a type is two types. A `Token` from `harness`'s `cc` is not the test's `Token`, and since the two
  are spelled alike a diagnostic says where each came from: `declared sh.b8.cc.Token (from the package
  being built) but the value is sh.b8.cc.Token (from the dependency 'cc')`. A harness meant to hand
  values back to the test takes and returns what both sides share (integers, strings, the standard
  module's types);
- an `@export`ed symbol is defined twice and refused, as one symbol with two definitions.

From the command line:

```text
sysl: error: the workspace at '/…/repo' has no member called 'nope' — its members are 'a', 'b'
sysl: error: '-p a' picks a member of a workspace, and '/…/app' is in none
sysl: error: '-o' names one file, and this workspace builds 2 members — pick one with '-p <member>'
sysl: error: '/…/repo' is a workspace with no 'package' block, so it is no project of its own — point at a member's directory, or pick one with '-p <member>'
sysl: error: '/…/repo' is a workspace with no 'package' block, so it takes no dependencies — add it to the member that imports it, 'sysl add <coordinate> <member directory>'
```

## No build scripts, ever

**A package cannot run code at build time.** Not a hook, not a script, not a plugin. `sysl add` and
`sysl build` read and write files and run nothing.

Most of what other ecosystems need build scripts for is compiling vendored C, and sysl already
compiles a library's C declaratively — the linker inputs a package needs are `@link` attributes in
its source, not a program that computes them. What that buys is most of the supply-chain story: a
package that cannot execute during installation cannot exfiltrate anything during installation.

### What the vendored C is compiled with

A C library almost always has compile-time options, and they are the **package author's** decision
rather than the consumer's. Which of miniz's four `MINIZ_NO_*` switches are set is what makes that
package a caller-owned codec with no allocator in it; a program that depends on it has no more
business choosing them than choosing its warning flags.

A `defines` block says so. Each sub-block is a `.c` or `.m` file **the package carries**, named relative to
the package root, and what follows is what that file is compiled with:

```hocon
defines {
  "sh/sysl/miniz/c/miniz.c" {
    MINIZ_NO_MALLOC       = true
    MINIZ_NO_STDIO        = true
    TDEFL_LESS_MEMORY     = 1
  }
}
```

`true` is a bare `-DNAME`, which is what an option tested with `#ifdef` wants. Any other scalar is
`-DNAME=value`, for one tested with `#if`. **`false` is refused**, because a reader would have to
guess between *do not define this* and `-DNAME=0` — and those differ under `#ifdef`. Whichever was
meant can be said exactly: leave the line out, or write `0`.

This is not a general flags channel. It reaches the C a package carries and nothing else: no include
paths (a vendored library's are [the `c` block's](#a-vendored-c-library-left-as-upstream-shipped-it)),
no warning flags, nothing for an installed library's headers. `--define` remains what a
*build* says and applies to every C compilation in it; a `defines` block is what a *package* says
and applies to the file it names. Where both name the same macro the package wins, since the whole
point is that its configuration is not the consumer's to change by accident.

### One key, several files

A key may name its files with braces, as a shell writes them:

```hocon
defines {
  "sh/sysl/miniz/c/{miniz,shim}.c" {
    MINIZ_NO_MALLOC   = true
    TDEFL_LESS_MEMORY = 1
  }
}
```

Several groups multiply out — `"{a,b}/{x,y}.c"` is four files — and expansion happens when the
manifest is read, so nothing further on sees anything but one path and its macros.

**The point is not brevity.** A package whose C shares a configuration would otherwise carry one copy
of the list per file, and every macro in such a list changes a struct's size or deletes a
declaration. Two copies that drift apart are precisely the silent skew this block exists to prevent,
and duplication is how drift starts.

**There is no `*`, and that is deliberate.** A wildcard picks up a `.c` added later without anybody
deciding — the same failure by another road, since the new file joins a set that changes struct
layouts. A brace still names every file it configures; it only says the shared part once.

Nesting (`{a,{b,c}}`) and empty alternatives (`{a,}`) are refused, both saying nothing a flat list
does not. So is a file configured from two blocks, which has no sensible merge — the later would
silently win.

### The path has to name C the package actually carries

A key that matches no carried file stops the build:

```
sysl.hocon: 'defines."sh/sysl/miniz/c/typo.c"' names a file this package does not carry —
the block configures the C the package itself holds, and there is no such C file in this tree
```

This is the one mistake a `defines` block can make that reading the manifest cannot catch. Every
other way of getting it wrong — a key that is not a `.c` or `.m` file, a macro name the preprocessor would
not take, a `false` — is refused when the file is read. A path that is merely *wrong* would compile
perfectly, under the library's defaults, and only a `c const` measuring a configured struct would
ever notice.

It also catches a subtler case: a directory holding no sysl is not a module, so
[the C walk](/reference/ffi/) never collects its `.c` files and nothing compiles them. A block
configuring one is configuring nothing, and now says so.

The path is matched against the files the walk found rather than joined to the package root, which
is what makes the check possible at all — and is also what makes the block work when a package is
built from its own tree with `sysl test .`, where the root as typed and the path as walked are two
spellings of one directory.

### A `c const` block inherits from the C beside it

A `c const` block is measured by compiling a small program the compiler writes itself, so there is
no file in the package for a `defines` key to have named. It reads the headers under **the union of
what the carried C in its own directory is compiled with**.

That is not a convenience. Every option worth setting is one that changes a struct's size or deletes
a declaration, so a probe reading the defaults while the object beside it was built with the options
does not fail — it answers a *different number*:

```
sizeof(tdefl_compressor)     167800   what the object file holds
sizeof(tdefl_compressor)     319352   what a probe under the defaults measures
```

A package exporting the second while linking the first is wrong by 151,552 bytes, and nothing in the
build says a word. Inheriting from the directory is what makes the three translation units of an
ordinary binding — the implementation, the shim and the `c.sysl` — agree by construction.

Two C files in one directory compiled with different macros give their union, which is a shape to
avoid rather than to rely on: a probe cannot be measured under two disagreeing configurations at
once, and nothing can tell which of them the block meant.

### What it does not fix

An upstream header that defines its own option **unguarded** cannot be configured from outside at
all. miniz's does:

```c
#define TDEFL_LESS_MEMORY 0
```

Any definition made before including that header — from a `defines` block, from `--define`, from
anything — is overridden there, with a `macro redefined` warning and no other effect. A vendored
copy has to guard the line. That is one line of difference from upstream rather than a wrapper
header, but it is not nothing, and no mechanism here can remove it.

## A vendored C library, left as upstream shipped it

The C a module carries is found by the walk: a `.c` beside the sysl that declares its `extern`s
([ffi](/reference/ffi/)). An upstream library is not laid out that way. TinyUSB, lwIP, mbedTLS and
littlefs each keep their C in directories holding no sysl, reach their headers through an include
root (`#include "common/tusb_common.h"`), take a configuration header from wherever the integrator
put it, and ship far more C than one build compiles — TinyUSB carries a device driver for each of
some fifty chips. A `c` block says all of that in the manifest, so the tree itself stays **byte for
byte what upstream released**, and an upgrade is a copy of the new release over the old:

```hocon
c {
  tinyusb {
    root    = "c/tinyusb/src"
    include = [".", "../../config"]
    sources = ["tusb.c", "common/tusb_fifo.c", "device/{usbd,usbd_control}.c",
               "class/cdc/cdc_device.c"]
    defines { CFG_TUSB_CONFIG_FILE = "\"tusb_config.h\"" }
  }
}
```

Each key is one library, named for refusals to call it by:

| key | what it says |
|---|---|
| `root` | where the library's tree is, relative to the package root; the package root if left out |
| `include` | the directories its files are compiled with `-I` on, relative to `root`, searched in the order written |
| `include_private` | directories only its own files read, searched ahead of `include` — never the package's shims, probes or dependents |
| `sources` | the `.c` and `.m` files it compiles, relative to `root`: named outright, or by a pattern |
| `exclude` | files taken back out of what the patterns match, by path or by pattern |
| `defines` | the macros every one of them is compiled with, as a `defines` block's are |
| `export` | include roots it publishes to the C of the packages that depend on this one; `true` publishes its `include` roots |
| `libc` | `true` where those roots are the C standard library's headers |

**The list is the whole of what is compiled under the root.** The walk compiles none of the C there,
even in a directory that holds sysl, so a driver nobody listed stays out however the tree is laid
out, and a directory of C no list reaches is not a stray to warn about. A library that lists no
`sources` claims no C: it is a header library, there to be read or published.

**Objective-C is listed as C is.** A `.m` file in `sources`, or as a `defines` key, is compiled on an
Apple target and left out on any other
([ffi](/reference/ffi/#objective-c-on-an-apple-target)), where the entry is still held to naming a file
the package carries. A `.mm` file is refused: Objective-C++ is not supported.

**A pattern is allowed here, where a `defines` key may not use one.** A vendored tree is upstream's
and changes only when somebody re-vendors it, and the diff of that commit shows every file the new
release added — so `src/**/*.c` decides nothing behind anybody's back, while spelling out BearSSL's
277 files would be a list nobody reads. `*` and `?` match within one name, `**` is a whole segment
standing for any number of directories, and braces work as everywhere else. `exclude` takes files
back out:

```hocon
c {
  bearssl {
    root    = "c/bearssl"
    include = ["src", "inc"]
    sources = ["src/**/*.c"]
    defines { BR_USE_URANDOM = 0, BR_USE_GETENTROPY = 0 }
  }
}
```

The rest of the rules are the `defines` block's, for the same reasons:

- **No character class**, and `**` only as a whole segment. A pattern **matching no file** stops the
  build, and so does an `exclude` entry **taking out no file** a pattern matched: each is a path that
  is merely wrong, and either would otherwise build — short of what it meant, or compiling the file
  it meant to leave out. An `exclude` beside no pattern is refused when the manifest is read; leave
  the file out of the list instead.
- **Every path is relative and stays inside the package.** A path is relative to `root`, and **a
  leading `/` makes it relative to the package root instead** — `"/config"` is the package's own
  configuration directory however deep the vendored tree sits, where the relative spelling would be
  `"../../../config"`. There is no way to name the machine's root. `..` may climb while it stays in
  the package, and one that climbs out is refused when the manifest is read.
- **A named file the tree does not hold stops the build**, as does an include or export root that is
  not a directory. The list is everything the library compiles, so a missing file is a typo or an
  upgrade that renamed it, never a file to leave out.
- **An unknown key in a library is refused**, where one at the top of the file is only warned about:
  a misspelt `source` would compile nothing, and the first anybody heard of it would be a link that
  cannot find the library's symbols.
- A file is compiled once, so one listed twice, or by two libraries, is refused; and a library
  declaring none of `sources`, `include` and `export` is a block to delete.

```
sysl.hocon: 'c.tinyusb.sources' names 'c/tinyusb/src/device/usbx.c', which this package does
not hold — a library compiles exactly the files it lists, so a missing one is a mistake rather than
a file to leave out
```

### What the package's own C reads

A library's own files read its `include` roots and are compiled with its `defines`, plus any key of
a top-level `defines` block naming one of them. **The package's other C reads every library's roots
under every library's macros**: the shim beside the sysl, and the translation unit a
[`c const`](/reference/ffi/) block is measured from. A shim including `tusb.h` has to see the
configuration the objects beside it were built with, and a probe measuring a configured struct has
to measure the one the package compiled — the reason a `c const` block inherits from the `defines`
beside it, carried one step further.

A package's include roots come before any `--include-path`: a configuration header is the package's,
and one of the same name elsewhere on the machine is not the one the library was written against.

`include_private` roots are the exception: they are the library's internals (BearSSL's `src/`,
holding `inner.h`), read by its own files and by nothing else. A shim reaching for a header there is
told it is not found.

**A probe the C compiler refuses is the whole report.** Its file loses every declaration it holds, so
going on would report each use of them elsewhere as undefined and bury the one line that explains
them all; the build stops at the refusal, quoting clang.

`sysl build-lib` compiles a package's C exactly as every other command does — the library's list,
its shims, and the roots and macros each is given.

### Publishing headers to the packages that depend on this one

`export` names include roots a package hands on. **Every package that depends on it, directly or
through another, compiles its C with them** — imports are transitive, and so are the headers behind
them — and nothing else does. A package that only publishes headers says so and nothing more:

```hocon
c {
  headers { export = ["include"] }
}
```

**However the package arrived, it publishes the same roots**: fetched by its coordinate, read from a
`path`, or a `--lib` root [standing in](#a-source-root-stands-in-for-the-package-it-is) for the
coordinate. A checkout handed over with `--lib` is that package to the C of everything depending on it,
and the roots of what the checkout itself depends on reach its own C, as they would a fetched copy's.
`sysl build -v` says what each tree took — `c headers: '<tree>' takes -I… from the 2 packages it
depends on`, or `takes no include roots` where nothing it depends on publishes any.

### A consumer's own configuration header

A vendored library is usually written to take its configuration from its integrator: lwIP includes
`lwipopts.h` and `arch/cc.h`, TinyUSB `tusb_config.h`. The package ships a default, in a directory
its `include` names, and a consumer that wants another says where its own are, on the dependency:

```hocon
dependencies {
  lwip { git = "github.com/you/lwip", version = "0.1.0", c_include = ["config"] }
}
```

`c_include` names directories **of the consumer's**, relative to its manifest and staying inside
its project, and they are searched **before the package's own roots** — so the consumer's
`lwipopts.h` stands in for the default and a header it does not supply (`arch/cc.h`) still comes
from the package. They reach every C file of the package: its library's files, its shims, and its
`c const` probes, so a pool size the package measures is the one its objects were compiled with.
They travel with the package's exported roots too, so the consumer's own C including `lwip/tcp.h`
reads the same `lwipopts.h`.

A package is compiled once, so **two consumers each configuring it is refused**, naming both entries.
A `c_include` directory that is not there stops the build.

**The pattern that works: defaults the package guards, overrides the consumer chains to them.** The
package's own `lwipopts.h` gives every option it cares about with `#ifndef`, so each is a default
rather than a decision:

```c
/* the package's config/lwipopts.h */
#ifndef MEMP_NUM_PBUF
#define MEMP_NUM_PBUF 16
#endif
```

The consumer's header of the same name, found first, sets only what it changes and then includes the
package's with `#include_next`, which continues the search after the directory it was found in:

```c
/* the consumer's config/lwipopts.h */
#define MEMP_NUM_PBUF 23
#include_next <lwipopts.h>
```

The consumer then writes three lines rather than a copy of the package's whole configuration, and a
default the package adds in a later release reaches it without an edit.

### A package that supplies the C standard library's headers

A vendored library that includes `<string.h>` has nothing to compile against on a machine with no
libc, and that is what a package written to be one is for. `libc = true` marks its exported roots as
the standard library's:

```hocon
c {
  libc { export = ["include"], libc = true }
}
```

**Where the target has no libc**, the C of every dependent is compiled with the machine's own search
for those headers taken away (`-nostdlibinc`) and these in its place (`-isystem`). clang's own
freestanding headers — `stddef.h`, `stdint.h`, `stdbool.h`, `limits.h` — are kept, being the
compiler's rather than a libc's. **Where the target has a libc the roots are not used at all**: the
program links that libc, and its headers are the ones that describe it.

Two packages in one build supplying them is refused — a file is compiled against one `string.h`, and
there is no telling which was meant.

### The run cache sees all of it

What a library is compiled with is a change to the program, and so is a header in a vendored tree:
`sysl run` and `sysl test` replay no binary built under a different `c` or `defines` block or
`c_include`, against a file a pattern has since started or stopped matching, or against a header
under a library's `include` or `export` roots, or a consumer's `c_include`, that has since changed.
The same holds for every place those blocks may be written below: a macro changed inside a feature,
a target's block, or a consumer's `c_defines` is a different program.

## C under targets and features

A vendored library is usually *a common core plus one port*: TinyUSB is `tusb.c` and the classes plus
a `dcd_<chip>.c`, FreeRTOS is `tasks.c` and `queue.c` plus a port directory and one `heap_N.c`. The
`c`, `defines` and `requires` blocks may therefore be written in four places, from the least specific
to the most:

```hocon
c { … }                                          // the package
targets.thumb-freestanding { c { … } }           // the machine being built
features.cdc { c { … } }                         // while the feature is on
features.cdc.targets.thumb-freestanding { c { … } }   // while the feature is on, for that machine
```

Only the block for the machine being built and only the enabled features contribute; the rest are
read, checked, and ignored. **A feature only ever adds**, and the layers merge by that rule:

- **A list** (`sources`, `exclude`, `include`, `include_private`, `export`) is the union of every
  contributing layer. **Include roots search the more specific layers first**, so a chip's own
  `config/` shadows the generic one. A file listed by two layers of one library is refused, as it is
  within one block.
- **A macro** (in a library's `defines`, or in the per-file `defines` block) is taken from the most
  specific layer that sets it: a feature over a target, a target over the package.
- **A library's `root`** is set in one layer only, because every relative path in every layer resolves
  against it. A layer adding to a library it does not root uses the root the library has.
- **A library named only in a feature** exists while the feature is on.

```hocon
c {
  tinyusb { root = "c/tinyusb/src", include = [".", "/config"], sources = ["tusb.c"] }
}

features {
  rp2040 { c { tinyusb { sources = ["portable/raspberrypi/rp2040/dcd_rp2040.c"], defines { CFG_TUSB_MCU = 1 } } } }
  cdc    { c { tinyusb { sources = ["class/cdc/cdc_device.c"] } } }
}
```

A machine whose block adds a source (`targets.thumb-freestanding { c { tinyusb { sources = […] } } }`)
compiles it for that machine and no other. `sysl build --target thumb-freestanding` builds a package
that way without a host copy of anything.

### Two features, one macro

**One macro set by two enabled features is refused, even when both set the same value.** The build
would be told two things about one macro, and which feature was declared first is no reason for the
other to lose:

```
sysl.hocon of this project: the features 'f1' and 'f2' are both on, and both set the macro 'X' of
'c.lib' — a macro is set by one feature, even when both would give it the same value, so set it in
only one of them, or once in the package's own block outside both
```

A library rooted in two layers, and a file two layers list, are refused the same way and name the
layers. A feature may override a macro the package or a target set; only two features collide.

### A dependency's layers apply to that dependency

A package's `c`, `defines` and `requires` describe **its own C**, so the layers of a dependency apply
to it, selected by the features resolved for it — the union every consumer asked for. Two consumers
asking different members of a `choices` group meet in the group and are refused there. The image keys
(`linker_script`, `entry`, `linker`, `triple`, `capabilities`, `codegen`) stay the root project's.

### A requirement that exists only while a feature is on

`requires` may sit in a feature or a target, so a build for one chip is never asked for another
chip's SDK:

```hocon
features {
  rp2040 { requires.headers.pico_sdk = { note = "the pico-sdk", env = "PICO_SDK_PATH" } }
  stm32h7 { requires.headers.stm32cube_h7 = "STMicroelectronics' STM32CubeH7 tree" }
}
```

A layer's `requires` names `headers` and `pkg_config`; a capability (`requires { os = true }`) is a fact
about the whole package and stays in the package's own `requires`. A requirement written by two
contributing layers must say the same note and the same variable.

### Reaching into a tree the package requires

A path starting `@name/` — in `include`, `include_private`, `export`, `sources` or a library's `root`
— names a directory **under wherever the requirement `name` was answered**, by `--include-path
name=<dir>` or the variable the requirement names. The package says which subdirectories of an SDK it
reads; the consumer answers the requirement once:

```hocon
features {
  rp2350 {
    requires.headers.pico_sdk = { note = "the pico-sdk", env = "PICO_SDK_PATH" }
    c {
      tinyusb { include = ["@pico_sdk/src/rp2350/hardware_regs/include"] }
      pico_hardware {
        root    = "@pico_sdk/src/rp2_common"
        include = ["hardware_irq/include"]
        sources = ["hardware_irq/irq.c"]
      }
    }
  }
}
```

The files are still listed and nothing runs at build time; the headers in such a tree are already code
(inline functions), and `pico_hardware` compiles the two files of the SDK the port calls. A path into a
name no contributing layer declares in `requires.headers` is refused where it is written:

```
sysl.hocon: 'features.rp2350.c.pico_hardware.root' names '@pico_sdk/src', which reaches into a required
tree — and no 'requires.headers.pico_sdk' is written in a layer in force. Declare 'pico_sdk' in
'requires', in this layer or an earlier one
```

An `@name/` path cannot climb out of its tree with `..`.

### A macro the consumer chooses

Some macros are the application's fact and no feature's: a vendor header selects its register map by a
part name (`STM32H743xx`). The consumer says it on the dependency entry, beside `c_include`:

```hocon
dependencies {
  tinyusb { git = "github.com/you/tinyusb", version = "0.1.0", features = [stm32h7], c_defines = { STM32H743xx = true } }
}
```

Every C file of the package is compiled with it. **Two consumers giving one macro different values are
refused**, naming both entries, as two `c_include` are.

### What `--verbose` says

A build asking for every feature (`--all-features`, `sysl test`) leaves out a feature whose `if` does
not hold on the machine. `sysl build -v` says which, and why:

```
sysl: feature 'rp2040' is skipped: its 'if' (thumb && freestanding) does not hold on 'aarch64-macos'
```
