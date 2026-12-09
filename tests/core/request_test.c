#include <stdlib.h>

#include "check.h"
#include "purser.h"

static pur_request req;

static void request_tests(void) {
  pur_credentials c;
  memset(&c, 0, sizeof c);
  strcpy(c.token, "T");
  pur_usage_request(PUR_CLAUDE, &c, "20261209.1", &req);
  CHECK_STR(req.url, "https://api.anthropic.com/api/oauth/usage");
  CHECK_INT(req.nheaders, 4);
  CHECK_STR(req.name[0], "Authorization");
  CHECK_STR(req.value[0], "Bearer T");
  CHECK_STR(req.name[1], "Accept");
  CHECK_STR(req.value[1], "application/json");
  CHECK_STR(req.name[2], "anthropic-beta");
  CHECK_STR(req.value[2], "oauth-2025-04-20");
  CHECK_STR(req.name[3], "User-Agent");
  CHECK_STR(req.value[3], "Purser/20261209.1");

  strcpy(c.account_id, "A");
  pur_usage_request(PUR_CODEX, &c, "20261209.1", &req);
  CHECK_STR(req.url, "https://chatgpt.com/backend-api/wham/usage");
  CHECK_INT(req.nheaders, 4);
  CHECK_STR(req.value[0], "Bearer T");
  CHECK_STR(req.name[1], "Accept");
  CHECK_STR(req.name[2], "User-Agent");
  CHECK_STR(req.value[2], "Purser/20261209.1");
  CHECK_STR(req.name[3], "ChatGPT-Account-Id");
  CHECK_STR(req.value[3], "A");

  c.account_id[0] = '\0';
  pur_usage_request(PUR_CODEX, &c, "20261209.1", &req);
  CHECK_INT(req.nheaders, 3);
}

static void classify_tests(void) {
  size_t n;
  char *html = fixture("not-json.html", &n);
  const char *json = "{\"error\":\"unauthorized\"}";
  CHECK_INT(pur_classify_response(PUR_CLAUDE, 1, 0, NULL, 0), PUR_OFFLINE);
  CHECK_INT(pur_classify_response(PUR_CODEX, 1, 0, NULL, 0), PUR_OFFLINE);
  CHECK_INT(pur_classify_response(PUR_CLAUDE, 0, 200, "{}", 2), PUR_OK);
  CHECK_INT(pur_classify_response(PUR_CLAUDE, 0, 401, json, strlen(json)), PUR_NEEDS_REFRESH);
  CHECK_INT(pur_classify_response(PUR_CODEX, 0, 401, json, strlen(json)), PUR_SIGN_IN_AGAIN);
  CHECK_INT(pur_classify_response(PUR_CLAUDE, 0, 403, json, strlen(json)), PUR_NEEDS_REFRESH);
  CHECK_INT(pur_classify_response(PUR_CODEX, 0, 403, json, strlen(json)), PUR_SIGN_IN_AGAIN);
  CHECK_INT(pur_classify_response(PUR_CODEX, 0, 403, html, n), PUR_UNEXPECTED);
  CHECK_INT(pur_classify_response(PUR_CLAUDE, 0, 403, html, n), PUR_UNEXPECTED);
  CHECK_INT(pur_classify_response(PUR_CODEX, 0, 429, json, strlen(json)), PUR_UNEXPECTED);
  CHECK_INT(pur_classify_response(PUR_CODEX, 0, 500, NULL, 0), PUR_UNEXPECTED);
  free(html);
}

void run_request_tests(void) {
  request_tests();
  classify_tests();
}
