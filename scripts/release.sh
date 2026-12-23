#!/bin/zsh
# Cut a release of this compiler: stamp the version, build it three times, prove the last two agree,
# package the second, and prove the package works from where it was unpacked.
#
#   scripts/release.sh <version> [--library <dir>] [--out <dir>] [--expect <sha>] [--repo <dir>] [-O<level>]
#
# `--repo` names the checkout to release, the one holding this script by default -- a dry run points
# it at a throwaway clone.
#
# **zsh, not sh or bash** -- it is run on the machine that builds the macOS tarball, which is a Mac,
# and its arrays and `${var/old/new}` are zsh's. No variable here is called `path` or `status`.
#
# **It publishes nothing.** No tag, no push, no GitHub release, no formula: the last thing it does is
# print those steps, because each one is seen by other people and is the director's to take once the
# tarball has been looked at. What it does do is commit the version stamp on the local branch.
#
# The steps, in order, each timed into `<out>/release.log`:
#
#   1. refuse unless the tree is clean and HEAD is the commit being released (`origin/dev`, or
#      `--expect <sha>`); a rerun on a HEAD that is already the version stamp over that commit is
#      accepted
#   2. stamp `<version>` into `const Version` (`sh/sysl/compiler/main.sysl`) and `package.version`
#      (`package.hocon`), both under the compiler project -- the test beside `main.sysl` holds the
#      two in step -- and commit it
#   3. stage 1: the `sysl` on PATH (or `SYSL_RELEASE_SEED`) builds this tree against the SEED'S OWN
#      library -- `SYSL_RELEASE_SEED_LIB`, else `<seed prefix>/share/sysl/library` -- since the
#      release library may use forms the seed's library has not got and the seed cannot compile, with
#      `SYSL_LIB` unset as the gate runs it; only if that fails, again with a `--lib` overlay of the
#      modules the release library ADDS (`seed_overlay.sh`, which diffs the release library against
#      the seed's)
#   4. stage 2: stage 1 builds this tree against the RELEASE library; **stage 2 is what ships**
#   5. stage 3: stage 2 builds this tree against the release library; stage 2 and stage 3 each
#      `emit-llvm .` and the two texts must be identical -- one source, one library, so a difference
#      is stage 2 having miscompiled itself. Stage 1 against stage 2 is logged and does not decide:
#      built over two libraries, the two may differ honestly
#   6. package `sysl-<version>-darwin-arm64.tar.gz`: `bin/sysl`, `share/sysl/library`, and the TextMate
#      grammar at `share/sysl/editors/sysl.tmLanguage.json` -- a prefix (the binary finds its library
#      beside itself) -- and its sha256
#   7. unpack it to a scratch prefix and, with that prefix's binary and no `SYSL_LIB`: `--version`;
#      build and run a hello program; `sysl test` a small org package; `sysl test <library> --std`
#   8. the Linux leg, once for arm64 and once for x86_64: stage 2 cross-builds the compiler and packages
#      it as `sysl-<version>-linux-<processor>.tar.gz` (`linux_tarball.sh`), against a sysroot of Ubuntu
#      22.04's own packages that step 1 fetches (`linux_sysroot.sh`); then, where
#      `SYSL_RELEASE_LINUX_VM` names a lima instance, the tarball is unpacked and used in a fresh Ubuntu
#      container of that processor there (`linux_smoke.sh`). The instance is an arm64 one, and runs
#      x86_64 through Rosetta (`limactl edit <instance> --rosetta`), which step 1 checks; that run
#      proves nothing about memory ordering, since the machine under it is not an x86_64 one. A tarball
#      that fails the smoke test is renamed `<asset>.failed`
#   9. write a release-notes skeleton into `<out>`, and print the manual steps that remain
#
# **The library** is the in-repo `library/` when this tree has one, and otherwise `--library <dir>`
# or `SYSL_RELEASE_LIBRARY` (the bootstrap's `library/`, or an installed `share/sysl/library`).
#
# **Memory.** A build of this tree peaks at many gigabytes. `SYSL_RELEASE_SLOT=<script>` names a
# wrapper every build and test step is run through, as `zsh <script> <dir> <command...>` -- the
# census's slot script is one -- so a release waits its turn rather than racing a gate.
#
# `-O<level>` is handed to every stage build; without it they take the compiler's own default.
# `--reuse-stage1` keeps a `<out>/stage1` an earlier run left rather than building it again -- the
# seed's build is the slow one -- and says so in the log and the notes.
# `SYSL_RELEASE_PACKAGE` names the package step 7 tests (a git URL or path; `json` by default).

