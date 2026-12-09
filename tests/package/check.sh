#!/bin/sh
# platform: host-agnostic
set -eu
pkg=${1:?usage: check.sh PKG VERSION}
version=${2:?usage: check.sh PKG VERSION}
[ -f "$pkg" ] || { echo "FAIL: package missing: $pkg" >&2; exit 1; }
repo="$(cd "$(dirname "$0")/../.." && pwd)"
. "$repo/build/msc.sh"
read_pkg="$SHIPYARD_SCRIPTS/pkg_read.sh"
product=purser
registry="$SHIPYARD_SCRIPTS/product-name.sh"
id="$(sh "$registry" identifier "$product")"
updater="$(sh "$registry" updater-app "$product")"
fail() { echo "FAIL: $1" >&2; exit 1; }
[ "$id" = dev.mavergreen.purser ] || fail "identifier is $id, not dev.mavergreen.purser"
[ "$(sh "$read_pkg" plist "$pkg" version)" = "$version" ] || fail "manifest version is not $version"
facts="$(sh "$read_pkg" facts "$pkg")"
printf '%s\n' "$facts" | grep -Fxq 'distribution os-version-min 10.9.5' || fail "the install floor is not 10.9.5"
printf '%s\n' "$facts" | grep -q 'x86_64' || fail "the host architecture is not x86_64"
work="$(mktemp -d "${TMPDIR:-/tmp}/purser-payload.XXXXXX")"
trap 'rm -rf "$work"' EXIT
sh "$read_pkg" payload "$pkg" "$id" "$work"
app="$work/Applications/Mavericks Purser.app/Contents"
test -x "$app/MacOS/Purser" || fail "Mavericks Purser.app has no executable Contents/MacOS/Purser"
test -f "$app/Resources/AppIcon.icns" || fail "the app has no AppIcon.icns"
grep -q 'MIT License' "$app/Resources/LICENSE-yyjson" || fail "the app does not carry yyjson's licence"
test -f "$work/${updater#/}/Contents/Info.plist" || fail "the updater $updater is missing"
stevedore="$(sh "$SHIPYARD_SCRIPTS/fetch_stevedore.sh")"
[ "$("$stevedore" plist get "$app/Info.plist" CFBundleIdentifier)" = dev.mavergreen.purser.app ] ||
  fail "the app's CFBundleIdentifier is not dev.mavergreen.purser.app"
[ "$("$stevedore" plist get "$app/Info.plist" CFBundleShortVersionString)" = "$version" ] ||
  fail "the app's CFBundleShortVersionString is not $version"
[ "$("$stevedore" plist get "$app/Info.plist" LSUIElement)" = true ] || fail "the app is not LSUIElement"
slices="$(sh "$SHIPYARD_SCRIPTS/macho-slices.sh" "$app/MacOS/Purser")" || fail "Purser is not a Mach-O executable"
[ "$(printf '%s\n' "$slices" | awk '{ print $1, $2 }')" = 'x86_64 EXECUTE' ] ||
  fail "Purser must be one x86_64 executable slice, found: $slices"
archive="$(dirname "$pkg")/$product-$version-macos-x86_64.tar.gz"
sh "$SHIPYARD_SCRIPTS/check-standalone-archive.sh" --repo "$repo" "$archive"
tar -xzf "$archive" -C "$work"
cmp "$work/$product-$version/Mavericks Purser.app/Contents/MacOS/Purser" "$app/MacOS/Purser" ||
  fail "the archive's Purser differs from the pkg's"
echo "PASS: $pkg"
