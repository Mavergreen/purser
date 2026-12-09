#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include <string.h>
#include <time.h>

#include "purser.h"

void pur_state_init(pur_state *s) {
  memset(s, 0, sizeof *s);
  s->status = PUR_CHECKING;
}

int pur_begin_fetch(pur_state *s, int64_t now) {
  if (s->fetching) return 0;
  s->fetching = 1;
  s->last_fetch_start = now;
  return 1;
}

void pur_finish_fetch(pur_state *s, pur_status st, const pur_usage *u, int64_t now) {
  s->fetching = 0;
  s->status = st;
  if (st == PUR_OK && u) {
    s->last = *u;
    s->has_last = 1;
    s->last_success = now;
  }
}

int pur_is_stale(const pur_state *s, int64_t now) {
  if (!s->has_last || !s->last_success) return 1;
  if (now - s->last_success > 900) return 1;
  if (s->status != PUR_OK) return 1;
  if (s->last.weekly.present && s->last.weekly.resets_at && s->last.weekly.resets_at <= now) return 1;
  return 0;
}

int pur_should_fetch_on_menu_open(const pur_state *s, int64_t now) {
  if (s->fetching) return 0;
  return !s->last_fetch_start || now - s->last_fetch_start > 60;
}

int pur_renewal_allowed(const pur_state *s, int64_t now) {
  return !s->last_renew_failure || now - s->last_renew_failure >= 1800;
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
