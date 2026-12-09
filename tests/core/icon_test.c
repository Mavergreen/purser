#include <stdlib.h>

#include "check.h"
#include "purser.h"

static uint8_t px[36 * 36];

static int at(int x, int y) { return px[y * 36 + x]; }

#define CHECK_PX(x, y, want) CHECK_NEAR(at(x, y), want, 8)

void run_icon_tests(void) {
  uint8_t other[36 * 36];

  pur_icon_alpha(50, 0, px);
  CHECK_PX(7, 22, 255);
  CHECK_PX(17, 20, 255);
  CHECK_PX(10, 21, 255);
  CHECK_PX(19, 20, 71);
  CHECK_PX(28, 18, 71);
  CHECK_PX(20, 27, 71);
  CHECK_PX(18, 14, 152);
  CHECK_PX(1, 22, 0);
  CHECK_PX(34, 20, 0);
  CHECK_PX(9, 12, 0);
  CHECK_PX(3, 14, 0);
  CHECK_PX(32, 29, 0);

  pur_icon_alpha(100, 1, px);
  CHECK_PX(7, 22, 161);

  pur_icon_alpha(-1, 0, px);
  CHECK_PX(7, 22, 46);
  CHECK_PX(28, 18, 46);

  pur_icon_alpha(0, 0, px);
  CHECK_PX(7, 22, 71);

  pur_icon_alpha(150, 0, px);
  pur_icon_alpha(100, 0, other);
  CHECK(memcmp(px, other, sizeof px) == 0);
}
