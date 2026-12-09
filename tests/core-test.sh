#!/bin/sh
# platform: host-agnostic
set -eu
repo="$(cd "$(dirname "$0")/.." && pwd)"
cc="${CC:-cc}"
set -- $cc
if ! command -v "$1" >/dev/null 2>&1; then
  echo "SKIP: no C compiler ($cc)" >&2
  exit 77
fi
# platform: on macOS, /usr/bin/cc is an xcode-select shim that pops an install dialog
if [ "$(uname -s)" = Darwin ]; then
  case "$(command -v "$1")" in
  /usr/bin/*)
    if ! xcode-select -p >/dev/null 2>&1; then
      echo "SKIP: no Command Line Tools ($cc is an xcode-select shim)" >&2
      exit 77
    fi
    ;;
  esac
fi

tmp="$(mktemp -d "${TMPDIR:-/tmp}/purser-core-test.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT
printf 'int main(void) { return 0; }\n' > "$tmp/probe.c"
if ! $cc -o "$tmp/probe" "$tmp/probe.c" >/dev/null 2>&1; then
  echo "SKIP: $cc cannot build a host binary" >&2
  exit 77
fi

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
# spec: Mavergreen/purser CMakeLists.txt purser_yyjson -- yyjson is third-party code, built without -Werror as that target builds it, so a bump cannot break this on an upstream warning
if ! $cc -std=c99 -O1 -I"$yyjson/src" -c -o "$tmp/yyjson.o" "$yyjson/src/yyjson.c"; then
  echo "FAIL: yyjson does not compile with $cc" >&2
  exit 1
fi
if ! $cc -std=c99 -Wall -Wextra -Werror -O1 -I"$repo/src/core" -I"$yyjson/src" -o "$tmp/core-tests" \
    "$repo"/src/core/*.c "$repo"/tests/core/*.c "$tmp/yyjson.o" -lm; then
  echo "FAIL: the core tests do not compile with $cc" >&2
  exit 1
fi
cd "$repo"
if ! "$tmp/core-tests" --fixtures "$repo/tests/fixtures"; then
  echo "FAIL: core tests ($cc)" >&2
  exit 1
fi
echo "PASS: core tests ($cc)"
