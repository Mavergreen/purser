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

static void copy_str_trunc(yyjson_val *v, char *dst, size_t n) {
  size_t len;
  if (!yyjson_is_str(v) || n == 0) return;
  len = yyjson_get_len(v);
  if (len >= n) len = n - 1;
  memcpy(dst, yyjson_get_str(v), len);
  dst[len] = '\0';
}

static int64_t parse_reset(yyjson_val *v) {
  if (!v || yyjson_is_null(v)) return 0;
  if (yyjson_is_num(v)) {
    double d = yyjson_get_num(v);
    return d > 0 ? (int64_t)d : 0;
  }
  if (yyjson_is_str(v)) return pur_parse_iso8601(yyjson_get_str(v));
  return 0;
}

static int parse_window(yyjson_val *item, pur_window *out) {
  yyjson_val *label, *used, *rem, *detail, *reset;
  memset(out, 0, sizeof *out);
  if (!yyjson_is_obj(item)) return -1;
  label = yyjson_obj_get(item, "label");
  if (!yyjson_is_str(label) || yyjson_get_len(label) == 0) return -1;
  copy_str_trunc(label, out->label, sizeof out->label);

  used = yyjson_obj_get(item, "used_percent");
  rem = yyjson_obj_get(item, "remaining_percent");
  if (used && !yyjson_is_null(used)) {
    if (!yyjson_is_num(used)) return -1;
    out->has_percent = 1;
    out->used = pur_clamp_percent(yyjson_get_num(used));
  } else if (rem && !yyjson_is_null(rem)) {
    if (!yyjson_is_num(rem)) return -1;
    out->has_percent = 1;
    out->used = 100.0 - pur_clamp_percent(yyjson_get_num(rem));
  }

  detail = yyjson_obj_get(item, "detail");
  if (detail && !yyjson_is_null(detail)) {
    if (!yyjson_is_str(detail)) return -1;
    copy_str_trunc(detail, out->detail, sizeof out->detail);
  }

  reset = yyjson_obj_get(item, "resets_at");
  if (reset && !yyjson_is_null(reset)) {
    if (!yyjson_is_num(reset) && !yyjson_is_str(reset)) return -1;
    out->resets_at = parse_reset(reset);
  }
  return 0;
}

void pur_parse_provider_output(const char *body, size_t len, pur_provider_result *out) {
  yyjson_doc *doc;
  yyjson_val *root, *ver, *st, *name, *msg, *rem, *wins;
  const char *status_str;
  memset(out, 0, sizeof *out);
  out->status = PUR_UNEXPECTED;
  if (!body || len == 0) return;

  doc = yyjson_read(body, len, 0);
  if (!doc) return;
  root = yyjson_doc_get_root(doc);
  if (!yyjson_is_obj(root)) {
    yyjson_doc_free(doc);
    return;
  }

  ver = yyjson_obj_get(root, "version");
  if (!yyjson_is_int(ver) || yyjson_get_sint(ver) != 1) {
    yyjson_doc_free(doc);
    return;
  }

  name = yyjson_obj_get(root, "name");
  if (yyjson_is_str(name) && yyjson_get_len(name) > 0) {
    copy_str_trunc(name, out->name, sizeof out->name);
    copy_str_trunc(name, out->usage.name, sizeof out->usage.name);
  }

  st = yyjson_obj_get(root, "status");
  if (!yyjson_is_str(st)) {
    yyjson_doc_free(doc);
    return;
  }
  status_str = yyjson_get_str(st);

  if (strcmp(status_str, "error") == 0) {
    out->status = PUR_ERROR;
    msg = yyjson_obj_get(root, "message");
    if (yyjson_is_str(msg) && yyjson_get_len(msg) > 0)
      copy_str_trunc(msg, out->message, sizeof out->message);
    else
      snprintf(out->message, sizeof out->message, "Unavailable");
    yyjson_doc_free(doc);
    return;
  }

  if (strcmp(status_str, "ok") != 0) {
    yyjson_doc_free(doc);
    return;
  }

  wins = yyjson_obj_get(root, "windows");
  if (wins && !yyjson_is_null(wins)) {
    size_t idx, max;
    yyjson_val *item;
    if (!yyjson_is_arr(wins)) {
      yyjson_doc_free(doc);
      return;
    }
    yyjson_arr_foreach(wins, idx, max, item) {
      if (out->usage.nwindows >= PUR_MAX_WINDOWS) break;
      if (parse_window(item, &out->usage.windows[out->usage.nwindows]) != 0) {
        yyjson_doc_free(doc);
        memset(&out->usage, 0, sizeof out->usage);
        return;
      }
      out->usage.nwindows++;
    }
  }

  rem = yyjson_obj_get(root, "remaining_percent");
  if (rem && !yyjson_is_null(rem)) {
    if (!yyjson_is_num(rem)) {
      yyjson_doc_free(doc);
      memset(&out->usage, 0, sizeof out->usage);
      return;
    }
    out->usage.has_remaining = 1;
    out->usage.remaining = pur_clamp_percent(yyjson_get_num(rem));
  } else {
    int i;
    double tightest = 100.0;
    int found = 0;
    for (i = 0; i < out->usage.nwindows; i++) {
      if (out->usage.windows[i].has_percent) {
        double r = 100.0 - out->usage.windows[i].used;
        if (!found || r < tightest) tightest = r;
        found = 1;
      }
    }
    if (found) {
      out->usage.has_remaining = 1;
      out->usage.remaining = pur_clamp_percent(tightest);
    }
  }

  out->status = PUR_OK;
  yyjson_doc_free(doc);
}
