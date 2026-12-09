#include <stdlib.h>

#include "check.h"
#include "purser.h"

static const int64_t now = 1796742000;
static const int64_t today_1540 = 1796762400;
static const int64_t sat_0900 = 1797084000;
static const int64_t today_0900 = 1796738400;

static void line_tests(void) {
  char b[192];
  pur_window w = {1, 61.6, sat_0900};
  pur_window absent = {0, 0, 0};
  pur_window no_reset = {1, 61.6, 0};
  pur_window past = {1, 61.6, today_0900};
  pur_window half = {1, 12.5, today_1540};
  pur_state s;

  CHECK_INT(pur_window_line("Weekly", &w, now, "Sat 9:00 AM", b, sizeof b), 1);
  CHECK_STR(b, "Weekly: 62% used, resets Sat 9:00 AM");
  pur_window_line("Weekly", &absent, now, NULL, b, sizeof b);
  CHECK_STR(b, "Weekly: not reported");
  pur_window_line("Weekly", &no_reset, now, NULL, b, sizeof b);
  CHECK_STR(b, "Weekly: 62% used");
  pur_window_line("Weekly", &past, now, NULL, b, sizeof b);
  CHECK_STR(b, "Weekly: reset since last update");
  pur_window_line("5-hour", &half, now, "3:40 PM", b, sizeof b);
  CHECK_STR(b, "5-hour: 13% used, resets 3:40 PM");

  pur_state_init(&s);
  CHECK_INT(pur_updated_line(&s, now, b, sizeof b), 0);
  s.last_success = now - 30;
  pur_updated_line(&s, now, b, sizeof b);
  CHECK_STR(b, "Updated just now");
  s.last_success = now - 90;
  pur_updated_line(&s, now, b, sizeof b);
  CHECK_STR(b, "Updated 1 min ago");
  s.last_success = now - 420;
  pur_updated_line(&s, now, b, sizeof b);
  CHECK_STR(b, "Updated 7 min ago");
  s.last_success = now - 7500;
  CHECK_INT(pur_updated_line(&s, now, b, sizeof b), 1);
  CHECK_STR(b, "Updated 2 hr ago");
}

static const char *status(pur_status st, pur_provider p) {
  static char b[192];
  if (!pur_status_line(st, p, b, sizeof b)) return "(none)";
  return b;
}

static void status_tests(void) {
  CHECK_STR(status(PUR_OK, PUR_CLAUDE), "(none)");
  CHECK_STR(status(PUR_CHECKING, PUR_CLAUDE), "Checking\xe2\x80\xa6");
  CHECK_STR(status(PUR_CHECKING, PUR_CODEX), "Checking\xe2\x80\xa6");
  CHECK_STR(status(PUR_NOT_SIGNED_IN, PUR_CLAUDE), "Not signed in: run \"claude\" to sign in");
  CHECK_STR(status(PUR_NOT_SIGNED_IN, PUR_CODEX), "Not signed in: run \"codex\" to sign in");
  CHECK_STR(status(PUR_SIGN_IN_AGAIN, PUR_CLAUDE), "Signed out or expired: run \"claude\" to sign in again");
  CHECK_STR(status(PUR_SIGN_IN_AGAIN, PUR_CODEX), "Signed out or expired: run \"codex\" to sign in again");
  CHECK_STR(status(PUR_NEEDS_REFRESH, PUR_CLAUDE), "Run \"claude\" to refresh");
  CHECK_STR(status(PUR_NEEDS_REFRESH, PUR_CODEX), "Run \"codex\" to refresh");
  CHECK_STR(status(PUR_NO_CLAUDE, PUR_CLAUDE), "Can't find \"claude\" to refresh its login");
  CHECK_STR(status(PUR_API_KEY_MODE, PUR_CODEX),
            "Codex is using an API key; usage limits apply only to ChatGPT sign-in");
  CHECK_STR(status(PUR_KEYCHAIN, PUR_CLAUDE), "Claude's login is in the Keychain; allow access when asked");
  CHECK_STR(status(PUR_OFFLINE, PUR_CLAUDE), "Couldn't reach Anthropic (offline?)");
  CHECK_STR(status(PUR_OFFLINE, PUR_CODEX), "Couldn't reach OpenAI (offline?)");
  CHECK_STR(status(PUR_UNEXPECTED, PUR_CLAUDE), "Unexpected response from Anthropic");
  CHECK_STR(status(PUR_UNEXPECTED, PUR_CODEX), "Unexpected response from OpenAI");
}

