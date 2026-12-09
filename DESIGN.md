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
