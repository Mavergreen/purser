#include <stdlib.h>

#include "check.h"
#include "purser.h"

void run_util_tests(void) {
  char *b = NULL;
  size_t n = 0;
  CHECK_NEAR(pur_clamp_percent(120), 100, 1e-9);
  CHECK_NEAR(pur_clamp_percent(-3), 0, 1e-9);
  CHECK_NEAR(pur_clamp_percent(61.6), 61.6, 1e-9);
  CHECK_STR(pur_provider_name(PUR_CODEX), "Codex");
  CHECK_STR(pur_provider_name(PUR_CLAUDE), "Claude");
  CHECK_STR(pur_provider_company(PUR_CLAUDE), "Anthropic");
  CHECK_STR(pur_provider_company(PUR_CODEX), "OpenAI");
  CHECK_STR(pur_provider_cli(PUR_CLAUDE), "claude");
  CHECK_STR(pur_provider_cli(PUR_CODEX), "codex");
  CHECK_INT(pur_read_file("/nonexistent/x", &b, &n), -1);
  CHECK_INT(pur_read_file("tests/core/check.h", &b, &n), 0);
  CHECK(n > 0 && b && b[n] == '\0');
  free(b);
}
