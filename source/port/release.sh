#!/bin/bash
# Linux x86-64. Requires the normal build tools, curl, bsdtar and binutils.
set -euo pipefail
cd "$(dirname "$0")"
export GLIBC_ROOT=$(mktemp -d)
trap 'rm -rf "$GLIBC_ROOT"' EXIT
for pkg in libc6 libc6-dev; do
  curl -fsSL "https://deb.debian.org/debian/pool/main/g/glibc/${pkg}_2.36-9+deb12u14_amd64.deb" -o "$GLIBC_ROOT/$pkg.deb"
done
(
  cd "$GLIBC_ROOT"
  sha256sum -c <<'HASHES'
ba4f88f73dbc3ae9055f3c20f4523bfdbaf1ad13ff95e258924f77d20b4fbedf  libc6.deb
0218fc2befcd784c1b0c6292c0a137ce89fad054efaa579ad083bee0f2c01aae  libc6-dev.deb
HASHES
  for pkg in libc6 libc6-dev; do
    bsdtar -xOf "$pkg.deb" data.tar.xz | bsdtar -xf -
  done
  mkdir link
  for lib in c m; do ln -s "../lib/x86_64-linux-gnu/lib$lib.so.6" "link/lib$lib.so"; done
)
bash build.sh "$@"
so=../../native-input/libni.so
if [[ ${NI_DEBUG:-0} == 1 ]]; then so="$NI_TEST_OUT/libni.so"; fi
max=$(objdump -T "$so" | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -1)
echo "Highest required symbol version: $max"
printf '%s\n' "$max" GLIBC_2.38 | sort -Vc
ldd -r "$so" > "$GLIBC_ROOT/deps" 2>&1
if grep -E 'not found|undefined symbol' "$GLIBC_ROOT/deps"; then exit 1; fi
