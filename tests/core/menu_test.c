#include <string.h>

#include "check.h"
#include "purser.h"

void run_menu_tests(void) {
  int64_t now = 1796742000;
  pur_row rows[64];
  char line[192], tip[256];
  pur_window w;
  pur_state s1, s2, s3;
  pur_provider_result ok;
  int n;

  /* Window line formatting */
  memset(&w, 0, sizeof w);
  snprintf(w.label, sizeof w.label, "Weekly");
  w.has_percent = 1;
  w.used = 62.4;
  w.resets_at = now + 1000;
  CHECK(pur_window_line(&w, now, "Sat 9:00 AM", line, sizeof line));
  CHECK_STR(line, "Weekly: 62% used, resets Sat 9:00 AM");

  w.resets_at = now - 10;
  CHECK(pur_window_line(&w, now, "Sat 9:00 AM", line, sizeof line));
  CHECK_STR(line, "Weekly: reset since last update");

  memset(&w, 0, sizeof w);
  snprintf(w.label, sizeof w.label, "Monthly");
  snprintf(w.detail, sizeof w.detail, "$14.20 / $20.00");
  w.has_percent = 1;
  w.used = 71;
  CHECK(pur_window_line(&w, now, NULL, line, sizeof line));
  CHECK_STR(line, "Monthly: $14.20 / $20.00 (71% used)");

  w.has_percent = 0;
  CHECK(pur_window_line(&w, now, NULL, line, sizeof line));
  CHECK_STR(line, "Monthly: $14.20 / $20.00");

  /* 0 providers installed */
  n = pur_menu_rows(NULL, 0, now, rows, 64);
  CHECK_INT(n, 4);
  CHECK_INT(rows[0].kind, PUR_ROW_INFO);
  CHECK_STR(rows[0].title, "No providers installed");
  CHECK_INT(rows[1].kind, PUR_ROW_SEPARATOR);
  CHECK_INT(rows[2].kind, PUR_ROW_CHECK_FOR_UPDATES);
  CHECK_INT(rows[3].kind, PUR_ROW_QUIT);
  CHECK(pur_tooltip_text(NULL, 0, now, tip, sizeof tip));
  CHECK_STR(tip, "Purser");

  /* 1 provider discovered but disabled */
  pur_state_init(&s1);
  {
    pur_menu_provider mp[1] = {{"claude", "Claude", 0, &s1, NULL}};
    n = pur_menu_rows(mp, 1, now, rows, 64);
    CHECK_INT(n, 5);
    CHECK_STR(rows[0].title, "No services enabled");
    CHECK_INT(rows[2].kind, PUR_ROW_SERVICES_MENU);
  }

  /* 1 provider enabled with live data */
  memset(&ok, 0, sizeof ok);
  ok.status = PUR_OK;
  ok.usage.has_remaining = 1;
  ok.usage.remaining = 38.0;
  ok.usage.nwindows = 2;
  snprintf(ok.usage.windows[0].label, sizeof ok.usage.windows[0].label, "Weekly");
  ok.usage.windows[0].has_percent = 1;
  ok.usage.windows[0].used = 62.0;
  ok.usage.windows[0].resets_at = now + 7200;
  snprintf(ok.usage.windows[1].label, sizeof ok.usage.windows[1].label, "5-hour");
  ok.usage.windows[1].has_percent = 1;
  ok.usage.windows[1].used = 12.0;
  ok.usage.windows[1].resets_at = now + 1800;
  pur_finish_fetch(&s1, &ok, now - 120);

  {
    const char *rt1[2] = {"Sat 9:00 AM", "3:40 PM"};
    pur_menu_provider mp[1] = {{"claude", "Claude", 1, &s1, rt1}};
    n = pur_menu_rows(mp, 1, now, rows, 64);
    CHECK_INT(n, 8);
    CHECK_INT(rows[0].kind, PUR_ROW_SERVICE_HEADER);
    CHECK_STR(rows[0].title, "Claude");
    CHECK_INT(rows[0].enabled, 1);
    CHECK_INT(rows[0].stale, 0);
    CHECK_NEAR(rows[0].remaining, 38.0, 1e-9);
    CHECK_INT(rows[1].indented, 1);
    CHECK_STR(rows[1].title, "Weekly: 62% used, resets Sat 9:00 AM");
    CHECK_STR(rows[2].title, "5-hour: 12% used, resets 3:40 PM");
    CHECK_STR(rows[3].title, "Updated 2 min ago");
    CHECK_INT(rows[4].kind, PUR_ROW_SEPARATOR);
    CHECK_INT(rows[5].kind, PUR_ROW_SERVICES_MENU);
    CHECK_INT(rows[6].kind, PUR_ROW_CHECK_FOR_UPDATES);
    CHECK_INT(rows[7].kind, PUR_ROW_QUIT);
    CHECK(pur_tooltip_text(mp, 1, now, tip, sizeof tip));
    CHECK_STR(tip, "Claude: 38% left");
  }

  /* 3 providers (2 enabled, 1 disabled): separators between enabled services */
  pur_state_init(&s2);
  pur_state_init(&s3);
  {
    pur_provider_result err;
    memset(&err, 0, sizeof err);
    err.status = PUR_ERROR;
    snprintf(err.message, sizeof err.message, "Not signed in");
    pur_finish_fetch(&s3, &err, now);
  }
  {
    const char *rt1[2] = {"Sat 9:00 AM", "3:40 PM"};
    pur_menu_provider mp[3] = {
        {"agy", "Antigravity", 1, &s3, NULL},
        {"claude", "Claude", 1, &s1, rt1},
        {"codex", "Codex", 0, &s2, NULL},
    };
    n = pur_menu_rows(mp, 3, now, rows, 64);
    CHECK_INT(n, 11);
    CHECK_INT(rows[0].kind, PUR_ROW_SERVICE_HEADER);
    CHECK_STR(rows[0].title, "Antigravity");
    CHECK_INT(rows[0].stale, 1);
    CHECK_STR(rows[1].title, "Not signed in");
    CHECK_INT(rows[2].kind, PUR_ROW_SEPARATOR);
    CHECK_INT(rows[3].kind, PUR_ROW_SERVICE_HEADER);
    CHECK_STR(rows[3].title, "Claude");
    CHECK_INT(rows[3].provider_index, 1);
    CHECK(pur_tooltip_text(mp, 3, now, tip, sizeof tip));
    CHECK_STR(tip, "Antigravity: no data \xc2\xb7 Claude: 38% left");
  }
}
