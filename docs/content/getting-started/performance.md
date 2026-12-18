---
title: Performance
summary: How fast sysl 0.19.0 runs, against C++, C, Rust and Zig on Are We Fast Yet and against C, Rust, Swift, Nim and D on plb2.
weight: 60
---

These are the figures for sysl 0.19.0, measured on an Apple M5 Pro (Mac17,8, 6 performance and 12
efficiency cores, 64 GiB, macOS 27.0.1), with Apple clang 21.0.0 as sysl's backend and as the C and
C++ compiler. sysl was timed on 2026-12-10; the C, C++, Rust and Zig figures on Are We Fast Yet and
the C figures on plb2 were timed on 2026-11-22, and the other plb2 figures on 2026-12-07, all on the
same machine and macOS build. Both suites are published with their methodology and a script that
reproduces them in [sysl-lang/bench](https://github.com/sysl-lang/bench): `awfy/METHODOLOGY.md` and
`awfy/reproduce.zsh` for Are We Fast Yet, `plb2/METHODOLOGY.md` and `plb2/reproduce.zsh` for plb2.

## Are We Fast Yet

The [Are We Fast Yet](https://github.com/smarr/are-we-fast-yet) suite is fourteen small programs
that stress object allocation, virtual calls, collections, strings and floating point. Each language
runs the same algorithm. The run is 30 invocations of 10 iterations per benchmark for C, C++, Rust and
Zig, with the languages alternating, on one thread. A sysl program's speed also depends on where the
linker places its code, which a relink with nothing else changed (a new binary UUID) can move by 9% on
Richards (its sixteen relinks span 36%), so each sysl benchmark is built sixteen times with
`-Wl,-random_uuid`, each build is run three invocations of 10 iterations, interleaved, and the figure
is the mean of the sixteen medians. sysl is built with `--release -O3 --cpu native --lto full`;
C++ and C with `-O3 -flto -mcpu=native`; Rust with `-C target-cpu=native`; Zig with
`-O fast -mcpu=native`.

The geometric mean over the fourteen benchmarks of each language's time relative to C (lower is
faster), fastest first:

| language | geometric mean vs C |
|---|---:|
| C | 1.000 |
| Zig | 1.044 |
| C++ | 1.116 |
| Rust | 1.209 |
| sysl | 1.376 |

The per-benchmark figures follow, with C++ as the baseline.

**The geometric mean over the fourteen benchmarks, against C++ (the baseline), is 1.232 for sysl**
(95% bootstrap interval 1.227 to 1.236): sysl takes 1.23 times as long. The other languages, on the
same scale: C 0.896, Rust 1.083, Zig 0.935. Written the other way, sysl takes 1.38 times as long as
C, 1.14 times as long as Rust and 1.32 times as long as Zig. Below 1 is faster; each cell is
sysl's time per iteration (the mean of its sixteen relink medians) divided by the other language's
median. The interval resamples, for each benchmark, sysl's sixteen relink medians and C++'s saved
iteration times with replacement (2000 resamples) and takes the 2.5th and 97.5th percentiles of the
geometric mean of the fourteen ratios. It covers the relinks and the iterations, not the C++
reference's own link, which was built once.

| benchmark | sysl / C++ | sysl / C | sysl / Rust | sysl / Zig |
|---|---:|---:|---:|---:|
| DeltaBlue | 1.39 | 1.66 | 1.61 | 1.65 |
| Richards | 1.92 | 2.24 | 1.90 | 2.71 |
| Json | 1.32 | 1.96 | 1.50 | 0.78 |
| CD | 1.61 | 1.65 | 1.47 | 1.63 |
| Havlak | 1.18 | 1.65 | 1.53 | 1.67 |
| Bounce | 0.98 | 1.02 | 0.72 | 1.05 |
| List | 1.10 | 1.10 | 1.04 | 1.10 |
| Mandelbrot | 0.99 | 0.99 | 0.99 | 0.99 |
| NBody | 0.91 | 1.05 | 0.51 | 0.95 |
| Permute | 1.28 | 1.26 | 0.79 | 1.24 |
| Queens | 1.77 | 1.81 | 1.52 | 1.64 |
| Sieve | 1.03 | 1.04 | 0.97 | 1.14 |
| Storage | 1.00 | 1.17 | 1.13 | 1.46 |
| Towers | 1.22 | 1.34 | 1.19 | 1.38 |
| **geometric mean** | **1.232** | **1.38** | **1.14** | **1.32** |

**Where sysl is slower.** Richards (1.92 times C++), Queens (1.77), CD (1.61), DeltaBlue (1.39) and
Json (1.32) are the largest gaps, and Permute (1.28), Towers (1.22) and Havlak (1.18) follow. sysl is
faster than C++ on Bounce and NBody and level (within 3%) on Mandelbrot, Sieve and Storage.

**The noise floor.** The medians of one benchmark's sixteen relinks differ among themselves by
1.0% (Mandelbrot) to 36% (Richards), with a standard deviation of 0.3% to 10.3% of the mean (Richards
10.3%, Queens 1.6%, DeltaBlue 1.0%, the other eleven 0.9% or less), and the mean of the
sixteen is good to that deviation divided by four. The geometric mean's own relink noise is about
0.2%. A difference between two sysl builds, or between sysl and another language, smaller than a
benchmark's relink spread is not a difference, and the C, C++, Rust and Zig columns are one build
each, so they carry the same kind of noise unmeasured (a C++ Richards timing repeated on 2026-12-07
read 5% above the one used here).

## plb2

[plb2](https://github.com/attractivechaos/plb2) is four programs (nqueen, matmul, sudoku, bedcov)
written in many languages. The geometric mean of each language's time relative to C (lower is
faster), fastest first:

| language | geometric mean vs C |
|---|---:|
| C | 1.00 |
| D | 1.03 |
| Nim | 1.03 |
| sysl | 1.03 |
| Rust | 1.06 (over three programs) |
| Swift | 1.14 |

The per-program table gives mean wall time in seconds as measured by hyperfine
(`-N --warmup 1`), with the ratio to C in brackets.

| program | C | Rust | Swift | Nim | D | sysl |
|---|---:|---:|---:|---:|---:|---:|
| nqueen | 1.770 (1.00x) | 1.860 (1.05x) | 2.048 (1.16x) | 1.752 (0.99x) | 1.789 (1.01x) | 1.900 (1.07x) |
| matmul | 0.381 (1.00x) | 0.395 (1.04x) | 0.395 (1.04x) | 0.389 (1.02x) | 0.393 (1.03x) | 0.386 (1.01x) |
| sudoku | 1.102 (1.00x) | 1.194 (1.08x) | 1.171 (1.06x) | 1.095 (0.99x) | 1.090 (0.99x) | 1.105 (1.00x) |
| bedcov | 0.609 (1.00x) | | 0.796 (1.31x) | 0.685 (1.13x) | 0.663 (1.09x) | 0.632 (1.04x) |
| **geometric mean vs C** | **1.00x** | **1.06x** | **1.14x** | **1.03x** | **1.03x** | **1.03x** |

Cells that are absent or need a caveat:

- **Zig** has no cells: upstream's programs do not build on Zig 0.17.1, and plb2 has no Zig sudoku or
  bedcov at all.
- **Rust bedcov** prints a wrong answer (8195479573 where C prints 8195494005), so its time is not
  evidence of anything and its cell is empty; the Rust geometric mean is over three programs.
- **D matmul** prints -143.5, right to the one decimal place it prints, and **Nim sudoku** prints the
  same solutions without the blank line after each puzzle.

Toolchains: Apple clang 21.0.0 (`-O3 -fwrapv -flto`), rustc 1.94.0 (`opt-level=3`), Apple Swift 6.4.2
(`-Ounchecked`), Nim 2.4.2 (`-d:release -d:lto`, checks off), LDC 1.43.0 (`-O3 -release`), and sysl
0.19.0 (`--release -O3 --lto full`).

## What sysl 0.21.0 changed

The figures above were timed on sysl 0.19.0 and are not re-timed for 0.21.0. Two measured
improvements landed since, both in what a program carries rather than in the speed of its loops:

- **An empty function body nothing can name is no longer emitted in a library half.** A hello program
  built at `-O0` that uses ten types went from 122 symbols to 112 and from 88,616 bytes to 88,008
  bytes, because the ten `placeholder_told` symbols (empty private bodies) are gone.
- **An interpolation hole's slot frame shrank from 480 to 208 bytes.** A function with many
  holes needs that much less stack.

Further speed improvements are an active area of research and development.
