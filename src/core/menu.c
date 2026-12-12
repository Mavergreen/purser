#include <math.h>
#include <stdio.h>
#include <string.h>

#include "purser.h"

#define ELLIPSIS "\xe2\x80\xa6"
#define MIDDOT " \xc2\xb7 "

static int fits(int w, size_t n) { return w >= 0 && (size_t)w < n; }

int pur_window_line(const pur_window *w, int64_t now, const char *reset_text, char *buf, size_t n) {
  int pct, wr;
  if (!w || !w->label[0]) return 0;
  if (w->resets_at && w->resets_at <= now) {
    wr = snprintf(buf, n, "%s: reset since last update", w->label);
  } else if (w->detail[0] && w->has_percent) {
    pct = (int)floor(pur_clamp_percent(w->used) + 0.5);
    if (w->resets_at && reset_text && *reset_text)
      wr = snprintf(buf, n, "%s: %s (%d%% used), resets %s", w->label, w->detail, pct, reset_text);
    else
      wr = snprintf(buf, n, "%s: %s (%d%% used)", w->label, w->detail, pct);
  } else if (w->detail[0]) {
    if (w->resets_at && reset_text && *reset_text)
      wr = snprintf(buf, n, "%s: %s, resets %s", w->label, w->detail, reset_text);
    else
      wr = snprintf(buf, n, "%s: %s", w->label, w->detail);
  } else if (w->has_percent) {
    pct = (int)floor(pur_clamp_percent(w->used) + 0.5);
    if (w->resets_at && reset_text && *reset_text)
      wr = snprintf(buf, n, "%s: %d%% used, resets %s", w->label, pct, reset_text);
    else
      wr = snprintf(buf, n, "%s: %d%% used", w->label, pct);
  } else {
    wr = snprintf(buf, n, "%s: not reported", w->label);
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

int pur_status_line(const pur_state *s, char *buf, size_t n) {
  int w;
  switch (s->status) {
  case PUR_OK:
    return 0;
  case PUR_CHECKING:
    w = snprintf(buf, n, "Checking" ELLIPSIS);
    break;
  case PUR_TIMEOUT:
    w = snprintf(buf, n, "Timed out");
    break;
  case PUR_ERROR:
    w = snprintf(buf, n, "%s", s->message[0] ? s->message : "Unavailable");
    break;
  default:
    w = snprintf(buf, n, "Unexpected output");
    break;
  }
  return fits(w, n);
}

static pur_row *push(pur_row *rows, int *count, int max, pur_row_kind kind, const char *title, int enabled,
                     int indented) {
  pur_row *r;
  if (*count >= max) {
    *count = max + 1;
    return NULL;
  }
  r = &rows[(*count)++];
  memset(r, 0, sizeof *r);
  r->kind = kind;
  r->enabled = enabled;
  r->indented = indented;
  r->provider_index = -1;
  r->remaining = -1;
  if (title) snprintf(r->title, sizeof r->title, "%s", title);
  return r;
}

int pur_menu_rows(const pur_menu_provider *providers, int nproviders, int64_t now, pur_row *rows, int max) {
  char line[192];
  int count = 0, i, enabled_count = 0;

  for (i = 0; i < nproviders; i++) {
    if (providers[i].enabled) enabled_count++;
  }

  if (nproviders == 0) {
    push(rows, &count, max, PUR_ROW_INFO, "No providers installed", 0, 0);
    push(rows, &count, max, PUR_ROW_SEPARATOR, NULL, 0, 0);
  } else if (enabled_count == 0) {
    push(rows, &count, max, PUR_ROW_INFO, "No services enabled", 0, 0);
    push(rows, &count, max, PUR_ROW_SEPARATOR, NULL, 0, 0);
  } else {
    int shown = 0;
    for (i = 0; i < nproviders; i++) {
      const pur_menu_provider *p = &providers[i];
      const pur_state *s = p->state;
      pur_row *hdr;
      int w;
      if (!p->enabled) continue;
      if (shown > 0) push(rows, &count, max, PUR_ROW_SEPARATOR, NULL, 0, 0);
      shown++;

      hdr = push(rows, &count, max, PUR_ROW_SERVICE_HEADER, p->display_name, 1, 0);
      if (hdr) {
        hdr->provider_index = i;
        hdr->remaining = pur_state_remaining(s);
        hdr->stale = pur_is_stale(s, now);
      }

      if (s->has_last) {
        for (w = 0; w < s->last.nwindows; w++) {
          const char *rt = p->reset_texts ? p->reset_texts[w] : NULL;
          if (pur_window_line(&s->last.windows[w], now, rt, line, sizeof line))
            push(rows, &count, max, PUR_ROW_INFO, line, 0, 1);
        }
        if (pur_updated_line(s, now, line, sizeof line)) push(rows, &count, max, PUR_ROW_INFO, line, 0, 1);
      }
      if (pur_status_line(s, line, sizeof line)) push(rows, &count, max, PUR_ROW_INFO, line, 0, 1);
    }
    push(rows, &count, max, PUR_ROW_SEPARATOR, NULL, 0, 0);
  }

  if (nproviders > 0) push(rows, &count, max, PUR_ROW_SERVICES_MENU, "Services", 1, 0);
  push(rows, &count, max, PUR_ROW_CHECK_FOR_UPDATES, "Check for Updates" ELLIPSIS, 1, 0);
  push(rows, &count, max, PUR_ROW_QUIT, "Quit", 1, 0);
  return count > max ? -1 : count;
}

int pur_tooltip_text(const pur_menu_provider *providers, int nproviders, int64_t now, char *buf, size_t n) {
  size_t pos = 0;
  int i, shown = 0;
  if (!buf || n == 0) return 0;
  buf[0] = '\0';
  for (i = 0; i < nproviders; i++) {
    const pur_menu_provider *p = &providers[i];
    const pur_state *s = p->state;
    double rem;
    int w;
    if (!p->enabled) continue;
    rem = pur_state_remaining(s);
    if (shown > 0) {
      w = snprintf(buf + pos, n - pos, MIDDOT);
      if (!fits(w, n - pos)) return 0;
      pos += (size_t)w;
    }
    if (rem >= 0) {
      int pct = (int)floor(pur_clamp_percent(rem) + 0.5);
      if (pur_is_stale(s, now))
        w = snprintf(buf + pos, n - pos, "%s: %d%% left (stale)", p->display_name, pct);
      else
        w = snprintf(buf + pos, n - pos, "%s: %d%% left", p->display_name, pct);
    } else {
      w = snprintf(buf + pos, n - pos, "%s: no data", p->display_name);
    }
    if (!fits(w, n - pos)) return 0;
    pos += (size_t)w;
    shown++;
  }
  if (shown == 0) {
    int w = snprintf(buf, n, "Purser");
    return fits(w, n);
  }
  return 1;
}
