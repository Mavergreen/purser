#include <stdlib.h>

#include "check.h"
#include "purser.h"

static uint8_t px[36 * 36];

static int at(int x, int y) { return px[y * 36 + x]; }

#define CHECK_PX(x, y, want) CHECK_NEAR(at(x, y), want, 8)

void run_icon_tests(void) {
  uint8_t other[36 * 36];

  pur_icon_alpha(50, 0, px);
  CHECK_PX(7, 18, 255);
  CHECK_PX(17, 16, 255);
  CHECK_PX(10, 17, 255);
  CHECK_PX(19, 16, 51);
  CHECK_PX(28, 14, 51);
  CHECK_PX(20, 23, 51);
  CHECK_PX(18, 10, 224);
  CHECK_PX(1, 18, 0);
  CHECK_PX(34, 16, 0);
  CHECK_PX(9, 8, 0);
  CHECK_PX(3, 10, 0);
  CHECK_PX(32, 25, 0);
  {
    int x, y, mirrored = 1;
    for (y = 0; y < 18; y++)
      for (x = 0; x < 36; x++)
        if (at(x, y) != at(x, 35 - y)) mirrored = 0;
    CHECK(mirrored);
  }

  pur_icon_alpha(100, 1, px);
  CHECK_PX(7, 18, 143);

  pur_icon_alpha(-1, 0, px);
  CHECK_PX(7, 18, 31);
  CHECK_PX(18, 10, 132);

  pur_icon_alpha(0, 0, px);
  CHECK_PX(7, 18, 51);

  pur_icon_alpha(150, 0, px);
  pur_icon_alpha(100, 0, other);
  CHECK(memcmp(px, other, sizeof px) == 0);
}
