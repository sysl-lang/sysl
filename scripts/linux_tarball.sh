#!/bin/sh
# Cross-build this compiler for Linux on one processor and package it as
# `sysl-<version>-linux-<processor>.tar.gz`, laid out as the macOS tarball is: `bin/sysl`,
# `share/sysl/library`, and the TextMate grammar.
#
#   scripts/linux_tarball.sh arm64|x86_64 <version> <compiler> <out> [-O<level>]
#
# `<compiler>` is the binary that builds it -- `release.sh` hands over its stage 2, the one the macOS
# tarball ships. The project, the library and the grammar are the checkout's that holds this script.
#
#   SYSL_RELEASE_SYSROOT   the sysroot to link against; by default the one `linux_sysroot.sh` fetches
#   SYSL_RELEASE_SLOT      a wrapper the build is run through, as `zsh <script> <dir> <command...>`
#
# **A tarball of the finished name is a finished tarball.** One from an earlier run is removed before
# anything else, the new one is written as `<asset>.part`, and it takes its own name only when every
# check has passed: the binary is a Linux one for that processor, it needs no glibc newer than 2.35
# (Ubuntu 22.04's), and what the archive unpacks to is what was put in.
#
# Nothing here runs the binary, which this machine cannot; `linux_smoke.sh` does, on Linux.

set -eu

die() { echo "linux_tarball.sh: $*" >&2; exit 1; }

glibc=2.35

[ $# -ge 4 ] || die "usage: linux_tarball.sh arm64|x86_64 <version> <compiler> <out> [-O<level>]"
cpu=$1
version=$2
compiler=$3
out=$4
opt=${5:-}

# The processor as an LLVM triple, a Debian directory and sysl's target spell it, and as `file` does.
case "$cpu" in
    arm64) arch=aarch64; elf=aarch64 ;;
    x86_64) arch=x86_64; elf=x86-64 ;;
    *) die "'$cpu' is not a processor a Linux tarball is made for: arm64 or x86_64" ;;
esac

scripts=$(cd "$(dirname "$0")" && pwd)
repo=$(dirname "$scripts")
library=$repo/library
grammar=$repo/docs/grammars/sysl.tmLanguage.json

mkdir -p "$out"
out=$(cd "$out" && pwd)
asset=sysl-$version-linux-$cpu.tar.gz
part=$out/$asset.part
rm -rf "$out/$asset" "$out/$asset.sha256" "$part" "$out/linux-sysl" "$out/linux-stage" "$out/linux-prefix"
[ -x "$compiler" ] || die "no compiler at '$compiler'"
[ -d "$library/sysl" ] || die "no library at '$library'"
[ -f "$grammar" ] || die "no grammar at '$grammar'"
command -v ld.lld > /dev/null 2>&1 || die "no ld.lld on the PATH, which links the Linux binary ('brew install lld')"

sysroot=${SYSL_RELEASE_SYSROOT:-}
if [ -z "$sysroot" ]; then
    sysroot=$(sh "$scripts/linux_sysroot.sh" "$cpu") || die "the sysroot could not be made"
fi
for each in usr/include/stdio.h usr/include/linux/version.h usr/lib/$arch-linux-gnu/crt1.o \
            lib/$arch-linux-gnu/libc.so.6 usr/lib/gcc/$arch-linux-gnu; do
    [ -e "$sysroot/$each" ] || die "'$sysroot' is not a linux-$cpu sysroot: it has no $each"
done
# `SYSL_EXTRA_CFLAGS` is split at spaces.
case "$sysroot" in
    *[[:space:]]*) die "the sysroot's path '$sysroot' holds a space" ;;
esac
echo "sysroot: $sysroot"

built() {
    if [ -n "${SYSL_RELEASE_SLOT:-}" ]; then
        zsh "$SYSL_RELEASE_SLOT" "$repo/compiler" "$@"
    else
        (cd "$repo/compiler" && "$@")
    fi
}

built env SYSL_LIB="$library" SYSL_EXTRA_CFLAGS="--sysroot=$sysroot -fuse-ld=lld" \
    "$compiler" build . --target "$arch-linux" $opt -o "$out/linux-sysl" || die "the Linux build failed"
[ -f "$out/linux-sysl" ] || die "the Linux build wrote no binary"

what=$(file -b "$out/linux-sysl")
echo "$what"
case "$what" in
    ELF\ 64-bit*"$elf"*) ;;
    *) die "the build is not a Linux binary for $cpu: $what" ;;
esac

newest=$(sh "$scripts/glibc_limit.sh" $glibc "$out/linux-sysl") || die "the binary would not run on glibc $glibc"
echo "newest glibc symbol: $newest (limit GLIBC_$glibc)"

stage=$out/linux-stage
mkdir -p "$stage/bin" "$stage/share/sysl/editors"
cp "$out/linux-sysl" "$stage/bin/sysl"
chmod 755 "$stage/bin/sysl"
cp -R "$library" "$stage/share/sysl/library"
cp "$grammar" "$stage/share/sysl/editors/sysl.tmLanguage.json"

# Root owns every file, so unpacking as root into `/usr/local` does not hand them to some local user;
# and no AppleDouble files or macOS attributes, which GNU tar warns about one by one.
COPYFILE_DISABLE=1 tar --no-xattrs --no-mac-metadata --uid 0 --gid 0 --uname root --gname root \
    -czf "$part" -C "$stage" . || die "the tarball could not be written"

mkdir "$out/linux-prefix"
tar -xzf "$part" -C "$out/linux-prefix" || die "the tarball does not unpack"
diff -r "$stage" "$out/linux-prefix" || die "the tarball does not unpack to what was packed"
[ -x "$out/linux-prefix/bin/sysl" ] || die "the tarball's bin/sysl is not executable"

sum=$(shasum -a 256 "$part" | cut -d' ' -f1)
echo "$sum  $asset" > "$out/$asset.sha256"
rm -rf "$stage" "$out/linux-prefix" "$out/linux-sysl"
mv "$part" "$out/$asset"
cat "$out/$asset.sha256"
