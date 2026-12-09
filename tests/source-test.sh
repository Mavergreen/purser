#!/bin/sh
# platform: host-agnostic
set -eu
repo="$(cd "$(dirname "$0")/.." && pwd)"
fail=0
# platform: names that 10.9's AppKit and Foundation lack (mavericks-mac-apps skill, building-without-xcode.md section 7)
banned='labelColor secondaryLabelColor .button NSStatusBarButton NSLayoutAnchor leadingAnchor NSStackView labelWithString buttonWithTitle NSAlertStyle NSControlStateValue NSEventModifierFlag NSWindowStyleMask isOperatingSystemAtLeastVersion UNUserNotificationCenter @import'
for f in "$repo"/src/mac/*.h "$repo"/src/mac/*.m; do
  [ -f "$f" ] || continue
  for name in $banned; do
    if grep -n -F -- "$name" "$f" >"${TMPDIR:-/tmp}/purser-source-test.$$" 2>/dev/null; then
      while IFS= read -r line; do
        echo "FAIL: ${f#$repo/}:${line%%:*}: uses $name, which 10.9 lacks" >&2
      done <"${TMPDIR:-/tmp}/purser-source-test.$$"
      fail=1
    fi
  done
done
rm -f "${TMPDIR:-/tmp}/purser-source-test.$$"

plist="$repo/Info.plist.in"
value_after() {
  awk -v k="<key>$1</key>" 'found { print; exit } index($0, k) { found = 1 }' "$plist" |
    sed 's/^[[:space:]]*//; s/[[:space:]]*$//'
}
name="$(value_after CFBundleName | sed 's|<string>||; s|</string>||')"
if [ "${#name}" -gt 16 ]; then
  echo "FAIL: Info.plist.in: CFBundleName \"$name\" is longer than 16 characters" >&2
  fail=1
fi
[ "$(value_after LSMinimumSystemVersion)" = "<string>10.9</string>" ] ||
  { echo "FAIL: Info.plist.in: LSMinimumSystemVersion is not 10.9" >&2; fail=1; }
[ "$(value_after LSUIElement)" = "<true/>" ] ||
  { echo "FAIL: Info.plist.in: LSUIElement is not true" >&2; fail=1; }
[ "$(value_after NSHighResolutionCapable)" = "<true/>" ] ||
  { echo "FAIL: Info.plist.in: NSHighResolutionCapable is not true" >&2; fail=1; }
[ "$fail" -eq 0 ] || exit 1
echo "PASS: no post-10.9 API names in src/mac; Info.plist.in has the required keys"
