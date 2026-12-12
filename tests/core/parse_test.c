#include <stdlib.h>

#include "check.h"
#include "purser.h"

void run_parse_tests(void) {
  char *buf;
  size_t len;
  pur_provider_result r;

  CHECK_INT(pur_parse_iso8601("2026-12-08T20:40:00Z"), 1796762400);
  CHECK_INT(pur_parse_iso8601("2026-12-08T20:40:00.123456Z"), 1796762400);
  CHECK_INT(pur_parse_iso8601("2026-12-08T15:40:00-05:00"), 1796762400);
  CHECK_INT(pur_parse_iso8601("2026-12-08T22:10:00+01:30"), 1796762400);
  CHECK_INT(pur_parse_iso8601("not-a-date"), 0);
  CHECK_INT(pur_parse_iso8601("2026-13-01T00:00:00Z"), 0);

  buf = fixture("provider/ok-two-windows.json", &len);
  pur_parse_provider_output(buf, len, &r);
  free(buf);
  CHECK_INT(r.status, PUR_OK);
  CHECK_STR(r.name, "Claude");
  CHECK_INT(r.usage.has_remaining, 1);
  CHECK_NEAR(r.usage.remaining, 38.0, 1e-9);
  CHECK_INT(r.usage.nwindows, 2);
  CHECK_STR(r.usage.windows[0].label, "Weekly");
  CHECK_INT(r.usage.windows[0].has_percent, 1);
  CHECK_NEAR(r.usage.windows[0].used, 62.0, 1e-9);
  CHECK_INT(r.usage.windows[0].resets_at, 1797084000);
  CHECK_STR(r.usage.windows[1].label, "5-hour");
  CHECK_NEAR(r.usage.windows[1].used, 12.0, 1e-9);
  CHECK_INT(r.usage.windows[1].resets_at, 1796762400);

  buf = fixture("provider/ok-tightest-fallback.json", &len);
  pur_parse_provider_output(buf, len, &r);
  free(buf);
  CHECK_INT(r.status, PUR_OK);
  CHECK_STR(r.name, "Antigravity");
  CHECK_INT(r.usage.has_remaining, 1);
  CHECK_NEAR(r.usage.remaining, 20.0, 1e-9);
  CHECK_INT(r.usage.nwindows, 2);
  CHECK_STR(r.usage.windows[0].label, "Gemini");
  CHECK_NEAR(r.usage.windows[0].used, 45.0, 1e-9);
  CHECK_STR(r.usage.windows[1].label, "Claude / GPT");
  CHECK_NEAR(r.usage.windows[1].used, 80.0, 1e-9);

  buf = fixture("provider/ok-detail.json", &len);
  pur_parse_provider_output(buf, len, &r);
  free(buf);
  CHECK_INT(r.status, PUR_OK);
  CHECK_STR(r.name, "Cloud Budget");
  CHECK_NEAR(r.usage.remaining, 29.0, 1e-9);
  CHECK_INT(r.usage.nwindows, 2);
  CHECK_STR(r.usage.windows[0].detail, "$14.20 / $20.00");
  CHECK_INT(r.usage.windows[0].has_percent, 1);
  CHECK_STR(r.usage.windows[1].detail, "420 / 500 credits");
  CHECK_INT(r.usage.windows[1].has_percent, 0);

  buf = fixture("provider/error-message.json", &len);
  pur_parse_provider_output(buf, len, &r);
  free(buf);
  CHECK_INT(r.status, PUR_ERROR);
  CHECK_STR(r.name, "Codex");
  CHECK_STR(r.message, "Not signed in: run \"codex\" to sign in");

  buf = fixture("provider/bad-version.json", &len);
  pur_parse_provider_output(buf, len, &r);
  free(buf);
  CHECK_INT(r.status, PUR_UNEXPECTED);

  buf = fixture("not-json.html", &len);
  pur_parse_provider_output(buf, len, &r);
  free(buf);
  CHECK_INT(r.status, PUR_UNEXPECTED);

  pur_parse_provider_output("", 0, &r);
  CHECK_INT(r.status, PUR_UNEXPECTED);

  {
    const char *err_no_msg = "{\"version\":1,\"status\":\"error\"}";
    pur_parse_provider_output(err_no_msg, strlen(err_no_msg), &r);
    CHECK_INT(r.status, PUR_ERROR);
    CHECK_STR(r.message, "Unavailable");
  }
}