set -u
setopt pipe_fail no_nomatch

die() { print -u2 -r -- "release: $*"; exit 1 }

# --- arguments -----------------------------------------------------------------------------------

version=""
repo=""
reuse_stage1=0
library="${SYSL_RELEASE_LIBRARY:-}"
out=""
expect=""
opt=()

while (( $# > 0 )); do
    case $1 in
        --library) (( $# > 1 )) || die "--library needs a directory"; library=$2; shift 2 ;;
        --out) (( $# > 1 )) || die "--out needs a directory"; out=$2; shift 2 ;;
        --expect) (( $# > 1 )) || die "--expect needs a commit"; expect=$2; shift 2 ;;
        --repo) (( $# > 1 )) || die "--repo needs a checkout"; repo=$2; shift 2 ;;
        --reuse-stage1) reuse_stage1=1; shift ;;
        -O?*) opt=($1); shift ;;
        -*) die "unknown flag '$1'" ;;
        *) [[ -z $version ]] || die "one version, please -- '$version' and '$1'"; version=$1; shift ;;
    esac
done

[[ -n $version ]] || die "usage: scripts/release.sh <version> [--library <dir>] [--out <dir>] [--expect <sha>] [-O<level>]"
[[ $version =~ '^[0-9]+\.[0-9]+\.[0-9]+(-[0-9A-Za-z.-]+)?$' ]] ||
    die "'$version' is not a version -- three numbers, and an optional '-<pre-release>'"

repo=$(cd "${repo:-${0:A:h}/..}" && git rev-parse --show-toplevel) || die "'${repo:-${0:A:h}/..}' is not inside a git checkout"
# **Two layouts, told apart by one file.** Where `compiler/sysl.hocon` (or the older
# `compiler/package.hocon`) exists the compiler is a project of its own under `compiler/`, beside
# `library/`, `docs/` and `scripts/`; otherwise the repository root is the compiler project.
# Everything that builds, emits or stamps uses `proj`.
if [[ -f $repo/compiler/sysl.hocon || -f $repo/compiler/package.hocon ]]; then
    proj=$repo/compiler
else
    proj=$repo
fi

out=${out:-$repo/release-out/$version}
mkdir -p $out || die "cannot create $out"
out=${out:A}
log=$out/release.log
: > $log

seed=${SYSL_RELEASE_SEED:-$(command -v sysl)}
[[ -x $seed ]] || die "no seed compiler: put a 'sysl' on PATH or set SYSL_RELEASE_SEED"

# The library the seed was released with, which is the only one it is known to compile against.
# `:A` follows a brew symlink into the keg, where `share/sysl/library` sits beside `bin/sysl`.
seed_lib=${SYSL_RELEASE_SEED_LIB:-${seed:A:h:h}/share/sysl/library}
[[ -d $seed_lib/sysl ]] ||
    die "no library for the seed $seed: '$seed_lib' is not one -- set SYSL_RELEASE_SEED_LIB to the library that seed was released with"
seed_lib=${seed_lib:A}

slot=${SYSL_RELEASE_SLOT:-}
[[ -z $slot || -f $slot ]] || die "SYSL_RELEASE_SLOT names '$slot', which is not a file"

asset=sysl-$version-darwin-arm64.tar.gz
tarball=$out/$asset
linux_cpus=(arm64 x86_64)
linux_asset() { print -r -- "sysl-$version-linux-$1.tar.gz" }
linux_vm=${SYSL_RELEASE_LINUX_VM:-}

# An earlier run's Linux tarball must not stand beside this run's macOS one if the Linux leg fails.
for cpu in $linux_cpus; do
    rm -f $out/$(linux_asset $cpu){,.sha256,.part,.failed}
done

say() { print -r -- "$*" | tee -a $log }

mmss() { printf '%02d:%02d' $(( $1 / 60 )) $(( $1 % 60 )) }

# One timed step. Its output goes to `<out>/<name>.log`, and a failure names that file.
took=()
step() {
    local name=$1; shift
    local began=$SECONDS
    say "== $name"
    if ! "$@" > $out/$name.log 2>&1; then
        say "FAILED $name after $(mmss $(( SECONDS - began ))) -- see $out/$name.log"
        tail -20 $out/$name.log | tee -a $log
        exit 1
    fi
    local spent=$(mmss $(( SECONDS - began )))
    took+=("$name $spent")
    say "ok $name ($spent)"
}

# A build or a test, run in a directory, through the slot wrapper when there is one.
heavy() {
    local dir=$1; shift
    if [[ -n $slot ]]; then
        zsh $slot $dir "$@"
    else
        (cd $dir && "$@")
    fi
}

# --- 1. the tree ---------------------------------------------------------------------------------

check_tree() {
    local dirty
    dirty=$(git -C $repo status --porcelain) || return 1
    if [[ -n $dirty ]]; then
        print -r -- "the tree is not clean:"
        print -r -- $dirty
        return 1
    fi

    local base=${expect:-origin/dev}
    local want head
    want=$(git -C $repo rev-parse --verify "$base^{commit}") || { print "cannot read '$base'"; return 1 }
    head=$(git -C $repo rev-parse HEAD)

    if [[ $head == $want ]]; then
        print -r -- "HEAD $head is $base"
        return 0
    fi

    # A rerun: HEAD is this version's stamp, one commit over the commit being released.
    if [[ $(git -C $repo rev-parse HEAD^) == $want ]] &&
       [[ $(git -C $repo log -1 --format=%s) == "sysl $version" ]]; then
        print -r -- "HEAD $head is the 'sysl $version' stamp over $base ($want)"
        return 0
    fi

    print -r -- "HEAD $head is not $base ($want) -- release the commit you mean, or pass --expect"
    return 1
}

step 01-tree check_tree
base_commit=$(git -C $repo rev-parse ${expect:-origin/dev})

# What the Linux leg needs from outside, asked for before the long builds rather than after them.
linux_ready() {
    command -v ld.lld || { print "no ld.lld on the PATH, which links the Linux binary ('brew install lld')"; return 1 }
    local cpu
    for cpu in $linux_cpus; do
        sh $repo/scripts/linux_sysroot.sh $cpu || return 1
    done
    [[ -n $linux_vm ]] || return 0
    for cpu in $linux_cpus; do
        limactl shell --workdir /tmp $linux_vm nerdctl run --rm --quiet --platform $(linux_platform $cpu) ubuntu:24.04 uname -m || {
            print "the lima instance $linux_vm runs no $cpu container"
            [[ $cpu != x86_64 ]] || print "an arm64 one needs Rosetta: 'limactl edit $linux_vm --rosetta', with the instance stopped"
            return 1
        }
    done
}

# The processor as a container image's platform names it.
linux_platform() {
    case $1 in
        arm64) print linux/arm64 ;;
        x86_64) print linux/amd64 ;;
    esac
}

