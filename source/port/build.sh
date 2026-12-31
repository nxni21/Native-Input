#!/bin/bash
set -eu
cd "$(dirname "$0")"
inc="$HOME/.local/share/PengVIn/current/source/crates/pengvin-mod/include"
out=../../native-input
if [[ ${NI_DEBUG:-0} == 1 ]]; then out=${NI_TEST_OUT:?use install-test.sh}; fi
mkdir -p "$out"
rustc +stable --edition 2024 -O --crate-type staticlib -C panic=abort -C relocation-model=pic lib.rs -o libport.a
flags=($(pkg-config --cflags --libs cairo) -I"$inc" bridge.S libport.a -Wl,--exclude-libs,ALL,-z,defs -lm -ldl -pthread)
if [[ -n ${GLIBC_ROOT:-} ]]; then
  flags+=(-isystem "$GLIBC_ROOT/usr/include/x86_64-linux-gnu" -isystem "$GLIBC_ROOT/usr/include"
          -L"$GLIBC_ROOT/link" -lc "$GLIBC_ROOT/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2"
          -Wl,--allow-shlib-undefined)
fi
if [[ ${NI_DEBUG:-0} == 1 ]]; then flags+=(-DNI_DEBUG); fi
gcc verify.c "${flags[@]}" -o verify
gcc -Wall -Werror -fPIC -shared -O2 -Wl,--version-script=exports.map input.c "${flags[@]}" -o "$out/libni.so"
strip --strip-unneeded "$out/libni.so"
exports=$(nm -D --defined-only --format=just-symbols "$out/libni.so")
[[ $exports == pengvin_mod_entry ]] || { echo "Unexpected exports: $exports" >&2; exit 1; }
gcc -I"$inc" test.c -ldl -o test
gcc -I"$inc" test_panel.c "${flags[@]}" -o panel
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
if [[ ${NI_DEBUG:-0} == 1 ]]; then
  gcc -I. test_audit.c "${flags[@]}" -o "$out/test_audit"
else
  if strings "$out/libni.so" | grep -qE 'audit sim index|TEST BUILD|Input diagnostics'; then
    echo "Test-only diagnostics present in release" >&2
    exit 1
  fi
fi
mkdir -p "$tmp/.config/PengVIn/native-input"
cp ../keys.txt "$tmp/.config/PengVIn/native-input/jf-touch.txt"
HOME="$tmp" ./test "$out/libni.so"
HOME="$tmp" ./panel
for suite in test_call test_horn test_cardio; do
  gcc -I. "$suite.c" "${flags[@]}" -o "$tmp/$suite"
  HOME="$tmp" "$tmp/$suite"
done
cmp ../keys.txt "$tmp/.config/PengVIn/native-input/jf-touch.txt"
rustc +stable --edition 2024 --test lib.rs -o tests
./tests
if [[ $# -gt 0 ]]; then ./verify "$1"; fi
