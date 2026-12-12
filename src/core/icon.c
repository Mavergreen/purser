#include <math.h>
#include <string.h>

#include "purser.h"

#define H PUR_ICON_HEIGHT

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

static void over(double *buf, int w, int x, int y, double a) {
  if (x < 0 || y < 0 || x >= w || y >= H || a <= 0) return;
  buf[y * w + x] = a + buf[y * w + x] * (1 - a);
}

enum { TRACK, STROKE, FILL_HORIZ, FILL_VERT };

static double coverage(int kind, const rrect *outer, const rrect *inner, double limit, int px, int py) {
  int i, j, hits = 0;
  for (i = 0; i < 4; i++) {
    for (j = 0; j < 4; j++) {
      double sx = px + (i + 0.5) / 4, sy = py + (j + 0.5) / 4;
      int in = in_rrect(outer, sx, sy);
      if (kind == STROKE) in = in && !in_rrect(inner, sx, sy);
      if (kind == FILL_HORIZ) in = in && sx < limit;
      if (kind == FILL_VERT) in = in && sy < limit;
      hits += in;
    }
  }
  return hits / 16.0;
}

static void layer(double *buf, int w, int kind, const rrect *outer, const rrect *inner, double limit, double a) {
  int x0 = (int)floor(outer->x), y0 = (int)floor(outer->y);
  int x1 = (int)ceil(outer->x + outer->w), y1 = (int)ceil(outer->y + outer->h);
  int x, y;
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > w) x1 = w;
  if (y1 > H) y1 = H;
  for (y = y0; y < y1; y++)
    for (x = x0; x < x1; x++) over(buf, w, x, y, a * coverage(kind, outer, inner, limit, x, y));
}

void pur_icon_capsule_alpha(double remaining, int stale, uint8_t out[36 * 36]) {
  double buf[36 * 36];
  int no_data = remaining < 0, i;
  double track_a = (stale || no_data) ? 0.12 : 0.20;
  double stroke_a = (stale || no_data) ? 0.45 : 0.85;
  double fill_a = (stale || no_data) ? 0.5 : 1.0;
  rrect track = {3, 10, 30, 16, 8};
  rrect inner = {5, 12, 26, 12, 6};
  memset(buf, 0, sizeof buf);
  layer(buf, 36, TRACK, &track, NULL, 0, track_a);
  layer(buf, 36, STROKE, &track, &inner, 0, stroke_a);
  if (!no_data) {
    double width = floor(30 * pur_clamp_percent(remaining) / 100 + 0.5);
    if (width > 0) layer(buf, 36, FILL_HORIZ, &track, NULL, 3 + width, fill_a);
  }
  for (i = 0; i < 36 * 36; i++) out[i] = (uint8_t)floor(buf[i] * 255 + 0.5);
}

static int bar_width_for(int count) { return count <= 4 ? 10 : 8; }

void pur_icon_bars_size(int count, int *out_w, int *out_h) {
  int bw, gap = 4, margin = 4;
  if (count <= 1) {
    if (out_w) *out_w = 36;
    if (out_h) *out_h = H;
    return;
  }
  if (count > PUR_MAX_BARS) count = PUR_MAX_BARS;
  bw = bar_width_for(count);
  if (out_w) *out_w = margin * 2 + count * bw + (count - 1) * gap;
  if (out_h) *out_h = H;
}

void pur_icon_bars_alpha(const pur_bar *bars, int count, int *out_w, int *out_h, uint8_t *out) {
  double buf[PUR_MAX_ICON_WIDTH * H];
  int w, h, i, bw, gap = 4, margin = 4;
  double y0 = 4, bh = 28, r;

  if (count <= 0) {
    pur_icon_bars_size(0, out_w, out_h);
    pur_icon_capsule_alpha(-1, 1, out);
    return;
  }
  if (count == 1) {
    pur_icon_bars_size(1, out_w, out_h);
    pur_icon_capsule_alpha(bars[0].remaining, bars[0].stale, out);
    return;
  }
  if (count > PUR_MAX_BARS) count = PUR_MAX_BARS;
  pur_icon_bars_size(count, &w, &h);
  if (out_w) *out_w = w;
  if (out_h) *out_h = h;

  bw = bar_width_for(count);
  r = count <= 4 ? 4 : 3;
  memset(buf, 0, (size_t)(w * h) * sizeof(double));

  for (i = 0; i < count; i++) {
    int no_data = bars[i].remaining < 0;
    int dim = bars[i].stale || no_data;
    double track_a = dim ? 0.12 : 0.20;
    double stroke_a = dim ? 0.45 : 0.85;
    double fill_a = dim ? 0.5 : 1.0;
    double x0 = margin + i * (bw + gap);
    rrect track = {x0, y0, (double)bw, bh, r};
    rrect inner = {x0 + 2, y0 + 2, (double)(bw - 4), bh - 4, r > 2 ? r - 2 : 0};
    layer(buf, w, TRACK, &track, NULL, 0, track_a);
    layer(buf, w, STROKE, &track, &inner, 0, stroke_a);
    if (!no_data) {
      double fill_h = floor(bh * pur_clamp_percent(bars[i].remaining) / 100.0 + 0.5);
      if (fill_h > 0) layer(buf, w, FILL_VERT, &track, NULL, y0 + fill_h, fill_a);
    }
  }

  for (i = 0; i < w * h; i++) out[i] = (uint8_t)floor(buf[i] * 255 + 0.5);
}
