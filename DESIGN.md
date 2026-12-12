# Purser design

## App type

A menu-bar-only utility (`LSUIElement`): no Dock icon, no windows, no app menu. The
mavericks-mac-apps skill asks for an agent plus a preference pane for a status item; the maintainer
chose a lone menu extra instead (2026-12-09), because the meter is the product and a pane would only
be a fallback for when the menu extra is hidden.

## Windows

None.

## Status menu

```
[▓▓▓░] Antigravity                         (enabled; click to refresh; inline capsule icon)
    Gemini: 45% used, resets 5:00 PM       (disabled, indented)
    Claude / GPT: 80% used, resets Thu 9:00 AM
    Updated 2 min ago
──────────
[▓▓▓░] Claude
    Weekly: 62% used, resets Sat 9:00 AM
    5-hour: 12% used, resets 3:40 PM
    Updated 2 min ago
──────────
Services                                ▸  (checkmarks to enable/disable discovered providers)
Check for Updates…
Quit
```

When only one service is enabled, only its section appears above the `Services` submenu — users with
a single installed product see no clutter from uninstalled services. When no providers are installed,
the menu displays `No providers installed` without a `Services` submenu. With no data yet for an
enabled service, its info lines are replaced by its status line (`Checking…`, or an error message).

## Menu-bar icon

Adaptive monochrome template image rendered at 2× (`36 px` / `18 pt` tall), dimming individual meters
when stale (`> 15 min` old, errored, no data, or a window's reset time has passed):

- **0–1 enabled services:** CodexBar's single horizontal capsule (`36×36 px`), fill showing remaining
  percentage left-to-right.
- **2+ enabled services:** compact side-by-side vertical rounded bars (`10 px` wide for 2–4 services,
  `8 px` wide for 5+, `4 px` gap, `28 px` tall — exact integer points on 1× Mavericks displays),
  filled bottom-to-top in left-to-right order matching the menu top-to-bottom. A hover tooltip lists
  each enabled service's remaining percentage.

## Provider protocol (v1)

Purser contains no service-specific credential, network, or parsing logic. Each budgeted service
ships an executable (or symlink to one) in a drop-in directory:

1. `~/Library/Application Support/Purser/providers/` (user drop-ins; takes precedence on duplicate IDs)
2. `~/.local/share/*/share/purser/providers/` (standalone Mavergreen product installs in the user's home directory)
3. `/usr/local/mavergreen/share/purser/providers/` (shared drop-ins)
4. `/usr/local/mavergreen/*/share/purser/providers/` (Mavergreen packages, inside each product's own prefix so Purser updates never touch them and `mavergreen uninstall` cleans them up automatically)

Set `PURSER_PROVIDERS_DIR` (colon-separated) to override the search path.

Purser scans these directories for executable regular files (ignoring dotfiles and subdirectories),
sorts them lexicographically by filename (provider ID), enables all discovered providers by default
(disabled IDs are stored in `NSUserDefaults` under `disabledProviders`), and polls enabled providers
concurrently at launch, every 5 minutes, on wake, on menu open (per-provider 60 s throttle), and on
click.

### Environment passed to providers

- `PURSER_PROTOCOL=1`
- `PURSER_INTERACTIVE=0` (background timer / launch / wake) or `1` (menu open / manual refresh / newly enabled)
- `PURSER_VERSION=<app version>`
- `PATH` includes `/usr/local/mavergreen/bin`

### Output JSON (stdout, UTF-8, max 64 KiB, 30 s timeout)

Success:

```json
{
  "version": 1,
  "name": "Claude",
  "status": "ok",
  "remaining_percent": 38,
  "windows": [
    { "label": "Weekly", "used_percent": 62, "resets_at": 1797084000 },
    { "label": "5-hour", "used_percent": 12, "resets_at": "2026-12-08T20:40:00Z" }
  ]
}
```

Error (honored even if the provider exits non-zero; Purser keeps last good numbers dimmed and shows `message`):

```json
{
  "version": 1,
  "name": "Codex",
  "status": "error",
  "message": "Not signed in: run \"codex\" to sign in"
}
```

- `name` is optional; Purser falls back to the last seen name or title-cased filename.
- `remaining_percent` (0–100) drives the bar; if omitted, Purser uses the lowest remaining percentage
  across `windows` (tightest quota).
- Each window may provide `used_percent` or `remaining_percent`, an optional `detail` string (for
  non-percentage budgets such as currency or credits), and an optional `resets_at` (Unix epoch
  seconds or ISO 8601 timestamp).