step 01b-linux-ready linux_ready

# --- the library ---------------------------------------------------------------------------------

if [[ -d $repo/library/sysl ]]; then
    library=$repo/library
elif [[ -z $library ]]; then
    die "this tree has no library/ -- pass --library <dir> or set SYSL_RELEASE_LIBRARY"
fi
library=${library:A}
[[ -d $library/sysl ]] || die "'$library' is not a standard library (no sysl/ inside it)"
say "library: $library"

library_from="$library"
if git -C $library rev-parse --git-dir > /dev/null 2>&1; then
    # The tarball copies the directory as it stands, so it has to be what its commit says it is.
    [[ -z $(git -C $library status --porcelain -- .) ]] ||
        die "the library at $library has uncommitted or untracked files, and the tarball would ship them"
    library_from="$library at $(git -C $library describe --tags --always --dirty 2>/dev/null) ($(git -C $library rev-parse --short HEAD))"
fi

# --- 2. the version ------------------------------------------------------------------------------

main_file=$proj/sh/sysl/compiler/main.sysl
manifestname=sysl.hocon
[[ -f $proj/$manifestname ]] || manifestname=package.hocon
manifest=$proj/$manifestname
rel=${proj#$repo}
rel=${rel#/}
rel=${rel:+$rel/}

stamp() {
    local text old new

    text=$(< $main_file)
    old=$(grep -m1 '^const Version: string = "' <<< $text) || { print "no 'const Version' in $main_file"; return 1 }
    new="const Version: string = \"$version\""
    [[ $old == $new ]] || print -r -- "${text/$old/$new}" > $main_file

    text=$(< $manifest)
    old=$(grep -m1 '^  version = "' <<< $text) || { print "no package.version in $manifest"; return 1 }
    new="  version = \"$version\""
    [[ $old == $new ]] || print -r -- "${text/$old/$new}" > $manifest

    grep -qxF "const Version: string = \"$version\"" $main_file || { print "the stamp did not take in $main_file"; return 1 }
    grep -qxF "  version = \"$version\"" $manifest || { print "the stamp did not take in $manifest"; return 1 }

    if [[ -z $(git -C $repo status --porcelain) ]]; then
        print -r -- "already stamped $version"
        return 0
    fi

    git -C $repo diff --stat
    local changed
    changed=$(git -C $repo diff --name-only | sort | tr '\n' ' ')
    local expected
    expected=$(print -rl -- ${rel}${manifestname} ${rel}sh/sysl/compiler/main.sysl | sort | tr '\n' ' ')
    [[ $changed == $expected ]] || { print "the stamp touched $changed"; return 1 }

    git -C $repo commit -q -am "sysl $version" || return 1
    git -C $repo log -1 --oneline
}

step 02-version stamp
release_commit=$(git -C $repo rev-parse HEAD)
say "release commit: $release_commit"

# --- 3-5. the stages -----------------------------------------------------------------------------

seed_version=$($seed --version 2>&1)
seed_version=${seed_version%%$'\n'*}
say "seed: $seed ($seed_version)"
say "seed library: $seed_lib"
say "compiler project: $proj"

# Stage 1: the seed, against its own library -- the gate's form, tried first. Only where that fails is a
# `--lib` overlay of the modules the release library ADDS (`scripts/seed_overlay.sh`, a diff of the two
# trees) handed over too: the tree may import an added module, which the seed's library has not got. The
# overlay is the second try and never the first because an added module is new library code, free to use
# forms only this compiler has (`@blocks`), which the seed refuses even where the tree imports none of it.
build_stage1() {
    # `SYSL_LIB` unset, so the seed finds the library beside itself. Only a library named outright
    # (`SYSL_RELEASE_SEED_LIB`, a seed with none beside it) is handed over.
    local lib_env=(-u SYSL_LIB)
    [[ -n ${SYSL_RELEASE_SEED_LIB:-} ]] && lib_env=(SYSL_LIB=$seed_lib)

    print -r -- "seed overlay: none (the gate's form, tried first)"
    heavy $proj env $lib_env $seed build . $opt -o $out/stage1 && return 0

    local ov
    ov=$(sh $repo/scripts/seed_overlay.sh $seed_lib $out/seed-overlay $library) ||
        { print "the seed overlay could not be made"; return 1 }
    [[ -n $(ls -A $ov) ]] || { print "the seed's library has every module the tree adds; stage 1 failed on its own"; return 1 }
    print -r -- "seed overlay: $ov -- $(cd $ov && find . -type f | sort | tr '\n' ' ')"
    heavy $proj env $lib_env $seed build . --lib $ov $opt -o $out/stage1
}

if (( reuse_stage1 )); then
    [[ -x $out/stage1 ]] || die "--reuse-stage1, but there is no $out/stage1"
    say "== 03-stage1 reused: $out/stage1 ($(stat -f %Sm $out/stage1))"
    took+=("03-stage1 reused")
else
    step 03-stage1 build_stage1
fi
step 04-stage2 heavy $proj env SYSL_LIB=$library $out/stage1 build . $opt -o $out/stage2
step 05a-stage3 heavy $proj env SYSL_LIB=$library $out/stage2 build . $opt -o $out/stage3

# `emit-llvm .` from one stage against the release library, into `<out>/<stage>.ll`, the slot
# wrapper's own line dropped so the text is the compiler's.
emitted() {
    heavy $proj env SYSL_LIB=$library $out/$1 emit-llvm . > $out/$1.ll || return 1
    grep -v '^slot .* taken ' $out/$1.ll > $out/$1.ll.tmp && mv $out/$1.ll.tmp $out/$1.ll
    [[ -s $out/$1.ll ]]
}

agree() {
    emitted stage2 || { print "stage 2 emit-llvm failed"; return 1 }
    emitted stage3 || { print "stage 3 emit-llvm failed"; return 1 }

    if ! cmp -s $out/stage2.ll $out/stage3.ll; then
        print "stage 2 and stage 3 emit different text for this tree:"
        diff $out/stage2.ll $out/stage3.ll | head -40
        return 1
    fi
    print -r -- "identical: $(wc -l < $out/stage2.ll | tr -d ' ') lines, $(wc -c < $out/stage2.ll | tr -d ' ') bytes"
}

step 05b-stages-agree agree

# Stage 1 against stage 2, for the record only: built over two libraries they may differ honestly.
if emitted stage1 > /dev/null 2>&1; then
    if cmp -s $out/stage1.ll $out/stage2.ll; then
        stage12="identical"
    else
        stage12="different ($(diff $out/stage1.ll $out/stage2.ll | grep -c '^[<>]') changed lines)"
    fi
else
    stage12="stage 1 could not emit against the release library"
fi
say "report only -- stage 1 vs stage 2 emit-llvm: $stage12"

[[ $($out/stage2 --version) == "sysl $version" ]] || die "stage 2 answers '$($out/stage2 --version)', not 'sysl $version'"

# --- 6. the tarball ------------------------------------------------------------------------------

package() {
    local stage=$out/stage
    rm -rf $stage $tarball
    mkdir -p $stage/bin $stage/share/sysl/editors || return 1
    cp $out/stage2 $stage/bin/sysl || return 1
    cp -R $library $stage/share/sysl/library || return 1
    cp $repo/docs/grammars/sysl.tmLanguage.json $stage/share/sysl/editors/sysl.tmLanguage.json || return 1

    # No AppleDouble files: `-C stage .` makes the tarball a prefix, and brew installs all of it.
    COPYFILE_DISABLE=1 tar -czf $tarball -C $stage . || return 1
    (cd $out && shasum -a 256 $asset > $asset.sha256) || return 1

    tar -tzf $tarball | grep -v '^\./share/sysl/library/.'
    otool -L $stage/bin/sysl
    cat $out/$asset.sha256
}

step 06-package package
sha=$(cut -d' ' -f1 $out/$asset.sha256)
size=$(stat -f %z $tarball)

# --- 7. from the tarball, not the tree -----------------------------------------------------------

prefix=$out/prefix
work=$out/verify
package_src=${SYSL_RELEASE_PACKAGE:-}
if [[ -z $package_src ]]; then
    if [[ -d $HOME/dev/sysl-lang/json/.git ]]; then package_src=$HOME/dev/sysl-lang/json
    else package_src=https://github.com/sysl-lang/json; fi
fi

unpack() {
    rm -rf $prefix $work
    mkdir -p $prefix $work || return 1
    tar -xzf $tarball -C $prefix || return 1
    [[ -x $prefix/bin/sysl && -d $prefix/share/sysl/library/sysl ]] || { print "the tarball is not a prefix"; return 1 }
    ls -la $prefix $prefix/bin $prefix/share/sysl
}

version_check() {
    local said
    said=$(cd $work && env -u SYSL_LIB $prefix/bin/sysl --version) || return 1
    print -r -- $said
    [[ $said == "sysl $version" ]]
}

hello() {
    mkdir -p $work/hello || return 1
    print -r -- 'println("Hello, sysl!")
println(6 * 7)' > $work/hello/hello.sysl

    heavy $work/hello env -u SYSL_LIB $prefix/bin/sysl build hello.sysl -o hello || return 1
    local said
    said=$($work/hello/hello) || return 1
    print -r -- $said
    [[ $said == $'Hello, sysl!\n42' ]] || { print "the built program printed the wrong thing"; return 1 }

    said=$(heavy $work/hello env -u SYSL_LIB $prefix/bin/sysl run hello.sysl | grep -v '^slot .* taken ') || return 1
    print -r -- $said
    [[ $said == $'Hello, sysl!\n42' ]] || { print "'sysl run' printed the wrong thing"; return 1 }
}

# A run's summary is `N passed, M failed[, ...] — Tms`; any failure, or no summary, is a failure.
suite_passed() {
    local summary
    summary=$(grep -E '^[0-9]+ passed, [0-9]+ failed' $1 | tail -1)
    [[ -n $summary ]] || { print "no summary line in $1"; return 1 }
    print -r -- $summary
    [[ $summary == *" 0 failed"* ]]
}

org_package() {
    git clone --quiet $package_src $work/package || return 1
    print -r -- "testing $package_src at $(git -C $work/package rev-parse --short HEAD)"
    heavy $work/package env -u SYSL_LIB $prefix/bin/sysl test . > $out/package-test.out 2>&1
    local rc=$?
    tail -5 $out/package-test.out
    (( rc == 0 )) && suite_passed $out/package-test.out
}

std_suite() {
    heavy $work env -u SYSL_LIB $prefix/bin/sysl test $prefix/share/sysl/library --std > $out/std-test.out 2>&1
    local rc=$?
    tail -5 $out/std-test.out
    (( rc == 0 )) && suite_passed $out/std-test.out
}

step 07a-unpack unpack
step 07b-version version_check
step 07c-hello hello
step 07d-package-test org_package
step 07e-std-test std_suite

package_summary=$(grep -E '^[0-9]+ passed' $out/package-test.out | tail -1)
std_summary=$(grep -E '^[0-9]+ passed' $out/std-test.out | tail -1)

# --- 8. the Linux tarballs -----------------------------------------------------------------------

# A fresh container of the distribution, so that what `apt-get` installs here is the whole list of what
# a user needs.
linux_smoke() {
    local cpu=$1
    local asset=$(linux_asset $cpu)

    COPYFILE_DISABLE=1 tar --no-xattrs --no-mac-metadata -cf - -C $out $asset -C $repo/scripts linux_smoke.sh |
        limactl shell --workdir /tmp $linux_vm nerdctl run --rm -i --quiet --platform $(linux_platform $cpu) ubuntu:24.04 sh -c "
            set -e
            cd /root
            tar -xf -
            apt-get update -qq
            DEBIAN_FRONTEND=noninteractive apt-get install -y -qq clang > /dev/null
            sh linux_smoke.sh $asset $version" && return 0

    mv $out/$asset $out/$asset.failed
    rm -f $out/$asset.sha256
    print -r -- "the Linux tarball failed its smoke test, and is now $out/$asset.failed"
    return 1
}

typeset -A linux_sha linux_size linux_glibc linux_smoked

for cpu in $linux_cpus; do
    step 08a-linux-package-$cpu env SYSL_RELEASE_SLOT=$slot sh $repo/scripts/linux_tarball.sh $cpu $version $out/stage2 $out $opt
    linux_sha[$cpu]=$(cut -d' ' -f1 $out/$(linux_asset $cpu).sha256)
    linux_size[$cpu]=$(stat -f %z $out/$(linux_asset $cpu))
    linux_glibc[$cpu]=$(sed -n 's/^newest glibc symbol: \([^ ]*\).*/\1/p' $out/08a-linux-package-$cpu.log)

    if [[ -n $linux_vm ]]; then
        step 08b-linux-smoke-$cpu linux_smoke $cpu
        linux_smoked[$cpu]="passed, Ubuntu 24.04 with \`clang\` installed"
        [[ $cpu != x86_64 ]] || linux_smoked[$cpu]+=", under Rosetta"
    else
        linux_smoked[$cpu]="NOT RUN"
        say "NOT RUN: the linux-$cpu tarball's smoke test -- SYSL_RELEASE_LINUX_VM names no lima instance"
    fi
done

# --- 9. the notes, and what is left --------------------------------------------------------------

notes=$out/release-notes.md
cat > $notes <<NOTES
# sysl $version — <HEADLINE: one line>

<!-- A skeleton written by scripts/release.sh. Fill in every <...>, delete what does not apply. -->

<ONE PARAGRAPH: what this release is for.>

## Install

\`\`\`
brew install sysl-lang/tap/sysl
\`\`\`

or download \`$asset\` (macOS), \`$(linux_asset arm64)\` or
\`$(linux_asset x86_64)\` (Linux) below and put its \`bin/\` on your PATH; the
compiler finds \`share/sysl/library\` beside itself. On Linux it also needs \`clang\` 16 or newer: \`apt install clang\` on Ubuntu 24.04.

## Behaviour changes (read these first)

- <anything that now accepts or answers differently from $seed_version>

## What changed versus $seed_version

- **The compiler is written in sysl**, built by itself: stage 1 (built by $seed_version against
  its own library) built stage 2, the binary in this tarball, against the release library; stage 2
  rebuilt itself as stage 3, and stage 2 and stage 3 emit identical LLVM text for the compiler's own tree.
- **\`sysl doc\` is built in** and renders Markdown; there is no separate \`sysl-doc\` binary.
- <features>

## Platforms

- **macOS arm64, Linux arm64 and Linux x86_64.** The Linux binaries are cross-built by stage 2 and need
  glibc 2.35 (Ubuntu 22.04) or newer. macOS x86_64 is not built for this release.

## Verified, from the tarball

| check | result |
|---|---|
| \`sysl --version\` | \`sysl $version\` |
| hello, built and run | \`Hello, sysl!\` / \`42\` |
| \`sysl test\` on $package_src | $package_summary |
| \`sysl test share/sysl/library --std\` | $std_summary |
$(for cpu in $linux_cpus; do
      print -r -- "| Linux $cpu: \`--version\`, hello, a package test | $linux_smoked[$cpu] |"
      print -r -- "| Linux $cpu: newest glibc symbol needed | \`$linux_glibc[$cpu]\` |"
  done)
| stage 2 = stage 3 (\`emit-llvm .\`) | identical |
| stage 1 vs stage 2 (report only) | $stage12 |

## Provenance

- commit: \`$release_commit\` (stamp over \`$base_commit\`)
- seed compiler: \`$seed\` — $seed_version, against its library \`$seed_lib\`$( (( reuse_stage1 )) && print -n ' (stage 1 reused from an earlier run)')
- library: $library_from
- \`$asset\`: $size bytes, sha256 \`$sha\`
$(for cpu in $linux_cpus; do
      print -r -- "- \`$(linux_asset $cpu)\`: $linux_size[$cpu] bytes, sha256 \`$linux_sha[$cpu]\`"
  done)
NOTES

say ""
say "== done: $tarball"
say "   size $size bytes, sha256 $sha"
for cpu in $linux_cpus; do
    say "== done: $out/$(linux_asset $cpu)"
    say "   size $linux_size[$cpu] bytes, sha256 $linux_sha[$cpu], smoke test: $linux_smoked[$cpu]"
done
for t in $took; say "   $t"
say "   notes skeleton: $notes"

cat <<STEPS | tee -a $log

== What is left, and NOT done by this script ==

1. Push the stamp and tag it:
     git -C $repo push origin HEAD:dev
     git -C $repo tag -a v$version $release_commit -m "sysl $version"
     git -C $repo push origin v$version

2. The GitHub release (fill in $notes first):
     gh release create v$version --repo sysl-lang/sysl --latest --title "sysl $version — <headline>" --notes-file $notes $tarball $out/$(linux_asset arm64) $out/$(linux_asset x86_64)

3. Hash the asset the release URL serves, not the local file:
     curl -sL -o $out/dl.tar.gz https://github.com/sysl-lang/sysl/releases/download/v$version/$asset
     shasum -a 256 $out/dl.tar.gz
   It must print $sha. The same for the two Linux ones, which must print
$(for cpu in $linux_cpus; do print -r -- "     $linux_sha[$cpu]  $(linux_asset $cpu)"; done)

4. The formula, in ~/dev/sysl-lang/homebrew-tap/Formula: version "$version",
     url "https://github.com/sysl-lang/sysl/releases/download/v#{version}/$asset" (note: sysl-lang/sysl, not sysl-bootstrap)
     sha256 "$sha"
   then commit and push the tap.

5. Install and test it as work:
     sudo -n -u work -H /opt/homebrew/bin/brew update
     sudo -n -u work -H /opt/homebrew/bin/brew install sysl-lang/tap/<formula>
     sudo -n -u work -H /opt/homebrew/bin/brew test <formula>

6. The org sweep, with the tarball's own binary:
     SYSL_LIB=$prefix/share/sysl/library $repo/scripts/org_build_census.sh $prefix/bin/sysl
STEPS
