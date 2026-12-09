#!/bin/sh
# platform: macOS-only -- verifies the installed Mavericks package
set -eu
if [ -z "${PURSER_EXPECTED_VERSION:-}" ]; then
  echo 'Set PURSER_EXPECTED_VERSION to the version installed by this run.' >&2
  exit 77
fi
prefix=/usr/local/mavergreen/purser
app="/Applications/Mavericks Purser.app/Contents/MacOS/Purser"
actual="$(/usr/libexec/PlistBuddy -c 'Print :version' "$prefix/mavergreen.plist")"
[ "$actual" = "$PURSER_EXPECTED_VERSION" ] || {
  printf 'FAIL: expected package version %s, installed %s\n' "$PURSER_EXPECTED_VERSION" "$actual" >&2
  exit 1
}
log="$(mktemp "${TMPDIR:-/tmp}/purser-smoke.XXXXXX")"
PURSER_SMOKE=1 "$app" 2>"$log" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; rm -f "$log"' EXIT
waited=0
until grep -q 'purser: status item ready' "$log"; do
  kill -0 "$pid" 2>/dev/null || { echo 'FAIL: Purser exited before its status item was ready' >&2; cat "$log" >&2; exit 1; }
  [ "$waited" -lt 15 ] || { echo 'FAIL: no "purser: status item ready" within 15 s' >&2; cat "$log" >&2; exit 1; }
  sleep 1
  waited=$((waited + 1))
done
sleep 5
kill -0 "$pid" 2>/dev/null || { echo 'FAIL: Purser exited within 5 s of becoming ready' >&2; cat "$log" >&2; exit 1; }
if grep -Eiq 'unrecognized selector|exception' "$log"; then
  echo 'FAIL: Purser logged an exception' >&2
  cat "$log" >&2
  exit 1
fi
echo "PASS: Purser $actual runs and shows its status item"