static pur_row rows[16];

static void expect_row(int i, pur_row_kind kind, const char *title, int enabled, int checked) {
  CHECK_INT(rows[i].kind, kind);
  if (title) CHECK_STR(rows[i].title, title);
  CHECK_INT(rows[i].enabled, enabled);
  CHECK_INT(rows[i].checked, checked);
}

static void expect_tail(int i) {
  expect_row(i, PUR_ROW_SEPARATOR, NULL, 0, 0);
  expect_row(i + 1, PUR_ROW_CHECK_FOR_UPDATES, "Check for Updates\xe2\x80\xa6", 1, 0);
  expect_row(i + 2, PUR_ROW_QUIT, "Quit", 1, 0);
}

static void menu_tests(void) {
  pur_state s;
  pur_usage u;
  int n;
  memset(&u, 0, sizeof u);
  u.weekly.present = 1;
  u.weekly.used = 61.6;
  u.weekly.resets_at = sat_0900;
  u.five_hour.present = 1;
  u.five_hour.used = 12;
  u.five_hour.resets_at = today_1540;

  pur_state_init(&s);
  pur_begin_fetch(&s, now);
  pur_finish_fetch(&s, PUR_OK, &u, now);
  n = pur_menu_rows(PUR_CODEX, &s, now + 10, "Sat 9:00 AM", "3:40 PM", rows, 16);
  CHECK_INT(n, 9);
  expect_row(0, PUR_ROW_PROVIDER, "Claude", 1, 0);
  CHECK_INT(rows[0].provider, PUR_CLAUDE);
  expect_row(1, PUR_ROW_PROVIDER, "Codex", 1, 1);
  CHECK_INT(rows[1].provider, PUR_CODEX);
  expect_row(2, PUR_ROW_SEPARATOR, NULL, 0, 0);
  expect_row(3, PUR_ROW_INFO, "Weekly: 62% used, resets Sat 9:00 AM", 0, 0);
  expect_row(4, PUR_ROW_INFO, "5-hour: 12% used, resets 3:40 PM", 0, 0);
  expect_row(5, PUR_ROW_INFO, "Updated just now", 0, 0);
  expect_tail(6);

  u.five_hour.present = 0;
  pur_finish_fetch(&s, PUR_OK, &u, now);
  n = pur_menu_rows(PUR_CODEX, &s, now + 10, "Sat 9:00 AM", NULL, rows, 16);
  CHECK_INT(n, 8);
  expect_row(4, PUR_ROW_INFO, "Updated just now", 0, 0);

  pur_finish_fetch(&s, PUR_NEEDS_REFRESH, NULL, now + 20);
  n = pur_menu_rows(PUR_CLAUDE, &s, now + 30, "Sat 9:00 AM", NULL, rows, 16);
  CHECK_INT(n, 9);
  expect_row(0, PUR_ROW_PROVIDER, "Claude", 1, 1);
  expect_row(3, PUR_ROW_INFO, "Weekly: 62% used, resets Sat 9:00 AM", 0, 0);
  expect_row(4, PUR_ROW_INFO, "Updated just now", 0, 0);
  expect_row(5, PUR_ROW_INFO, "Run \"claude\" to refresh", 0, 0);
  expect_tail(6);

  pur_state_init(&s);
  n = pur_menu_rows(PUR_CLAUDE, &s, now, NULL, NULL, rows, 16);
  CHECK_INT(n, 7);
  expect_row(3, PUR_ROW_INFO, "Checking\xe2\x80\xa6", 0, 0);
  expect_tail(4);

  s.status = PUR_NOT_SIGNED_IN;
  n = pur_menu_rows(PUR_CLAUDE, &s, now, NULL, NULL, rows, 16);
  CHECK_INT(n, 7);
  expect_row(3, PUR_ROW_INFO, "Not signed in: run \"claude\" to sign in", 0, 0);

  CHECK_INT(pur_menu_rows(PUR_CLAUDE, &s, now, NULL, NULL, rows, 3), -1);
}

void run_menu_tests(void) {
  line_tests();
  status_tests();
  menu_tests();
}
