#include <stdlib.h>

#include "check.h"
#include "purser.h"

static uint8_t px[PUR_MAX_ICON_WIDTH * PUR_ICON_HEIGHT];

static int at(int w, int x, int y) { return px[y * w + x]; }

#define CHECK_PX(w, x, y, want) CHECK_NEAR(at((w), (x), (y)), (want), 8)

void run_icon_tests(void) {
  uint8_t other[36 * 36];
  int w = 0, h = 0;

  /* Single horizontal capsule */
  pur_icon_capsule_alpha(50, 0, px);
  CHECK_PX(36, 7, 18, 255);
  CHECK_PX(36, 17, 16, 255);
  CHECK_PX(36, 10, 17, 255);
  CHECK_PX(36, 19, 16, 51);
  CHECK_PX(36, 28, 14, 51);
  CHECK_PX(36, 20, 23, 51);
  CHECK_PX(36, 18, 10, 224);
  CHECK_PX(36, 1, 18, 0);
  CHECK_PX(36, 34, 16, 0);
  CHECK_PX(36, 9, 8, 0);
  CHECK_PX(36, 3, 10, 0);
  CHECK_PX(36, 32, 25, 0);
  {
    int x, y, mirrored = 1;
    for (y = 0; y < 18; y++)
      for (x = 0; x < 36; x++)
        if (at(36, x, y) != at(36, x, 35 - y)) mirrored = 0;
    CHECK(mirrored);
  }

  pur_icon_capsule_alpha(100, 1, px);
  CHECK_PX(36, 7, 18, 143);

  pur_icon_capsule_alpha(-1, 0, px);
  CHECK_PX(36, 7, 18, 31);
  CHECK_PX(36, 18, 10, 132);

  pur_icon_capsule_alpha(0, 0, px);
  CHECK_PX(36, 7, 18, 51);

  pur_icon_capsule_alpha(150, 0, px);
  pur_icon_capsule_alpha(100, 0, other);
  CHECK(memcmp(px, other, sizeof other) == 0);

  /* Adaptive bars: 0 and 1 use the 36x36 capsule */
  {
    pur_bar one[1] = {{50, 0}};
    pur_icon_bars_alpha(NULL, 0, &w, &h, px);
    CHECK_INT(w, 36);
    CHECK_INT(h, 36);
    pur_icon_capsule_alpha(-1, 1, other);
    CHECK(memcmp(px, other, sizeof other) == 0);

    pur_icon_bars_alpha(one, 1, &w, &h, px);
    CHECK_INT(w, 36);
    CHECK_INT(h, 36);
    pur_icon_capsule_alpha(50, 0, other);
    CHECK(memcmp(px, other, sizeof other) == 0);
  }

  /* Multi-bar vertical layout: 3 bars = 4 + 3*10 + 2*4 + 4 = 46x36 */
  {
    pur_bar three[3] = {{100, 0}, {50, 0}, {50, 1}};
    pur_icon_bars_alpha(three, 3, &w, &h, px);
    CHECK_INT(w, 46);
    CHECK_INT(h, 36);
    /* Bar 0 (x 4..14): 100% fresh -> solid top and bottom */
    CHECK_PX(w, 9, 10, 255);
    CHECK_PX(w, 9, 26, 255);
    /* Gap between bar 0 and bar 1 (x 14..18): transparent */
    CHECK_PX(w, 15, 18, 0);
    /* Bar 1 (x 18..28): 50% fresh -> filled at bottom (y=10), track at top (y=24) */
    CHECK_PX(w, 23, 10, 255);
    CHECK_PX(w, 23, 24, 51);
    /* Bar 2 (x 32..42): 50% stale -> dimmed fill at bottom (y=10), dimmed track at top (y=24) */
    CHECK_PX(w, 37, 10, 143);
    CHECK_PX(w, 37, 24, 31);
  }

  /* 4 bars: 4 + 4*10 + 3*4 + 4 = 60x36; 5 bars switches to 8 px width: 4 + 5*8 + 4*4 + 4 = 64x36 */
  pur_icon_bars_size(4, &w, &h);
  CHECK_INT(w, 60);
  CHECK_INT(h, 36);
  pur_icon_bars_size(5, &w, &h);
  CHECK_INT(w, 64);
  CHECK_INT(h, 36);
}
