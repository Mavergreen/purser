#!/bin/sh
# platform: host-agnostic
set -eu
[ "$#" -eq 3 ] || { echo 'usage: build-pkg.sh BUILD_DIR VERSION PKG_OUT' >&2; exit 2; }
build=$1
version=$2
out=$3
repo="$(cd "$(dirname "$0")/.." && pwd)"
. "$repo/build/msc.sh"
product=purser
name="Mavericks Purser"
id="$(sh "$SHIPYARD_SCRIPTS/product-name.sh" identifier "$product")"
work="$(mktemp -d "${TMPDIR:-/tmp}/purser-pkg.XXXXXX")"
trap 'rm -rf "$work"' EXIT
mkdir -p "$(dirname "$out")"
out="$(cd "$(dirname "$out")" && pwd)/$(basename "$out")"
archive="$(dirname "$out")/$product-$version-macos-x86_64.tar.gz"
# spec: shipyard SKILL.md "Standalone archive" -- the archive first, holding the app alone; the pkg's root is
#       derived from it (packaging/purser.standalone-bundled bundles nothing)
standalone="$work/standalone"
mkdir -p "$standalone/Applications/$name.app" "$standalone/usr/local/mavergreen/$product" "$work/scripts"
COPYFILE_DISABLE=1 cp -Rp "$build/Purser.app/Contents" "$standalone/Applications/$name.app/Contents"
find "$standalone" -name '._*' -exec rm -f {} + 2>/dev/null || true
sh "$SHIPYARD_SCRIPTS/stage_standalone.sh" "$standalone" "$product" "$version" x86_64 "$work/$(basename "$archive")"
root="$work/root"
sh "$SHIPYARD_SCRIPTS/stage_pkg_from_archive.sh" --repo "$repo" "$work/$(basename "$archive")" \
  "$repo/packaging/$product.standalone-bundled" "$root"
sh "$SHIPYARD_SCRIPTS/stage_product.sh" --stage "$root" --product "$product" --name "$name" \
  --version "$version" --scripts-out "$work/scripts" --updater-app "$build/$product-updater.app"
find "$root" -name '._*' -exec rm -f {} + 2>/dev/null || true
sh "$SHIPYARD_SCRIPTS/build_component_pkg.sh" --root "$root" --identifier "$id" \
  --version "$version" --install-location / --scripts "$work/scripts" --out "$work/component.pkg"
sh "$SHIPYARD_SCRIPTS/set_install_floor.sh" --identifier "$id" --title "Purser for Mavericks" \
  --component "$work/component.pkg" --out "$work/product.pkg" --host-arch x86_64 --min-os 10.9.5 --require-scripts
mv "$work/$(basename "$archive")" "$archive"
mv "$work/product.pkg" "$out"
