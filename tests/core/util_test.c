#include <math.h>

#include "check.h"
#include "purser.h"

void run_util_tests(void) {
  char buf[64];

  CHECK_NEAR(pur_clamp_percent(-5.0), 0.0, 1e-9);
  CHECK_NEAR(pur_clamp_percent(0.0), 0.0, 1e-9);
  CHECK_NEAR(pur_clamp_percent(42.5), 42.5, 1e-9);
  CHECK_NEAR(pur_clamp_percent(100.0), 100.0, 1e-9);
  CHECK_NEAR(pur_clamp_percent(150.0), 100.0, 1e-9);
  CHECK_NEAR(pur_clamp_percent(NAN), 0.0, 1e-9);

  pur_title_case_id("claude", buf, sizeof buf);
  CHECK_STR(buf, "Claude");
  pur_title_case_id("jetbrains-junie", buf, sizeof buf);
  CHECK_STR(buf, "Jetbrains Junie");
  pur_title_case_id("my_cloud_cap", buf, sizeof buf);
  CHECK_STR(buf, "My Cloud Cap");
  pur_title_case_id("", buf, sizeof buf);
  CHECK_STR(buf, "");
}
