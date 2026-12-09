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
Claude                       (radio; checked when selected)
Codex                        (radio)
──────────
Weekly: 62% used, resets Sat 9:00 AM      (disabled)
5-hour: 12% used, resets 3:40 PM          (disabled)
Updated 2 min ago                         (disabled)
<status line, when not OK>                (disabled)
──────────
Check for Updates…
Quit
```

The 5-hour line appears only when the provider reports a five-hour window. With no data yet, the
info lines are replaced by the status line alone (for example `Checking…`).

## Menu-bar icon

CodexBar's one-bar meter in its "bars" style: a plain capsule whose fill shows how much of the
weekly limit is left, the same for both providers, as the maintainer runs CodexBar. Drawn at 2×
(36×36 px) as a template image; it dims when the numbers are stale.

## Claude login renewal

Claude Code's access token lasts about eight hours. When Purser finds it expired (and the refresh
token still valid), it has the `claude` CLI renew its own login; Purser never writes the credentials.
It runs `/usr/bin/script -q /dev/null <claude>` (a pseudo-terminal, as CodexBar does), writes
`/status` and a carriage return every 0.8 s, and stops it after 8 s. `/status` is a local command:
no prompt reaches the model. Success means `expiresAt` in the credentials file moved later. After a
failure Purser waits 30 minutes before trying again.

`claude` is looked for at `/usr/local/mavergreen/bin/claude`, then on `PATH`.

Still to try once a token on the maintainer's 10.9 box has expired: whether `claude auth status` or
`claude doctor` renews the login more cheaply; if one does, it replaces the pseudo-terminal session.
