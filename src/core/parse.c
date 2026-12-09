#include <stdio.h>
#include <string.h>

#include "purser.h"
#include "yyjson.h"

static int64_t days_from_civil(int64_t y, int m, int d) {
  int64_t era, yoe, doy, doe;
  y -= m <= 2;
  era = (y >= 0 ? y : y - 399) / 400;
  yoe = y - era * 400;
  doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

int64_t pur_parse_iso8601(const char *s) {
  int y, mo, d, h, mi, sec, consumed = 0, oh = 0, om = 0, sign = 0;
  const char *p;
  if (!s || sscanf(s, "%4d-%2d-%2dT%2d:%2d:%2d%n", &y, &mo, &d, &h, &mi, &sec, &consumed) != 6 || consumed != 19)
    return 0;
  if (mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || sec > 60) return 0;
  p = s + consumed;
  if (*p == '.') {
    p++;
    while (*p >= '0' && *p <= '9') p++;
  }
  if (*p == 'Z') {
    p++;
  } else if (*p == '+' || *p == '-') {
    sign = *p == '-' ? -1 : 1;
    if (sscanf(p + 1, "%2d:%2d", &oh, &om) != 2) return 0;
    p += 6;
  } else {
    return 0;
  }
  if (*p != '\0') return 0;
  return days_from_civil(y, mo, d) * 86400 + h * 3600 + mi * 60 + sec - sign * (oh * 3600 + om * 60);
}

static int read_window(yyjson_val *w, const char *pct_key, const char *reset_key, int reset_is_iso,
                       pur_window *out) {
  yyjson_val *pct, *reset;
  memset(out, 0, sizeof *out);
  if (!yyjson_is_obj(w)) return 0;
  pct = yyjson_obj_get(w, pct_key);
  if (!pct || yyjson_is_null(pct)) return 0;
  if (!yyjson_is_num(pct)) return -1;
  out->present = 1;
  out->used = pur_clamp_percent(yyjson_get_num(pct));
  reset = yyjson_obj_get(w, reset_key);
  if (reset_is_iso && yyjson_is_str(reset)) out->resets_at = pur_parse_iso8601(yyjson_get_str(reset));
  if (!reset_is_iso && yyjson_is_num(reset)) out->resets_at = (int64_t)yyjson_get_num(reset);
  return 0;
}

static yyjson_doc *read_object(const char *body, size_t len, yyjson_val **root) {
  yyjson_doc *doc;
  if (!body) return NULL;
  doc = yyjson_read(body, len, 0);
  if (!doc) return NULL;
  *root = yyjson_doc_get_root(doc);
  if (!yyjson_is_obj(*root)) {
    yyjson_doc_free(doc);
    return NULL;
  }
  return doc;
}

pur_status pur_parse_claude_usage(const char *body, size_t len, pur_usage *out) {
  yyjson_val *root;
  yyjson_doc *doc = read_object(body, len, &root);
  memset(out, 0, sizeof *out);
  if (!doc) return PUR_UNEXPECTED;
  if (read_window(yyjson_obj_get(root, "seven_day"), "utilization", "resets_at", 1, &out->weekly) != 0 ||
      read_window(yyjson_obj_get(root, "five_hour"), "utilization", "resets_at", 1, &out->five_hour) != 0) {
    yyjson_doc_free(doc);
    memset(out, 0, sizeof *out);
    return PUR_UNEXPECTED;
  }
  yyjson_doc_free(doc);
  return PUR_OK;
}

static int codex_kind(yyjson_val *w) {
  yyjson_val *secs = yyjson_is_obj(w) ? yyjson_obj_get(w, "limit_window_seconds") : NULL;
  double s;
  if (!yyjson_is_num(secs)) return 0;
  s = yyjson_get_num(secs);
  if (s >= 518400) return 1;
  if (s <= 21600) return 2;
  return 0;
}

pur_status pur_parse_codex_usage(const char *body, size_t len, pur_usage *out) {
  yyjson_val *root, *rl, *win[2];
  pur_window parsed[2];
  int i, kind[2];
  yyjson_doc *doc = read_object(body, len, &root);
  memset(out, 0, sizeof *out);
  if (!doc) return PUR_UNEXPECTED;
  rl = yyjson_obj_get(root, "rate_limit");
  if (!yyjson_is_obj(rl)) {
    yyjson_doc_free(doc);
    return PUR_UNEXPECTED;
  }
  win[0] = yyjson_obj_get(rl, "primary_window");
  win[1] = yyjson_obj_get(rl, "secondary_window");
  for (i = 0; i < 2; i++) {
    if (read_window(win[i], "used_percent", "reset_at", 0, &parsed[i]) != 0) {
      yyjson_doc_free(doc);
      memset(out, 0, sizeof *out);
      return PUR_UNEXPECTED;
    }
    kind[i] = codex_kind(win[i]);
  }
  yyjson_doc_free(doc);
  for (i = 0; i < 2; i++) {
    if (!parsed[i].present) continue;
    if (kind[i] == 1 && !out->weekly.present) out->weekly = parsed[i];
    if (kind[i] == 2 && !out->five_hour.present) out->five_hour = parsed[i];
  }
  /* spec: without limit_window_seconds, CodexBar reads primary as the session window and secondary as weekly */
  if (kind[1] == 0 && parsed[1].present && !out->weekly.present) out->weekly = parsed[1];
  if (kind[0] == 0 && parsed[0].present && !out->five_hour.present) out->five_hour = parsed[0];
  return PUR_OK;
}
