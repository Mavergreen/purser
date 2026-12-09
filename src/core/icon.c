#include <math.h>
#include <string.h>

#include "purser.h"

#define W 36

typedef struct {
  double x, y, w, h, r;
} rrect;

static int in_rrect(const rrect *s, double x, double y) {
  double r = s->r, cx, cy;
  if (x < s->x || x > s->x + s->w || y < s->y || y > s->y + s->h) return 0;
  if (r <= 0) return 1;
  cx = x < s->x + r ? s->x + r : (x > s->x + s->w - r ? s->x + s->w - r : x);
  cy = y < s->y + r ? s->y + r : (y > s->y + s->h - r ? s->y + s->h - r : y);
  return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r;
}

static void over(double *buf, int x, int y, double a) {
  if (x < 0 || y < 0 || x >= W || y >= W || a <= 0) return;
  buf[y * W + x] = a + buf[y * W + x] * (1 - a);
}

enum { TRACK, STROKE, FILL };

static double coverage(int kind, const rrect *outer, const rrect *inner, double fill_right, int px, int py) {
  int i, j, hits = 0;
  for (i = 0; i < 4; i++) {
    for (j = 0; j < 4; j++) {
      double sx = px + (i + 0.5) / 4, sy = py + (j + 0.5) / 4;
      int in = in_rrect(outer, sx, sy);
      if (kind == STROKE) in = in && !in_rrect(inner, sx, sy);
      if (kind == FILL) in = in && sx < fill_right;
      hits += in;
    }
  }
  return hits / 16.0;
}

static void layer(double *buf, int kind, const rrect *outer, const rrect *inner, double fill_right, double a) {
  int x, y;
  for (y = 0; y < W; y++)
    for (x = 0; x < W; x++) over(buf, x, y, a * coverage(kind, outer, inner, fill_right, x, y));
}

static void rect(double *buf, int x0, int y0, int w, int h, double a) {
  int x, y;
  for (y = y0; y < y0 + h; y++)
    for (x = x0; x < x0 + w; x++) over(buf, x, y, a);
}

static void clear(double *buf, int x0, int y0, int w, int h) {
  int x, y;
  for (y = y0; y < y0 + h; y++)
    for (x = x0; x < x0 + w; x++)
      if (x >= 0 && y >= 0 && x < W && y < W) buf[y * W + x] = 0;
}

void pur_icon_alpha(pur_provider p, double remaining, int stale, uint8_t out[36 * 36]) {
  double buf[W * W];
  int no_data = remaining < 0, i;
  double track_a = (stale || no_data) ? 0.18 : 0.28;
  double stroke_a = (stale || no_data) ? 0.28 : 0.44;
  double fill_a = (stale || no_data) ? 0.55 : 1.0;
  double r = p == PUR_CODEX ? 8 : 0;
  rrect track = {3, 14, 30, 16, r};
  rrect inner = {5, 16, 26, 12, r > 2 ? r - 2 : 0};
  memset(buf, 0, sizeof buf);
  layer(buf, TRACK, &track, NULL, 0, track_a);
  layer(buf, STROKE, &track, &inner, 0, stroke_a);
  if (!no_data) {
    double width = floor(30 * pur_clamp_percent(remaining) / 100 + 0.5);
    if (width > 0) layer(buf, FILL, &track, NULL, 3 + width, fill_a);
  }
  if (p == PUR_CODEX) {
    clear(buf, 9, 20, 4, 4);
    clear(buf, 23, 20, 4, 4);
    rect(buf, 9, 26, 18, 4, fill_a);
  } else {
    rect(buf, 0, 17, 3, 10, fill_a);
    rect(buf, 33, 17, 3, 10, fill_a);
    for (i = 0; i < 4; i++) rect(buf, 8 + 6 * i, 11, 2, 3, fill_a);
    clear(buf, 11, 23, 2, 5);
    clear(buf, 23, 23, 2, 5);
  }
  for (i = 0; i < W * W; i++) out[i] = (uint8_t)floor(buf[i] * 255 + 0.5);
}
