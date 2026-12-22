#!/bin/sh
# The newest glibc symbol version a Linux binary needs, refused when it is past a limit.
#
#   scripts/glibc_limit.sh <limit> <binary>
#
# `glibc_limit.sh 2.35 bin/sysl` prints `GLIBC_2.34` for a binary whose newest needed symbol is 2.34's,
# which loads on glibc 2.34 and anything later. It fails where the binary needs more than the limit,
# needs a `GLIBC_PRIVATE` symbol (which only the glibc it was linked against is sure to have), or names
# no glibc version at all, since nothing has then been checked.
#
# `SYSL_READELF` names the readelf to use; otherwise `llvm-readelf` or `readelf` from the PATH, or
# Homebrew's LLVM.

set -eu

die() { echo "glibc_limit.sh: $*" >&2; exit 1; }

[ $# -eq 2 ] || die "usage: glibc_limit.sh <limit> <binary>"
limit=$1
binary=$2

printf '%s\n' "$limit" | grep -qE '^[0-9]+\.[0-9]+$' || die "'$limit' is not a glibc version"
[ -f "$binary" ] || die "no binary at '$binary'"

readelf=${SYSL_READELF:-}
if [ -z "$readelf" ]; then
    for each in llvm-readelf readelf /opt/homebrew/opt/llvm/bin/llvm-readelf; do
        if command -v "$each" > /dev/null 2>&1; then readelf=$each; break; fi
    done
fi
[ -n "$readelf" ] || die "no readelf: install LLVM, or set SYSL_READELF"

said=$("$readelf" --version-info "$binary") || die "$readelf cannot read '$binary'"
names=$(printf '%s\n' "$said" | grep -oE 'GLIBC_[A-Za-z0-9.]+' | sort -u)
[ -n "$names" ] || die "'$binary' names no glibc version"

case "$names" in
    *GLIBC_PRIVATE*) die "'$binary' needs a GLIBC_PRIVATE symbol" ;;
esac

newest=$(printf '%s\n' "$names" | sed 's/^GLIBC_//' | sort -t. -k1,1n -k2,2n -k3,3n | tail -1)

printf '%s %s\n' "$newest" "$limit" | awk '{
    split($1, have, "."); split($2, most, ".")
    for (i = 1; i <= 3; i++) {
        if (have[i] + 0 < most[i] + 0) exit 0
        if (have[i] + 0 > most[i] + 0) exit 1
    }
}' || die "'$binary' needs GLIBC_$newest, and the limit is GLIBC_$limit"

echo "GLIBC_$newest"
