#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include <stdlib.h>
#include <time.h>

#include "check.h"
#include "purser.h"

static const int64_t now = 1796742000;       /* Tue 2026-12-08 10:00 America/New_York */
static const int64_t today_1540 = 1796762400;
static const int64_t sat_0900 = 1797084000;
static const int64_t dec20_0900 = 1797775200;
static const int64_t today_0900 = 1796738400;

static pur_usage usage(double weekly, int64_t weekly_reset) {
  pur_usage u;
  memset(&u, 0, sizeof u);
  u.weekly.present = 1;
  u.weekly.used = weekly;
  u.weekly.resets_at = weekly_reset;
  return u;
}

static void staleness_tests(void) {
  pur_state s;
  pur_usage u = usage(62, sat_0900);
  pur_state_init(&s);
  CHECK_INT(s.status, PUR_CHECKING);
  CHECK(pur_is_stale(&s, now));
  CHECK_INT(pur_begin_fetch(&s, now), 1);
  CHECK_INT(pur_begin_fetch(&s, now), 0);
  pur_finish_fetch(&s, PUR_OK, &u, now);
  CHECK_INT(s.fetching, 0);
  CHECK_INT(s.has_last, 1);
  CHECK(!pur_is_stale(&s, now + 899));
  CHECK(pur_is_stale(&s, now + 901));
  CHECK(pur_is_stale(&s, sat_0900));

  CHECK_INT(pur_begin_fetch(&s, now + 10), 1);
  pur_finish_fetch(&s, PUR_OFFLINE, NULL, now + 10);
  CHECK_INT(s.has_last, 1);
  CHECK_NEAR(s.last.weekly.used, 62, 1e-9);
  CHECK_INT(s.last_success, now);
  CHECK(pur_is_stale(&s, now + 11));
}

static void gating_tests(void) {
  pur_state s;
  pur_state_init(&s);
  CHECK(pur_should_fetch_on_menu_open(&s, now));
  pur_begin_fetch(&s, now);
  CHECK(!pur_should_fetch_on_menu_open(&s, now + 120));
  pur_finish_fetch(&s, PUR_OFFLINE, NULL, now + 1);
  CHECK(!pur_should_fetch_on_menu_open(&s, now + 59));
  CHECK(pur_should_fetch_on_menu_open(&s, now + 61));

  CHECK(pur_renewal_allowed(&s, now));
  s.last_renew_failure = now;
  CHECK(!pur_renewal_allowed(&s, now + 1799));
  CHECK(pur_renewal_allowed(&s, now + 1801));
}

static void reset_form_tests(void) {
  setenv("TZ", "America/New_York", 1);
  tzset();
  CHECK_INT(pur_reset_form_for(today_1540, now), PUR_RESET_TODAY);
  CHECK_INT(pur_reset_form_for(sat_0900, now), PUR_RESET_THIS_WEEK);
  CHECK_INT(pur_reset_form_for(dec20_0900, now), PUR_RESET_LATER);
  CHECK_INT(pur_reset_form_for(today_0900, now), PUR_RESET_PAST);
  CHECK_INT(pur_reset_form_for(now, now), PUR_RESET_PAST);
  CHECK_INT(pur_reset_form_for(0, now), PUR_RESET_NONE);
}

void run_state_tests(void) {
  staleness_tests();
  gating_tests();
  reset_form_tests();
}
