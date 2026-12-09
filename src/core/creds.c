#include <stdio.h>
#include <string.h>

#include "purser.h"
#include "yyjson.h"

static int join(const char *dir, const char *rest, char *buf, size_t n) {
  int w = snprintf(buf, n, "%s/%s", dir, rest);
  return (w < 0 || (size_t)w >= n) ? -1 : 0;
}

int pur_claude_credentials_path(const char *claude_config_dir, const char *home, char *buf, size_t n) {
  if (claude_config_dir && *claude_config_dir) return join(claude_config_dir, ".credentials.json", buf, n);
  return join(home, ".claude/.credentials.json", buf, n);
}

int pur_codex_auth_path(const char *codex_home, const char *home, char *buf, size_t n) {
  if (codex_home && *codex_home) return join(codex_home, "auth.json", buf, n);
  return join(home, ".codex/auth.json", buf, n);
}

static int copy_str(yyjson_val *v, char *dst, size_t n) {
  size_t len;
  if (!yyjson_is_str(v)) return -1;
  len = yyjson_get_len(v);
  if (len == 0 || len >= n) return -1;
  memcpy(dst, yyjson_get_str(v), len);
  dst[len] = '\0';
  return 0;
}

static int64_t ms_to_s(yyjson_val *v) { return yyjson_is_num(v) ? (int64_t)(yyjson_get_num(v) / 1000) : 0; }

pur_status pur_read_claude_credentials(const char *json, size_t len, int64_t now, pur_credentials *out) {
  yyjson_doc *doc;
  yyjson_val *root, *oauth, *tok;
  pur_status st = PUR_OK;
  memset(out, 0, sizeof *out);
  if (!json) return PUR_NOT_SIGNED_IN;
  doc = yyjson_read(json, len, 0);
  if (!doc) return PUR_UNEXPECTED;
  root = yyjson_doc_get_root(doc);
  oauth = yyjson_is_obj(root) ? yyjson_obj_get(root, "claudeAiOauth") : NULL;
  tok = yyjson_is_obj(oauth) ? yyjson_obj_get(oauth, "accessToken") : NULL;
  if (!yyjson_is_obj(root)) {
    st = PUR_UNEXPECTED;
  } else if (!tok || yyjson_is_null(tok)) {
    st = PUR_NOT_SIGNED_IN;
  } else if (copy_str(tok, out->token, sizeof out->token) != 0) {
    st = PUR_UNEXPECTED;
  } else {
    out->expires_at = ms_to_s(yyjson_obj_get(oauth, "expiresAt"));
    out->refresh_expires_at = ms_to_s(yyjson_obj_get(oauth, "refreshTokenExpiresAt"));
    if (out->expires_at && out->expires_at <= now) {
      st = (out->refresh_expires_at && out->refresh_expires_at <= now) ? PUR_SIGN_IN_AGAIN : PUR_NEEDS_REFRESH;
    }
  }
  yyjson_doc_free(doc);
  if (st != PUR_OK && st != PUR_NEEDS_REFRESH) memset(out, 0, sizeof *out);
  return st;
}

pur_status pur_read_codex_credentials(const char *json, size_t len, pur_credentials *out) {
  yyjson_doc *doc;
  yyjson_val *root, *mode, *tokens, *key;
  pur_status st = PUR_OK;
  memset(out, 0, sizeof *out);
  if (!json) return PUR_NOT_SIGNED_IN;
  doc = yyjson_read(json, len, 0);
  if (!doc) return PUR_UNEXPECTED;
  root = yyjson_doc_get_root(doc);
  if (!yyjson_is_obj(root)) {
    yyjson_doc_free(doc);
    return PUR_UNEXPECTED;
  }
  mode = yyjson_obj_get(root, "auth_mode");
  tokens = yyjson_obj_get(root, "tokens");
  key = yyjson_obj_get(root, "OPENAI_API_KEY");
  if ((yyjson_is_str(mode) && strcmp(yyjson_get_str(mode), "apikey") == 0) ||
      (!yyjson_is_obj(tokens) && yyjson_is_str(key))) {
    st = PUR_API_KEY_MODE;
  } else if (!yyjson_is_obj(tokens)) {
    st = PUR_NOT_SIGNED_IN;
  } else if (!yyjson_is_str(yyjson_obj_get(tokens, "access_token"))) {
    st = PUR_NOT_SIGNED_IN;
  } else if (copy_str(yyjson_obj_get(tokens, "access_token"), out->token, sizeof out->token) != 0) {
    st = PUR_UNEXPECTED;
  } else if (yyjson_is_str(yyjson_obj_get(tokens, "account_id")) &&
             copy_str(yyjson_obj_get(tokens, "account_id"), out->account_id, sizeof out->account_id) != 0) {
    st = PUR_UNEXPECTED;
  }
  yyjson_doc_free(doc);
  if (st != PUR_OK) memset(out, 0, sizeof *out);
  return st;
}
