#include <stdio.h>
#include <string.h>

#include "purser.h"
#include "yyjson.h"

static void add(pur_request *r, const char *name, const char *value) {
  if (r->nheaders >= PUR_MAX_HEADERS) return;
  snprintf(r->name[r->nheaders], sizeof r->name[0], "%s", name);
  snprintf(r->value[r->nheaders], sizeof r->value[0], "%s", value);
  r->nheaders++;
}

void pur_usage_request(pur_provider p, const pur_credentials *c, const char *app_version, pur_request *out) {
  char buf[sizeof out->value[0]];
  memset(out, 0, sizeof *out);
  snprintf(out->url, sizeof out->url, "%s",
           p == PUR_CODEX ? "https://chatgpt.com/backend-api/wham/usage"
                          : "https://api.anthropic.com/api/oauth/usage");
  snprintf(buf, sizeof buf, "Bearer %s", c->token);
  add(out, "Authorization", buf);
  add(out, "Accept", "application/json");
  if (p == PUR_CLAUDE) add(out, "anthropic-beta", "oauth-2025-04-20");
  snprintf(buf, sizeof buf, "Purser/%s", app_version);
  add(out, "User-Agent", buf);
  if (p == PUR_CODEX && c->account_id[0]) add(out, "ChatGPT-Account-Id", c->account_id);
}

static int is_json(const char *body, size_t len) {
  yyjson_doc *doc;
  if (!body || len == 0) return 0;
  doc = yyjson_read(body, len, 0);
  if (!doc) return 0;
  yyjson_doc_free(doc);
  return 1;
}

pur_status pur_classify_response(pur_provider p, int transport_failed, int http_status, const char *body,
                                 size_t len) {
  if (transport_failed) return PUR_OFFLINE;
  if (http_status >= 200 && http_status < 300) return PUR_OK;
  if (http_status == 401 || (http_status == 403 && is_json(body, len)))
    return p == PUR_CLAUDE ? PUR_NEEDS_REFRESH : PUR_SIGN_IN_AGAIN;
  return PUR_UNEXPECTED;
}
