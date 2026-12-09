#include <stdlib.h>

#include "check.h"
#include "purser.h"

static const int64_t now = 1796817600;

static pur_status claude(const char *rel, pur_credentials *c) {
  size_t n;
  char *b = fixture(rel, &n);
  pur_status st = pur_read_claude_credentials(b, n, now, c);
  free(b);
  return st;
}

static pur_status codex(const char *rel, pur_credentials *c) {
  size_t n;
  char *b = fixture(rel, &n);
  pur_status st = pur_read_codex_credentials(b, n, c);
  free(b);
  return st;
}

static void claude_tests(void) {
  pur_credentials c;
  char *big;
  size_t i, n;
  CHECK_INT(claude("credentials/claude-ok.json", &c), PUR_OK);
  CHECK_STR(c.token, "sk-ant-oat01-FAKE-ok");
  CHECK_INT(c.expires_at, 1796832000);
  CHECK_INT(c.refresh_expires_at, 1799409600);
  CHECK_STR(c.account_id, "");

  CHECK_INT(claude("credentials/claude-expired.json", &c), PUR_NEEDS_REFRESH);
  CHECK_STR(c.token, "sk-ant-oat01-FAKE-expired");
  CHECK_INT(c.expires_at, 1796814000);

  CHECK_INT(claude("credentials/claude-refresh-expired.json", &c), PUR_SIGN_IN_AGAIN);
  CHECK_INT(claude("credentials/claude-truncated.json", &c), PUR_UNEXPECTED);
  CHECK_INT(pur_read_claude_credentials(NULL, 0, now, &c), PUR_NOT_SIGNED_IN);
  CHECK_INT(pur_read_claude_credentials("{}", 2, now, &c), PUR_NOT_SIGNED_IN);

  n = 9000 + 64;
  big = malloc(n);
  strcpy(big, "{\"claudeAiOauth\":{\"expiresAt\":1796832000000,\"accessToken\":\"");
  for (i = strlen(big); i < 9000; i++) big[i] = 'x';
  strcpy(big + 9000, "\"}}");
  CHECK_INT(pur_read_claude_credentials(big, strlen(big), now, &c), PUR_UNEXPECTED);
  free(big);
}

static void codex_tests(void) {
  pur_credentials c;
  CHECK_INT(codex("credentials/codex-ok.json", &c), PUR_OK);
  CHECK_STR(c.token, "eyFAKE.access");
  CHECK_STR(c.account_id, "acct-FAKE");
  CHECK_INT(codex("credentials/codex-apikey.json", &c), PUR_API_KEY_MODE);
  CHECK_INT(codex("credentials/codex-no-tokens.json", &c), PUR_NOT_SIGNED_IN);
  CHECK_INT(pur_read_codex_credentials(NULL, 0, &c), PUR_NOT_SIGNED_IN);
  CHECK_INT(pur_read_codex_credentials("{\"tokens\":", 10, &c), PUR_UNEXPECTED);
  {
    char big[9100];
    size_t i;
    strcpy(big, "{\"tokens\":{\"access_token\":\"");
    for (i = strlen(big); i < 9000; i++) big[i] = 'x';
    strcpy(big + 9000, "\"}}");
    CHECK_INT(pur_read_codex_credentials(big, strlen(big), &c), PUR_UNEXPECTED);
  }
}

static void path_tests(void) {
  char buf[256];
  CHECK_INT(pur_claude_credentials_path(NULL, "/Users/x", buf, sizeof buf), 0);
  CHECK_STR(buf, "/Users/x/.claude/.credentials.json");
  CHECK_INT(pur_claude_credentials_path("", "/Users/x", buf, sizeof buf), 0);
  CHECK_STR(buf, "/Users/x/.claude/.credentials.json");
  CHECK_INT(pur_claude_credentials_path("/c", "/Users/x", buf, sizeof buf), 0);
  CHECK_STR(buf, "/c/.credentials.json");
  CHECK_INT(pur_codex_auth_path(NULL, "/Users/x", buf, sizeof buf), 0);
  CHECK_STR(buf, "/Users/x/.codex/auth.json");
  CHECK_INT(pur_codex_auth_path("/h", "/Users/x", buf, sizeof buf), 0);
  CHECK_STR(buf, "/h/auth.json");
  CHECK_INT(pur_codex_auth_path(NULL, "/Users/x", buf, 8), -1);
}

void run_creds_tests(void) {
  claude_tests();
  codex_tests();
  path_tests();
}
