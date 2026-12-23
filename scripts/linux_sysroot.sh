#!/bin/sh
# The Linux sysroot a release is cross-built against, for one processor: glibc 2.35 and its headers, the
# kernel's headers, and gcc's startup files, unpacked from Ubuntu 22.04's own packages.
#
#   scripts/linux_sysroot.sh arm64|x86_64 [<pins file>]
#
# Prints the sysroot's directory, and nothing else, on stdout.
#
# Every package is named in `linux_sysroot.<processor>.pins` by its exact version and SHA-256, and one
# whose hash differs is refused. The sysroot goes in a cache outside the repository, under a name that
# holds the hash of the pins and the layout, so changing either makes a new one. It is unpacked beside its final name
# and renamed into place last: a directory of that name is always a whole sysroot.
#
#   SYSL_SYSROOT_CACHE    the cache directory; `$XDG_CACHE_HOME/sysl-release` or `~/.cache/sysl-release`
#   SYSL_SYSROOT_MIRROR   where the packages come from; by default Ubuntu's archive, which keeps x86_64
#                         at `archive.ubuntu.com` and the other processors at `ports.ubuntu.com`

set -eu

die() { echo "linux_sysroot.sh: $*" >&2; exit 1; }

cpu=${1:-}
case "$cpu" in
    arm64) home=https://ports.ubuntu.com/ubuntu-ports ;;
    x86_64) home=https://archive.ubuntu.com/ubuntu ;;
    *) die "usage: linux_sysroot.sh arm64|x86_64 [<pins file>]" ;;
esac

root=$(cd "$(dirname "$0")" && pwd)
pins=${2:-$root/linux_sysroot.$cpu.pins}
cache=${SYSL_SYSROOT_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/sysl-release}
mirror=${SYSL_SYSROOT_MIRROR:-$home}

[ -f "$pins" ] || die "no pins file at '$pins'"

listed=$(grep -vE '^[[:space:]]*(#|$)' "$pins") || die "'$pins' names no package"
# Raised when the same packages are laid out differently, so that a sysroot cached before is not used.
layout=2
key=$(printf '%s\n' "$layout" "$listed" | shasum -a 256 | cut -c1-12)
sysroot=$cache/ubuntu-22.04-$cpu-$key

if [ -d "$sysroot" ]; then
    echo "$sysroot"
    exit 0
fi

mkdir -p "$cache"
work=$(mktemp -d "$cache/partial.XXXXXX")
trap 'rm -rf "$work"' EXIT
trap 'exit 1' HUP INT TERM
mkdir "$work/root"

printf '%s\n' "$listed" | while read -r want file; do
    deb=$work/$(basename "$file")

    echo "fetching $mirror/$file" >&2
    curl -fsSL --retry 3 -o "$deb" "$mirror/$file" || die "cannot fetch $mirror/$file"

    have=$(shasum -a 256 "$deb" | cut -d' ' -f1)
    [ "$have" = "$want" ] || die "$file has sha256 $have, and the pin says $want"

    # A `.deb` is an `ar` archive, and what it installs is the member `data.tar.<compression>`.
    data=$(ar t "$deb" | grep '^data\.tar') || die "$file holds no data.tar"
    ar p "$deb" "$data" > "$work/data.tar" || die "cannot read $data in $file"
    tar -xf "$work/data.tar" -C "$work/root" || die "cannot unpack $file"
    rm -f "$deb" "$work/data.tar"
done

# A package's link to an absolute path means that path in the installed system, and here it would leave the
# sysroot for this machine's own files. x86_64's `lib64/ld-linux-x86-64.so.2`, which `libc.so` names, is one.
(cd "$work/root" && find . -type l) | while read -r link; do
    target=$(readlink "$work/root/$link")
    case "$target" in
        /*) up=$(dirname "${link#./}" | sed -e 's|^\.$||' -e 's|[^/][^/]*|..|g')
            ln -sfn "${up:-.}$target" "$work/root/$link" ;;
    esac
done

# Two runs at once each unpack their own; the loser of the rename uses the winner's.
if ! mv "$work/root" "$sysroot" 2>/dev/null; then
    [ -d "$sysroot" ] || die "cannot move the sysroot to $sysroot"
fi

echo "$sysroot"
