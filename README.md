# Purser for Mavericks

**This README has not been read or edited by a human yet.** Until it has, this project cannot cut
its first release.

A menu extra for Mac OS X 10.9.5 that shows how much of your weekly Claude or Codex limit is left,
so you can budget your usage.

The menu-bar icon is a small capsule: the filled part is what's left of the week. It dims when the
numbers are out of date. Click it to choose Claude or Codex and to see the details:

```
✓ Claude
  Codex
  ─────────────
  Weekly: 62% used, resets Sat 9:00 AM
  5-hour: 12% used, resets 3:40 PM
  Updated 2 min ago
  ─────────────
  Check for Updates…
  Quit
```

## What it needs

Claude Code or Codex, signed in on this Mac with a subscription (Claude Pro or Max; ChatGPT). Purser
reads the login each of them already keeps:

- Claude Code: `~/.claude/.credentials.json` (or `$CLAUDE_CONFIG_DIR`), else the
  `Claude Code-credentials` Keychain item, which macOS asks you to allow the first time.
- Codex: `~/.codex/auth.json` (or `$CODEX_HOME`). An API-key login has no usage limits to show.

## What it does with your logins

Purser only reads them. It never writes, refreshes or moves them, and it sends each token only to the
company it came from, to ask for that account's usage.

Claude Code's login expires every few hours, and the `claude` CLI renews it whenever you use it. If
Purser finds it expired, it runs `claude` briefly in the background (sending only the local `/status`
command, never a prompt) so that Claude Code renews its own login. If that fails, the menu says
`Run "claude" to refresh`.

## Caveats

Both usage endpoints (`api.anthropic.com/api/oauth/usage` and `chatgpt.com/backend-api/wham/usage`)
are undocumented. They can change without notice; when one does, the menu says
`Unexpected response from …` until Purser is updated.

## Install

Download the `.pkg` from the latest release and open it. It installs `/Applications/Mavericks
Purser.app` and an updater; "Check for Updates…" in Purser's menu runs it.

## Credits

The menu-bar meter's design follows [CodexBar](https://github.com/steipete/CodexBar) by Peter
Steinberger (MIT).

Purser is dedicated to the public domain (see `LICENSE`). It compiles in
[yyjson](https://github.com/ibireme/yyjson) (MIT); its licence ships inside the app.
