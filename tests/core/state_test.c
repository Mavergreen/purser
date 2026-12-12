#include <string.h>

#include "check.h"
#include "purser.h"

void run_state_tests(void) {
  pur_state s;
  pur_provider_result ok, err;
  int64_t t0 = 1796742000;

  pur_state_init(&s);
  CHECK_INT(s.status, PUR_CHECKING);
  CHECK_INT(s.has_last, 0);
  CHECK_INT(pur_is_stale(&s, t0), 1);
  CHECK_NEAR(pur_state_remaining(&s), -1.0, 1e-9);
  CHECK_INT(pur_should_fetch_on_menu_open(&s, t0), 1);

  CHECK_INT(pur_begin_fetch(&s, 0, t0), 1);
  CHECK_INT(pur_begin_fetch(&s, 0, t0), 0);
  CHECK_INT(pur_should_fetch_on_menu_open(&s, t0 + 100), 0);

  memset(&ok, 0, sizeof ok);
  ok.status = PUR_OK;
  ok.usage.has_remaining = 1;
  ok.usage.remaining = 38.0;
  ok.usage.nwindows = 1;
  snprintf(ok.usage.windows[0].label, sizeof ok.usage.windows[0].label, "Weekly");
  ok.usage.windows[0].has_percent = 1;
  ok.usage.windows[0].used = 62.0;
  ok.usage.windows[0].resets_at = t0 + 3600;

  pur_finish_fetch(&s, &ok, t0 + 1);
  CHECK_INT(s.fetching, 0);
  CHECK_INT(s.has_last, 1);
  CHECK_INT(s.status, PUR_OK);
  CHECK_NEAR(pur_state_remaining(&s), 38.0, 1e-9);
  CHECK_INT(pur_is_stale(&s, t0 + 100), 0);
  CHECK_INT(pur_is_stale(&s, t0 + 902), 1);
  CHECK_INT(pur_is_stale(&s, t0 + 3600), 1);
  CHECK_INT(pur_should_fetch_on_menu_open(&s, t0 + 30), 0);
  CHECK_INT(pur_should_fetch_on_menu_open(&s, t0 + 61), 1);

  memset(&err, 0, sizeof err);
  err.status = PUR_ERROR;
  snprintf(err.message, sizeof err.message, "Offline");
  CHECK_INT(pur_begin_fetch(&s, 0, t0 + 100), 1);
  pur_finish_fetch(&s, &err, t0 + 101);
  CHECK_INT(s.has_last, 1);
  CHECK_NEAR(pur_state_remaining(&s), 38.0, 1e-9);
  CHECK_STR(s.message, "Offline");
  CHECK_INT(pur_is_stale(&s, t0 + 101), 1);
  /* Opening the menu immediately retries a failed non-interactive fetch */
  CHECK_INT(pur_should_fetch_on_menu_open(&s, t0 + 105), 1);
  CHECK_INT(pur_begin_fetch(&s, 1, t0 + 105), 1);
  pur_finish_fetch(&s, &err, t0 + 106);
  CHECK_INT(pur_should_fetch_on_menu_open(&s, t0 + 110), 0);

  CHECK_INT(pur_reset_form_for(0, t0), PUR_RESET_NONE);
  CHECK_INT(pur_reset_form_for(t0, t0), PUR_RESET_PAST);
  CHECK_INT(pur_reset_form_for(t0 + 60, t0), PUR_RESET_TODAY);
  CHECK_INT(pur_reset_form_for(t0 + 2 * 86400, t0), PUR_RESET_THIS_WEEK);
  CHECK_INT(pur_reset_form_for(t0 + 10 * 86400, t0), PUR_RESET_LATER);
}
