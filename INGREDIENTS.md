# Build ingredients

| Ingredient | Source | Refresh |
| --- | --- | --- |
| Purser's own source | This repository | Purser is its own upstream |
| Packaging and Sparkle updater | Mavergreen/shipyard | Shipyard's install action supplies the shared tools |
| AppKit and Foundation | Mac OS X 10.9.5 system frameworks | Supplied by the target OS |
| yyjson 0.13.0, the JSON library compiled into Purser (fetched at configure time as GitHub's tarball of the pinned commit, never vendored; its MIT licence ships as `Mavericks Purser.app/Contents/Resources/LICENSE-yyjson`) | `components/yyjson/version`: `REPO`, `REF`, `DIGEST` and the tarball's `SHA256` | ✅ a `git-refs` custom manager in `.github/renovate.json` moves `REF` and `DIGEST` together; `.github/workflows/pins-bot.yml` writes `SHA256` on the bump's branch; a bump rebuilds Purser, and it ships with the next release |

No upstream release notes: Purser is its own upstream and records changes in its own release notes.

## Declared state

- upstream: UPSTREAM_VERSION
- yyjson: components/yyjson/version

## Versioning

- self-upstream-date

## Trust

- trust: none: Purser makes no network connections itself; external provider executables handle their own transport

## Conformance deviations

- on-target:providers: the 10.9 guest has no live provider credentials, so end-to-end provider output is checked by hand on the maintainer's 10.9 box before a release.
