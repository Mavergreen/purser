#!/bin/sh
# platform: macOS-only -- links AppKit
set -eu
repo="$(cd "$(dirname "$0")/.." && pwd)"
if [ "$(uname -s)" != Darwin ]; then
  echo "SKIP: the Mac shell's tests need AppKit" >&2
  exit 77
fi
cc="${CC:-cc}"
set -- $cc
if ! command -v "$1" >/dev/null 2>&1; then
  echo "SKIP: no C compiler ($cc)" >&2
  exit 77
fi
# platform: on macOS, /usr/bin/cc is an xcode-select shim that pops an install dialog
case "$(command -v "$1")" in
/usr/bin/*)
  if ! xcode-select -p >/dev/null 2>&1; then
    echo "SKIP: no Command Line Tools ($cc is an xcode-select shim)" >&2
    exit 77
  fi
  ;;
esac

tmp="$(mktemp -d "${TMPDIR:-/tmp}/purser-mac-test.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT
# platform: 10.9 has no git, so the pinned yyjson comes as GitHub's tarball of its commit, cached
. "$repo/build/msc.sh"
yy_field() { sed -n "s/^$1=//p" "$repo/components/yyjson/version"; }
yyjson="${MAVERICKS_SOURCE_CACHE:-${TMPDIR:-/tmp}/purser-source-cache}/yyjson-$(yy_field DIGEST)"
if ! sh "$SHIPYARD_SCRIPTS/fetch_pinned_source.sh" "$(yy_field REPO)" "$(yy_field DIGEST)" \
    "$(yy_field SHA256)" "$yyjson" >/dev/null 2>"$tmp/fetch.err"; then
  echo "FAIL: cannot fetch the yyjson pinned in components/yyjson/version" >&2
  cat "$tmp/fetch.err" >&2
  exit 1
fi
if ! $cc -std=c99 -O1 -I"$yyjson/src" -c -o "$tmp/yyjson.o" "$yyjson/src/yyjson.c"; then
  echo "FAIL: yyjson does not compile with $cc" >&2
  exit 1
fi
for f in "$repo"/src/core/*.c; do
  $cc -std=c99 -Wall -Wextra -Werror -O1 -I"$repo/src/core" -I"$yyjson/src" -c \
    -o "$tmp/$(basename "$f" .c).o" "$f"
done
if ! $cc -fobjc-arc -Wall -Wextra -Wno-unused-parameter -Werror -mmacosx-version-min=10.9 \
    -I"$repo/src/core" -I"$repo/src/mac" -I"$repo/tests/core" -o "$tmp/mac-tests" \
    "$repo/tests/mac/mac_test.m" "$repo/src/mac/PURMac.m" "$tmp"/*.o \
    -framework Cocoa -framework Security -lm; then
  echo "FAIL: the Mac shell's tests do not compile with $cc" >&2
  exit 1
fi
if ! "$tmp/mac-tests"; then
  echo "FAIL: the Mac shell's tests ($cc)" >&2
  exit 1
fi
echo "PASS: the Mac shell's tests ($cc)"
