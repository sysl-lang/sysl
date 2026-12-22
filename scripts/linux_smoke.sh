#!/bin/sh
# Prove a Linux tarball works from where it was unpacked: `sysl --version`, a small program built and
# run, and a small package tested. **Run on Linux**, with `clang` installed and nothing else set up.
#
#   sh linux_smoke.sh <tarball> <version>

set -eu

die() { echo "linux_smoke.sh: $*" >&2; exit 1; }

[ $# -eq 2 ] || die "usage: linux_smoke.sh <tarball> <version>"
tarball=$1
version=$2

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
trap 'exit 1' HUP INT TERM
mkdir "$work/prefix" "$work/hello" "$work/package" "$work/package/smoke"
tar -xzf "$tarball" -C "$work/prefix"
sysl=$work/prefix/bin/sysl
unset SYSL_LIB

said=$("$sysl" --version)
echo "$said"
[ "$said" = "sysl $version" ] || die "'sysl --version' answers '$said'"

want='Hello, sysl!
42'
cat > "$work/hello/hello.sysl" <<'EOF'
println("Hello, sysl!")
println(6 * 7)
EOF
cd "$work/hello"

"$sysl" build hello.sysl -o hello
said=$(./hello)
echo "$said"
[ "$said" = "$want" ] || die "the built program printed the wrong thing"

said=$("$sysl" run hello.sysl)
[ "$said" = "$want" ] || die "'sysl run' printed the wrong thing: $said"

cat > "$work/package/sysl.hocon" <<'EOF'
package {
  name = "smoke"
  version = "0.0.1"
}
EOF
cat > "$work/package/smoke/smoke.sysl" <<'EOF'
module smoke

double(n: int) -> int = n * 2
EOF
cat > "$work/package/smoke/tests.sysl" <<'EOF'
module smoke
@tests

@test("doubles")
doubles()
    assert_eq(double(21), 42)
EOF
cd "$work/package"

"$sysl" test . > "$work/test.out" 2>&1 || { cat "$work/test.out"; die "'sysl test' failed"; }
cat "$work/test.out"
grep -qE '^1 passed, 0 failed' "$work/test.out" || die "'sysl test' did not run the one test"

echo "smoke test passed"
