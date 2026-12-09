#include <math.h>
#include <stdio.h>
#include <string.h>

#include "purser.h"

#define ELLIPSIS "\xe2\x80\xa6"

static int fits(int w, size_t n) { return w >= 0 && (size_t)w < n; }

int pur_window_line(const char *label, const pur_window *w, int64_t now, const char *reset_text, char *buf,
                    size_t n) {
  int pct, wr;
  if (!w->present) {
    wr = snprintf(buf, n, "%s: not reported", label);
  } else if (w->resets_at && w->resets_at <= now) {
    wr = snprintf(buf, n, "%s: reset since last update", label);
  } else {
    pct = (int)floor(pur_clamp_percent(w->used) + 0.5);
    if (w->resets_at && reset_text && *reset_text)
      wr = snprintf(buf, n, "%s: %d%% used, resets %s", label, pct, reset_text);
    else
      wr = snprintf(buf, n, "%s: %d%% used", label, pct);
  }
  return fits(wr, n);
}

int pur_updated_line(const pur_state *s, int64_t now, char *buf, size_t n) {
  int64_t age;
  int w;
  if (!s->last_success) return 0;
  age = now - s->last_success;
  if (age < 60)
    w = snprintf(buf, n, "Updated just now");
  else if (age < 3600)
    w = snprintf(buf, n, "Updated %d min ago", (int)(age / 60));
  else
    w = snprintf(buf, n, "Updated %d hr ago", (int)(age / 3600));
  return fits(w, n);
}

int pur_status_line(pur_status st, pur_provider p, char *buf, size_t n) {
  const char *cli = pur_provider_cli(p), *co = pur_provider_company(p);
  int w;
  switch (st) {
  case PUR_OK:
    return 0;
  case PUR_CHECKING:
    w = snprintf(buf, n, "Checking" ELLIPSIS);
    break;
  case PUR_NOT_SIGNED_IN:
    w = snprintf(buf, n, "Not signed in: run \"%s\" to sign in", cli);
    break;
  case PUR_SIGN_IN_AGAIN:
    w = snprintf(buf, n, "Signed out or expired: run \"%s\" to sign in again", cli);
    break;
  case PUR_NEEDS_REFRESH:
    w = snprintf(buf, n, "Run \"%s\" to refresh", cli);
    break;
  case PUR_NO_CLAUDE:
    w = snprintf(buf, n, "Can't find \"claude\" to refresh its login");
    break;
  case PUR_API_KEY_MODE:
    w = snprintf(buf, n, "Codex is using an API key; usage limits apply only to ChatGPT sign-in");
    break;
  case PUR_KEYCHAIN:
    w = snprintf(buf, n, "Claude's login is in the Keychain; allow access when asked");
    break;
  case PUR_OFFLINE:
    w = snprintf(buf, n, "Couldn't reach %s (offline?)", co);
    break;
  default:
    w = snprintf(buf, n, "Unexpected response from %s", co);
    break;
  }
  return fits(w, n);
}

static pur_row *push(pur_row *rows, int *count, int max, pur_row_kind kind, const char *title, int enabled) {
  pur_row *r;
  if (*count >= max) {
    *count = max + 1;
    return NULL;
  }
  r = &rows[(*count)++];
  memset(r, 0, sizeof *r);
  r->kind = kind;
  r->enabled = enabled;
  if (title) snprintf(r->title, sizeof r->title, "%s", title);
  return r;
}

int pur_menu_rows(pur_provider selected, const pur_state *s, int64_t now, const char *weekly_reset_text,
                  const char *five_hour_reset_text, pur_row *rows, int max) {
  char line[192];
  int count = 0, i;
  pur_row *r;
  for (i = 0; i < 2; i++) {
    r = push(rows, &count, max, PUR_ROW_PROVIDER, pur_provider_name((pur_provider)i), 1);
    if (r) {
      r->provider = (pur_provider)i;
      r->checked = (pur_provider)i == selected;
    }
  }
  push(rows, &count, max, PUR_ROW_SEPARATOR, NULL, 0);
  if (s->has_last) {
    if (pur_window_line("Weekly", &s->last.weekly, now, weekly_reset_text, line, sizeof line))
      push(rows, &count, max, PUR_ROW_INFO, line, 0);
    if (s->last.five_hour.present &&
        pur_window_line("5-hour", &s->last.five_hour, now, five_hour_reset_text, line, sizeof line))
      push(rows, &count, max, PUR_ROW_INFO, line, 0);
    if (pur_updated_line(s, now, line, sizeof line)) push(rows, &count, max, PUR_ROW_INFO, line, 0);
  }
  if (pur_status_line(s->status, selected, line, sizeof line)) push(rows, &count, max, PUR_ROW_INFO, line, 0);
  push(rows, &count, max, PUR_ROW_SEPARATOR, NULL, 0);
  push(rows, &count, max, PUR_ROW_CHECK_FOR_UPDATES, "Check for Updates" ELLIPSIS, 1);
  push(rows, &count, max, PUR_ROW_QUIT, "Quit", 1);
  return count > max ? -1 : count;
}
