#include <stdlib.h>

#include "check.h"
#include "purser.h"

static pur_status parse(pur_status (*fn)(const char *, size_t, pur_usage *), const char *rel, pur_usage *u) {
  size_t n;
  char *b = fixture(rel, &n);
  pur_status st = fn(b, n, u);
  free(b);
  return st;
}

static void claude_tests(void) {
  pur_usage u;
  CHECK_INT(parse(pur_parse_claude_usage, "claude/usage-live.json", &u), PUR_OK);
  CHECK_INT(u.weekly.present, 1);
  CHECK_NEAR(u.weekly.used, 89.0, 1e-9);
  CHECK_INT(u.weekly.resets_at, 1797076800);
  CHECK_INT(u.five_hour.present, 0);

  CHECK_INT(parse(pur_parse_claude_usage, "claude/both-windows.json", &u), PUR_OK);
  CHECK_NEAR(u.weekly.used, 61.6, 1e-9);
  CHECK_INT(u.weekly.resets_at, 1797084000);
  CHECK_INT(u.five_hour.present, 1);
  CHECK_NEAR(u.five_hour.used, 12, 1e-9);
  CHECK_INT(u.five_hour.resets_at, 1796762400);

  CHECK_INT(parse(pur_parse_claude_usage, "claude/no-weekly.json", &u), PUR_OK);
  CHECK_INT(u.weekly.present, 0);

  CHECK_INT(parse(pur_parse_claude_usage, "claude/over-100.json", &u), PUR_OK);
  CHECK_NEAR(u.weekly.used, 100, 1e-9);

  CHECK_INT(parse(pur_parse_claude_usage, "claude/string-percent.json", &u), PUR_UNEXPECTED);
  CHECK_INT(u.weekly.present, 0);

  CHECK_INT(parse(pur_parse_claude_usage, "claude/fractional-reset.json", &u), PUR_OK);
  CHECK_INT(u.weekly.resets_at, 1797084000);

  CHECK_INT(parse(pur_parse_claude_usage, "not-json.html", &u), PUR_UNEXPECTED);
  CHECK_INT(u.weekly.present, 0);
  CHECK_INT(pur_parse_claude_usage("[1,2]", 5, &u), PUR_UNEXPECTED);
}

static void codex_tests(void) {
  pur_usage u;
  CHECK_INT(parse(pur_parse_codex_usage, "codex/usage-live.json", &u), PUR_OK);
  CHECK_INT(u.weekly.present, 1);
  CHECK_NEAR(u.weekly.used, 100, 1e-9);
  CHECK_INT(u.weekly.resets_at, 1797108436);
  CHECK_INT(u.five_hour.present, 0);

  CHECK_INT(parse(pur_parse_codex_usage, "codex/both-windows.json", &u), PUR_OK);
  CHECK_NEAR(u.weekly.used, 61.6, 1e-9);
  CHECK_INT(u.weekly.resets_at, 1797084000);
  CHECK_NEAR(u.five_hour.used, 12, 1e-9);
  CHECK_INT(u.five_hour.resets_at, 1797205200);

  CHECK_INT(parse(pur_parse_codex_usage, "codex/windows-swapped.json", &u), PUR_OK);
  CHECK_NEAR(u.weekly.used, 40, 1e-9);
  CHECK_NEAR(u.five_hour.used, 7, 1e-9);

  CHECK_INT(parse(pur_parse_codex_usage, "codex/no-window-seconds.json", &u), PUR_OK);
  CHECK_NEAR(u.weekly.used, 40, 1e-9);
  CHECK_NEAR(u.five_hour.used, 7, 1e-9);

  CHECK_INT(parse(pur_parse_codex_usage, "codex/negative.json", &u), PUR_OK);
  CHECK_NEAR(u.weekly.used, 0, 1e-9);

  CHECK_INT(parse(pur_parse_codex_usage, "not-json.html", &u), PUR_UNEXPECTED);
  CHECK_INT(u.weekly.present, 0);
  CHECK_INT(pur_parse_codex_usage("{\"rate_limit\":{\"primary_window\":{\"used_percent\":\"5\"}}}", strlen("{\"rate_limit\":{\"primary_window\":{\"used_percent\":\"5\"}}}"), &u),
            PUR_UNEXPECTED);
}

static void iso8601_tests(void) {
  CHECK_INT(pur_parse_iso8601("2026-12-12T14:00:00Z"), 1797084000);
  CHECK_INT(pur_parse_iso8601("2026-12-12T09:00:00-05:00"), 1797084000);
  CHECK_INT(pur_parse_iso8601("2026-12-12T14:00:00.123456+00:00"), 1797084000);
  CHECK_INT(pur_parse_iso8601("garbage"), 0);
  CHECK_INT(pur_parse_iso8601(""), 0);
}

void run_parse_tests(void) {
  claude_tests();
  codex_tests();
  iso8601_tests();
}
