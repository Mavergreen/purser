#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include <string.h>
#include <time.h>

#include "purser.h"

void pur_state_init(pur_state *s) {
  memset(s, 0, sizeof *s);
  s->status = PUR_CHECKING;
}

int pur_begin_fetch(pur_state *s, int interactive, int64_t now) {
  if (s->fetching) return 0;
  s->fetching = 1;
  s->last_fetch_start = now;
  s->last_fetch_interactive = interactive ? 1 : 0;
  return 1;
}

void pur_finish_fetch(pur_state *s, const pur_provider_result *res, int64_t now) {
  s->fetching = 0;
  if (!res) {
    s->status = PUR_UNEXPECTED;
    s->message[0] = '\0';
    return;
  }
  s->status = res->status;
  if (res->message[0]) {
    memcpy(s->message, res->message, sizeof s->message);
    s->message[sizeof s->message - 1] = '\0';
  } else {
    s->message[0] = '\0';
  }
  if (res->status == PUR_OK) {
    s->last = res->usage;
    s->has_last = 1;
    s->last_success = now;
  }
}

int pur_is_stale(const pur_state *s, int64_t now) {
  int i;
  if (!s->has_last || !s->last_success) return 1;
  if (now - s->last_success > 900) return 1;
  if (s->status != PUR_OK) return 1;
  for (i = 0; i < s->last.nwindows; i++) {
    if (s->last.windows[i].resets_at && s->last.windows[i].resets_at <= now) return 1;
  }
  return 0;
}

double pur_state_remaining(const pur_state *s) {
  if (!s->has_last || !s->last.has_remaining) return -1;
  return s->last.remaining;
}

int pur_should_fetch_on_menu_open(const pur_state *s, int64_t now) {
  if (s->fetching) return 0;
  if (!s->last_fetch_interactive && s->status != PUR_OK) return 1;
  return !s->last_fetch_start || now - s->last_fetch_start > 60;
}

pur_reset_form pur_reset_form_for(int64_t resets_at, int64_t now) {
  time_t a = (time_t)resets_at, b = (time_t)now;
  struct tm ta, tb;
  if (!resets_at) return PUR_RESET_NONE;
  if (resets_at <= now) return PUR_RESET_PAST;
  localtime_r(&a, &ta);
  localtime_r(&b, &tb);
  if (ta.tm_year == tb.tm_year && ta.tm_yday == tb.tm_yday) return PUR_RESET_TODAY;
  if (resets_at - now < 7 * 86400) return PUR_RESET_THIS_WEEK;
  return PUR_RESET_LATER;
}
