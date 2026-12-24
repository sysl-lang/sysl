---
title: sysl.args
summary: How argc and argv become a []string, and the two layers that read options out of them.
weight: 90
---

**Every declaration in `sysl.args`, with its signature:** [the generated API page](/api/sysl-args/#index). This page is the argument — what the module is for, and how its pieces fit; that one is the list.

`sysl.args` is three things, in the order a program meets them:

- **`args_of`** turns what the platform hands an entry point into a `[]string`, and **`byte_args_of`**
  into a `[][]u8`. Almost no program writes either name — declaring `main(args: []string)` or
  `main(args: [][]u8)` is what calls it.
- **`Scan`** reads a command line one option at a time and leaves what each one *means* to the
  program. This is the layer a small program wants.
- **`Options`** describes the options in a table and generates the `--help` that documents them.

The two parsing layers are not a beginner's and an expert's. They answer different shapes: a table
is worth writing when the options are many enough that their help text is the point, and a `match` is
better when there are three of them.

## Getting the arguments at all

```
args_of(argc: i32, argv: **u8) -> []string
byte_args_of(argc: i32, argv: **u8) -> [][]u8
```

What the platform hands an entry point is C's pair — a count, and a vector of NUL-terminated byte
runs. What a sysl program asks for is a slice of strings, or of byte slices. Something has to walk the
one and build the other, and doing it **in the library** is what keeps the pair out of every sysl
signature: the two foreign types are named in one place instead of in every program that wants its
arguments.

## Where it is actually called

A program's top-level statements are its entry point, and a declared `main` is the other way of
writing that same place — one that has the thing statements cannot get at: the arguments the program
was started with. A program starts in **one** place, so it writes one or the other, and a program that
wants its arguments puts inside `main` what it would otherwise have written above.

```sysl
main(args: []string)
    println("the work runs here, with", args.len, "argument")
```

```output
the work runs here, with 1 argument
```

Declaring it with a parameter is the whole of what asks for the conversion — the entry point the
compiler lays out is what calls `args_of`, which is why a program that reads its arguments still
contains no mention of this module.

The count is `1` above because the program was started with no arguments of its own. Element zero is
always there, and it is the program's own path — the same convention C has, and the reason a loop
over arguments starts at one:

```sysl
main(args: []string)
    println(args.len)

    for i in 1..<args.len
        println(i, args[i])
```

```output
1
```

Run through the compiler's own driver, **everything after a bare `--` belongs to the program**:

```
$ sysl run report.sysl -- --verbose report.txt
3
1 --verbose
2 report.txt
```

The split is made before sysl's own options are parsed, which is why an argument that looks like one
of sysl's is still the program's.

## The three signatures, and nothing else

`main()`, `main(args: []string)` and `main(args: [][]u8)`. **The parameter's type says what is asked
for.** `[]string` is text, and [stops the program](#what-the-conversion-actually-does) at an argument
that is not UTF-8. `[][]u8` is each argument's bytes exactly as the platform handed them over, for a
program that must take any file name it is given:

```sysl
import sysl.fs.exists

main(args: [][]u8)
    println(args.len)

    for name in args[1..]
        println(name.len, "bytes", exists(name))
```

```output
1
```

The two hold the same arguments in the same order, the program's own path first, and an empty argument
is an empty slice as it is an empty string. [`Scan` and `Options`](#reading-options-the-scanner) read
[either one](#a-command-line-of-bytes). `sysl run` passes on what follows its `--` byte for byte, so a
program run that way is given what the built one would be.

A `const` view is accepted in the same position, `[]const string` or `[]const []const u8`, because a
program that only reads its arguments may say so and it costs the entry point nothing — the two
views are one layout, and what `args_of` yields may stand in for either:

```sysl
main(args: []const string)
    println(args.len)
```

```output
1
```

**A result other than a `Result[unit, E]` is refused**, because it would be an exit status, and an
exit status is not something a sysl signature spells:

```sysl
main() -> int
    0
```

```error
'main' yields nothing or a 'Result[unit, E]', so it may not result in int — a program's exit status is not something a signature can say
```

The one result a `main` may have is [`Result[unit, E]`](/reference/modules/), which is not an exit
status but an error to report: a failure travels out as a value, is printed on stderr, and the status
is `1`.

**The platform's own pair is refused**, which is the refusal this module exists to make unnecessary:

```sysl
main(argc: i32, argv: **u8)
    println(argc)
```

```error
'main' takes either nothing or the program's arguments, as one '[]string' or one '[][]u8', not (int, **byte)
```

**Type parameters are refused**, since the caller is the platform and it has none to give:

```sysl
main[T]()
    println("nothing calls this with a type")
```

```error
'main' is called by the platform, which has no type arguments to give it
```

**And there is one `main` in a program**, wherever it is written — so a module may not declare one
beside the one the program starts at. That is the same reservation C makes and for the same reason:
it is not a name a program calls, it is the name the platform calls, and two of them would leave
which one the program *is* to whichever was emitted last.

```sysl
main()
    println("one")

main()
    println("the other one")
```

```error
'main' is where a program starts, so there is one — a second declaration of it would overload the name, and a program has one beginning rather than a set of them
```

## Reading options: the scanner

`ArgError`, which the scanner and the layer above report through, has `==`, variant by variant and
payload by payload.

`Scan` knows the *shape* of a command line and nothing about which options a program has. It knows
that `--name=value` carries its value with it, that `-abc` is three options in one word, that `--`
ends the options and everything after it is an operand. Deciding what each one means is the `match`.

`scan(args)` skips the zeroth argument, since that is the program's own path and never an option.
`scan_all` reads every word it is given, which is what the examples on this page use — a page's
programs are run with no arguments, so the words have to come from somewhere.

```sysl
import sysl.args.*

read(argv: []string)
    var a = scan_all(argv)
    var verbose = false
    var output = "-"

    loop
        a.next() match
            Ok(Some(Short('v'))) | Ok(Some(Long("verbose"))) -> verbose = true

            Ok(Some(Short('o'))) | Ok(Some(Long("output"))) ->
                a.value() match
                    Ok(v)  -> output = v
                    Err(e) -> println("error:", e.message())

            Ok(Some(Positional(p))) -> println("operand:", p)

            Ok(None) -> break

            Ok(Some(_)) -> println("unknown option:", a.option)

            Err(e) ->
                println("error:", e.message())
                break

    println("verbose:", verbose)
    println("output :", output)
end read

read(["-vo", "out.txt", "one", "--", "-two"])
```

```output
operand: one
operand: -two
verbose: true
output : out.txt
```

Three things in that loop are the whole design.

**The `match` is why to prefer this to a query API.** An option nobody handled is a missing arm, and
[exhaustiveness](/reference/patterns/) makes that a diagnostic — where a `parsed.value("output")`
spelling would hand back a `None` at run time that reads exactly like an option the user did not
pass. `Short('o') | Long("output")` is the arm that reads best: alternatives may bind only the
names every one of them binds, and neither of those two binds any.

**A value is asked for rather than reported.** Whether the next word belongs to the option or stands
on its own is not something the shape can tell — `-o x` is an option and its value, `-v x` is an
option and an operand. Only the program knows, so `value()` is a call it makes on the options that
take one, and all four spellings reach it: `-ox`, `-o x`, `--output=x`, `--output x`. What it takes
is the next word *whatever it looks like*, which is what getopt has always done and what every
program that has had to name a file `-` depends on.

**There is deliberately no `Iterate`**, so `for arg in a` does not compile. A `for` walks a *copy* of
its cursor, so the `value()` call inside the loop would advance a cursor the loop is not reading, and
every option's value would arrive somewhere else. The loop is written by hand and cannot go wrong
that way.

The scanner reports two failures of its own. One is an option whose value is not there; the other is
a value nobody asked for, which is the case a scanner without a `Result` gets wrong:

```sysl
import sysl.args.*

read(argv: []string)
    var a = scan_all(argv)

    loop
        a.next() match
            Ok(Some(Long(n))) -> println("long:", n)
            Ok(Some(Short(c))) -> println("short:", c)
            Ok(Some(Positional(p))) -> println("operand:", p)
            Ok(None) -> break
            Err(e) ->
                println("error:", e.message())
                break
end read

read(["--verbose=yes"])
read(["--output"])
```

```output
long: verbose
error: --verbose takes no value
long: output
```

`--verbose=yes` at a program whose `--verbose` takes nothing cannot be reported as an operand and
must not be dropped — silently dropping it would turn a mistake about what a flag means into a run
that looked successful. It is caught when the program goes on to the next argument, since asking for
a value is precisely what does *not* reveal it.

## Describing a command line

The upper layer adds a table, and what the table buys is the two things a hand-written `match` cannot
generate for itself: a usage text that cannot drift from the options it documents, and one wording
for every failure.

```sysl
import sysl.args.*

var verbose = flag('v', "verbose", "print more about what is happening")
var output  = option('o', "output", "path", "write the result here")
var dry     = long_flag("dry-run", "work out what would happen, and do none of it")

var spec = options("count", [verbose, output, dry],
                   about = "Count what is in a file.",
                   version = "0.1.0",
                   operands = "[file...]")

prints(help(spec))
```

```output
usage: count [options] [file...]

Count what is in a file.

options:
  -v, --verbose        print more about what is happening
  -o, --output <path>  write the result here
      --dry-run        work out what would happen, and do none of it
  -h, --help           show this help and exit
  -V, --version        show the version and exit
```

Six constructors build an option — `flag` and `option` for one written both ways, `long_flag` and
`long_option` for one with no letter, `short_flag` and `short_option` for one with no word — and
three more build the single-dash words of a C compiler's command line, `dash_flag`, `dash_option`
and `prefix_option` ([below](#single-dash-words-and-families)). Only
`name` and the table are required of `options`; `about`, `version` and `operands` are
[defaults](/reference/declarations/#default-parameters-and-named-arguments), so a program writes the ones it has.

**An option is named by the value that declares it**, not by a string or an index:

```sysl
import sysl.args.*

var verbose = flag('v', "verbose", "print more")
var output  = option('o', "output", "path", "write here")
var spec    = options("count", [verbose, output], operands = "[file...]")

parse(spec, ["count", "-v", "-o", "out.txt", "in.txt"]) match
    Ok(Ready(p)) ->
        println("verbose:", p.given(verbose))
        println("output :", p.value_or(output, "-"))
        println("files  :", p.positionals.len)
    Ok(HelpRequested)    -> println("help was asked for")
    Ok(VersionRequested) -> println("the version was asked for")
    Err(e)               -> println("error:", e.message())
```

```output
verbose: true
output : out.txt
files  : 1
```

The alternative spellings were both worse. A string — `p.value("output")` — makes a typo a `None`
that reads like an option nobody passed. An index into the table makes it worse: a wrong number is a
*different option's* value, silently, and it asks a program to keep two lists in step by hand. A
binding is a name, so a typo is `undefined name`.

The table is built **inside a body** rather than at the top level, and that is a rule rather than a
preference: an `Opt` holds strings, and a [module-level `val`](/reference/modules/) whose value is
built while the program runs is refused, since storage that lives for the whole run has nowhere to
write the release its count would need. A program wanting its description at the top level writes a
function returning one.

`p.count` is what a flag given more than once answers, so `-vvv` means what it means everywhere;
`p.value` is `None` for an option that was not given and for one that takes no value however often it
was; `p.positionals` is everything that was not an option, in the order it was written.

### Every value, and everything in order

`p.value` keeps the last value an option took, which is what `-o out` wants. An option that
**gathers** — a C compiler's `-I`, one header directory each time — asks `p.values` instead: every
value, in the order written, and empty where the option was never given. And where the order of
options *among the operands* is the meaning — `-lm` between two objects is the link order —
`p.items` is the whole command line in the order it was written, each entry a `Given` (the `Opt` and
its value, `None` for a flag) or an `Operand`, including what stood after `--`:

```sysl
import sysl.args.*

var inc = option('I', "include", "dir", "add a header directory")
var lib = option('l', "lib", "name", "link a library")
var c   = flag('c', "compile", "compile only")

parse(options("cc", [inc, lib, c], operands = "file..."),
      ["cc", "-Ia", "--include=b", "-I", "c", "a.o", "-lm", "b.o", "-c", "--", "-x.o"]) match
    Ok(Ready(p)) ->
        for d in p.values(inc)
            println("include", d)

        println("last   ", p.value_or(inc, "-"), "of", p.count(inc))
        println("-c has ", p.values(c).len, "values")

        for it in p.items
            it match
                Given(o, Some(v)) -> println("option ", o.long.unwrap(), v)
                Given(o, None)    -> println("flag   ", o.long.unwrap())
                Operand(t)        -> println("operand", t)
    _ -> println("not ready")
```

```output
include a
include b
include c
last    c of 3
-c has  0 values
option  include a
option  include b
option  include c
operand a.o
option  lib m
operand b.o
flag    compile
operand -x.o
```

`--help` and `--version` are never items: a command line holding them comes back as an `Outcome`
instead.

### Values in the option's own word

An ordinary valued option reads its value from wherever the user put it: `-Idir` and `-I dir` are the
same. A C compiler's `-O` is not like that — `cc -O t.c` compiles `t.c`, and `-O 1 t.c` makes `1` an
input file. **`.joined_value()`** marks an option whose value may only stand in its own word: `-O2`,
the `2` of a cluster `-gO2`, or after a long option's `=` (`--std=c11`). A bare `-O` or `--std` never
takes the next word. It is refused, naming the option as it was written and the form its value takes,
unless the option says what a bare use stands for with **`.joined_value_or(bare)`**, the way gcc's `-O`
means `-O1`. The help text shows each one in the form it is written, with the value in brackets where
a bare use is allowed:

```sysl
import sysl.args.*

var opt = short_option('O', "level", "optimisation level").joined_value_or("1")
var std = long_option("std", "standard", "the language standard").joined_value()
var g   = short_flag('g', "debug information")
var spec = options("cc", [opt, std, g], operands = "file...")

for line in [["cc", "-O2", "t.c", "-g"], ["cc", "-O", "t.c", "-g"], ["cc", "-gO3", "--std=c11", "t.c"],
             ["cc", "--std", "c11", "t.c"]]
    parse(spec, line) match
        Ok(Ready(p)) -> println("O", p.value_or(opt, "0"), "std", p.value_or(std, "-"), "file", p.positionals[0])
        Ok(_)        -> println("outcome")
        Err(e)       -> println("error:", e.message())

prints(help(spec))
```

```output
O 2 std - file t.c
O 1 std - file t.c
O 3 std c11 file t.c
error: --std requires its value attached, as in --std=<standard>
usage: cc [options] file...

options:
  -O[<level>]           optimisation level
      --std=<standard>  the language standard
  -g                    debug information
  -h, --help            show this help and exit
```

The refusal is `ArgError.DetachedValue(option, form)`. A program driving the scanner itself asks for
such a value with `a.joined_value()`, which answers `None` rather than reading the next word.

### Single-dash words and families

A C compiler spells most of its options as whole words after one dash — `-pedantic`, `-std=c11`,
`-march=armv8-a` — and gathers two large families under a prefix: `-Wall`, `-Werror=format` and
`-Wno-unused` are all `-W`, and `-fPIC` and `-fno-builtin` are both `-f`. Read as getopt reads them,
`-std=c11` is seven letters. **`dash_flag(name, help)`** and **`dash_option(name, arg, help)`** declare
a single-dash word, and **`prefix_option(prefix, arg, help)`** a family whose every word is one use,
valued the text after the prefix:

```sysl
import sysl.args.*

var pedantic = dash_flag("pedantic", "warn about what the standard forbids")
var std      = dash_option("std", "standard", "the language standard")
var march    = dash_option("march", "arch", "the target architecture").joined_value()
var warn     = prefix_option("W", "warning", "turn a warning on or off")
var linker   = prefix_option("Wl,", "options", "pass these to the linker")
var feature  = prefix_option("f", "feature", "a code-generation feature")
var debug    = short_flag('g', "debug information")
var spec     = options("cc", [pedantic, std, march, warn, linker, feature, debug], operands = "file...")

var line = ["cc", "-pedantic", "-std", "c17", "-march=armv8-a", "-Wall", "-Werror=format",
            "-Wl,-rpath,/opt/lib", "-fPIC", "-fno-builtin", "-g", "t.c"]

parse(spec, line) match
    Ok(Ready(p)) ->
        println("pedantic", p.given(pedantic), "std", p.value_or(std, "-"), "march", p.value_or(march, "-"))
        println("W", p.values(warn), "Wl,", p.values(linker), "f", p.values(feature))
        println("g", p.given(debug), "files", p.positionals)
    Ok(_)  -> println("outcome")
    Err(e) -> println("error:", e.message())

for bad in [["cc", "-march", "armv8-a"], ["cc", "-W", "t.c"], ["cc", "-pedantic=yes", "t.c"]]
    parse(spec, bad) match
        Err(e) -> println("error:", e.message())
        _      -> println("read")

prints(help(spec))
```

```output
pedantic true std c17 march armv8-a
W [all, error=format] Wl, [-rpath,/opt/lib] f [PIC, no-builtin]
g true files [t.c]
error: -march requires its value attached, as in -march=<arch>
error: -W requires its value attached, as in -W<warning>
error: -pedantic takes no value
usage: cc [options] file...

options:
  -pedantic        warn about what the standard forbids
  -std <standard>  the language standard
  -march=<arch>    the target architecture
  -W<warning>      turn a warning on or off
  -Wl,<options>    pass these to the linker
  -f<feature>      a code-generation feature
  -g               debug information
  -h, --help       show this help and exit
```

A single-dash option takes its value after an `=` in its word or, like a long option, as the next
word — `-std c17` — unless `.joined_value()` says it must be attached; `.joined_value_or(bare)` gives
a bare use a meaning, for a single-dash word and a family alike (`-W` standing for `-Wextra`). A
family's value is always in its word, so a bare `-W` is otherwise refused. `-std` and `--std` are
different options, and a table may declare both.

**Which reading a word gets.** A word reaches this only where it stands on its own — never inside a
cluster, never as an option's value (`-o -Wall` writes to `-Wall`), never after `--`. Then the first
of these that applies wins:

1. the whole word after the dash is a declared single-dash name — `-Wall` declared as a `dash_flag`
   beside the `-W` family is that flag;
2. the text before its first `=` names a single-dash option that takes a value (`-std=c11`);
3. it begins with a family's prefix, **the longest where two nest** — `-Wl,-rpath` is `-Wl,` and
   `-Wall` is `-W`, whichever the table declares first;
4. the text before its first `=` names a single-dash flag, which is reported as a value given to an
   option that takes none.

A word matching none is read as letters exactly as before, so `-Wall` with no `-W` family is the
unknown option `-W`, and a table declaring no single-dash words parses every command line as it did.

**Nothing is refused at declaration.** Two families whose prefixes nest are what gcc itself has
(`-W` and `-Wl,`, `-Wa,`, `-Wp,`), so refusing them would refuse the program this exists for, and
longest-match is the rule gcc's own option table follows. A single-dash name that is also a run of
declared letters is no ambiguity either: the declared word wins, and a word that is not exactly it
(`-pedant`) is still read as its letters. The same rule then covers every case — the most specific
declaration that can take the word reads it.

### A command line of bytes

**`parse`, `parse_or_exit`, `scan` and `scan_all` take bytes as readily as text**, so a program whose
`main` takes `[][]u8` hands them its arguments and describes its options as any other does. What the user
wrote comes back in the type it was given: `value`, `values`, `positionals`, `Given` and `Operand` hold
bytes, exactly as they stood, for [`sysl.fs`](/library/fs/#a-path-is-text-or-it-is-bytes) and
[a child](/library/process/#an-argument-that-is-not-text) to take as they are. An option's *name* is text
at either type, being matched against the names in the table.

```sysl
import sysl.args.*

var define = short_option('D', "macro", "define a macro")
var output = short_option('o', "file", "write the result here")
var warn   = prefix_option("W", "warning", "turn a warning on or off")
var spec   = options("cc", [define, output, warn], operands = "<file...>")

val name: []const u8 = [255, u8('.'), u8('c')]

parse(spec, ["cc".bytes, "-DDEBUG=1".bytes, "-o".bytes, name, "-Wall".bytes, "--".bytes, name]) match
    Ok(Ready(p)) ->
        println("same file:", p.value(output).unwrap() == p.positionals[0], p.positionals[0])
        println("macro:", p.values(define)[0] == "DEBUG=1".bytes)
    Ok(_)  -> println("outcome")
    Err(e) -> println("error:", e.message())

val unknown: []const u8 = [u8('-'), u8('-'), u8('n'), 255]

parse(spec, ["cc".bytes, unknown]) match
    Err(e) -> println("error:", e.message())
    _      -> println("read")
```

```output
same file: true [255, 46, 99]
macro: true
error: unknown option --n�
```

A message is always text that can be shown: bytes in an option's name that are not UTF-8 appear as
U+FFFD, as [`from_utf8_lossy`](/library/text/) writes them. The types are generic in what a word is,
with `string` standing where nothing is said, so `Parsed` is the text one and a function handed the
other writes `Parsed[[]u8]`.

### Help and version

`--help` is always offered and `--version` whenever a version was given, along with `-h` and `-V` —
but **only where the program has not claimed the spelling**. A program whose `-V` means verbose keeps
it, and the help text then lists `--version` with no letter rather than taking one that means
something else:

```sysl
import sysl.args.*

var height  = option('h', "height", "n", "how tall")
var verbose = flag('V', "verbose", "say more")

prints(help(options("thing", [height, verbose], version = "2.0")))
```

```output
usage: thing [options]

options:
  -h, --height <n>  how tall
  -V, --verbose     say more
      --help        show this help and exit
      --version     show the version and exit
```

What they do is **reported rather than done**. `parse` neither prints nor stops the program, which is
what keeps it a function of its arguments and what lets a test drive it:

```sysl
import sysl.args.*

var q    = flag('q', "quiet", "say less")
var spec = options("thing", [q], version = "2.0")

say(argv: []string)
    parse(spec, argv) match
        Ok(Ready(_))         -> println("ready")
        Ok(HelpRequested)    -> println("help")
        Ok(VersionRequested) -> println("version")
        Err(e)               -> println("error:", e.message())
end say

say(["thing", "-q"])
say(["thing", "--help"])
say(["thing", "-V"])
say(["thing", "--nope"])
```

```output
ready
help
version
error: unknown option --nope
```

### The conventions, and who applies them

`parse_or_exit` is the one that acts, and its name says so:

- `--help` and `--version` print to **standard output** and exit **0**, because printing them was
  what the program was asked to do — which is what lets `prog --help | less` work.
- A command line that could not be read goes to **standard error** with the usage line and a pointer
  at `--help`, and exits **2** — the status getopt, argp and every parser since reserve for being
  invoked wrongly, as against 1 for running and failing.

```
$ wc --nope
wc: error: unknown option --nope
usage: wc [options] <file>
try 'wc --help' for more information.
$ echo $?
2
```

**The usage line and the help text are separate outputs on purpose.** `usage_line` is the one line;
`help` is the whole thing. Answering a mistyped flag with forty lines of help buries the sentence
saying what was mistyped.

Nothing in the help text is wrapped to a terminal width, which is a deliberate limit: asking how wide
the terminal is means asking the platform, and this is otherwise pure string work that a program with
no `os` capability can still call. A description longer than its column takes the next line.

## Calling it yourself

The function stays public, and there are two reasons — the second of which is the interesting one.

The first is the ordinary one: a program handed an `argv` by something **other than the platform** —
an embedder, a shell it implements, a test that wants to drive its own argument parsing — has
somewhere to go.

```sysl
import sysl.args.args_of
import sysl.text.cstring

var a = cstring("prog")
var b = cstring("--verbose")
var c = cstring("file.txt")
var vec = [a.ptr, b.ptr, c.ptr]
var made = args_of(3, &vec[0])

println(made.len)
println(made[0], made[1], made[2])
println(made[1].len, made[1] == "--verbose")
```

```output
3
prog --verbose file.txt
9 true
```

The second is that **a program can reach the conversion's failure here without starting another one**. A
process may be handed an argument that is not text — [`sysl.process`](/library/process/#an-argument-that-is-not-text)
hands one over, and so does a shell completing a file name — and what happens then is the next section.

## What the conversion actually does

Three things, and each is a decision worth knowing about.

**It finds each run's length by looking for the terminator**, rather than by calling `strlen`. So the
conversion asks the platform for nothing beyond the two values it was handed, which is what lets a
target with no libc still start a program.

**It validates and copies.** A `string` owns what it holds, so an argument outlives the vector it
came from, and nothing a program does to one reaches memory the platform still owns. That copy is
not an oversight to be optimized away later — a borrowed view into `argv` would be a slice whose
owner is the process image, which is a thing no sysl type describes.

**An argument that is not UTF-8 stops the program**, the way `unwrap` does, and it names the byte:

```sysl
import sysl.args.args_of

var bad: []u8 = [255, 0]
var vec = [&bad[0]]
var made = args_of(1, &vec[0])

println(made.len)
```

That program prints

```
panic: command-line argument 0 is not UTF-8 at byte 0
```

on standard error, and aborts, as every [panic](/reference/errors/#what-stopping-looks-like) does. It
is not a checked program on this page for that reason — a non-zero exit is a failure to the harness
— but the message is what a real one prints.

**`byte_args_of` refuses nothing.** It finds each run and copies it the same way, so the same vector is
an answer there:

```sysl
import sysl.args.byte_args_of

var odd: []u8 = [255, 0]
var vec = [&odd[0]]
var made = byte_args_of(1, &vec[0])

println(made.len, made[0].len, made[0][0])
```

```output
1 1 255
```

Putting the check here is deliberate: validation belongs **at the boundary**, so that everything
above it can treat a `string` as well-formed without asking. An argument vector is a boundary, and a
program that asked for bytes made no promise there to check.

## Why it is a module of its own

Two reasons, and both are what a submodule is for.

**Almost nobody writes this name.** A `main(args: []string)` is what asks for the conversion, and
the entry point the compiler lays out is what makes it. A name nearly nobody writes has no business
in the set every file gets for free, so a program that does want it names `sysl.args.args_of` and
says so.

**It cannot live beside the platform externs in [`sysl.sys`](/library/sys/).** This calls `println` and
`exit`, which are `sysl`'s, and `sysl` reaches `sysl.sys` for its printing — putting both in one
module would make the two depend on each other, which the
[acyclic module graph](/reference/modules/) refuses. What is left in `sys` is a **leaf that needs
nothing**, which is what a platform module should be.

That second reason is worth sitting with, because it is a general shape rather than an accident of
this module. A conversion that reports its failure in words is not a leaf, because reporting is
itself a dependency. Splitting it out is what let the thing underneath stay one.

---

Next: [`sysl.sys`](/library/sys/) — the platform seam, and the leaf it was split out to protect.
