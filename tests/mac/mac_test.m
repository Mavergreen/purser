#import <Cocoa/Cocoa.h>
#include <stdlib.h>

#include "check.h"
#import "PURMac.h"

int check_failures;
const char *check_fixtures_dir = "";

char *fixture(const char *rel, size_t *len) {
  (void)rel;
  *len = 0;
  return NULL;
}

static const int64_t now = 1796742000;
static const int64_t today_1540 = 1796762400;
static const int64_t sat_0900 = 1797084000;
static const int64_t dec20_0900 = 1797775200;

static void reset_text_tests(void) {
  NSTimeZone *tz = [NSTimeZone timeZoneWithName:@"America/New_York"];
  NSLocale *us = [[NSLocale alloc] initWithLocaleIdentifier:@"en_US"];
  NSLocale *gb = [[NSLocale alloc] initWithLocaleIdentifier:@"en_GB"];
  CHECK_STR([PURResetText(today_1540, PUR_RESET_TODAY, tz, us) UTF8String], "3:40 PM");
  CHECK_STR([PURResetText(sat_0900, PUR_RESET_THIS_WEEK, tz, us) UTF8String], "Sat 9:00 AM");
  CHECK_STR([PURResetText(dec20_0900, PUR_RESET_LATER, tz, us) UTF8String], "Dec 20");
  CHECK_STR([PURResetText(today_1540, PUR_RESET_TODAY, tz, gb) UTF8String], "15:40");
  CHECK(PURResetText(now, PUR_RESET_PAST, tz, us) == nil);
  CHECK(PURResetText(0, PUR_RESET_NONE, tz, us) == nil);
}

static void icon_tests(void) {
  NSImage *img = PURCapsuleIconImage(50, NO);
  NSBitmapImageRep *rep;
  CHECK([img isTemplate]);
  CHECK_NEAR([img size].width, 18, 1e-9);
  CHECK_NEAR([img size].height, 18, 1e-9);
  CHECK_INT([[img representations] count], 1);
  rep = (NSBitmapImageRep *)[[img representations] objectAtIndex:0];
  CHECK([rep isKindOfClass:[NSBitmapImageRep class]]);
  CHECK_INT([rep pixelsWide], 36);
  CHECK_INT([rep pixelsHigh], 36);
  CHECK_NEAR([[rep colorAtX:7 y:35 - 18] alphaComponent], 1.0, 0.03);
  CHECK_NEAR([[rep colorAtX:28 y:35 - 14] alphaComponent], 0.20, 0.03);
  CHECK_NEAR([[rep colorAtX:3 y:35 - 10] alphaComponent], 0.0, 0.03);

  {
    pur_bar three[3] = {{100, 0}, {50, 0}, {50, 1}};
    NSImage *multi = PURBarsIconImage(three, 3);
    NSBitmapImageRep *mrep = (NSBitmapImageRep *)[[multi representations] objectAtIndex:0];
    CHECK([multi isTemplate]);
    CHECK_NEAR([multi size].width, 23, 1e-9);
    CHECK_NEAR([multi size].height, 18, 1e-9);
    CHECK_INT([mrep pixelsWide], 46);
    CHECK_INT([mrep pixelsHigh], 36);
    CHECK_NEAR([[mrep colorAtX:23 y:35 - 10] alphaComponent], 1.0, 0.03);
    CHECK_NEAR([[mrep colorAtX:23 y:35 - 24] alphaComponent], 0.20, 0.03);
  }
}

static void defaults_tests(void) {
  NSString *suite = @"dev.mavergreen.purser.test";
  NSUserDefaults *d = [[NSUserDefaults alloc] initWithSuiteName:suite];
  [d removePersistentDomainForName:suite];
  CHECK(!PURProviderDisabled(d, @"claude"));
  PURSetProviderDisabled(d, @"codex", YES);
  CHECK(!PURProviderDisabled(d, @"claude"));
  CHECK(PURProviderDisabled(d, @"codex"));
  PURSetProviderDisabled(d, @"codex", NO);
  CHECK(!PURProviderDisabled(d, @"codex"));
  [d removePersistentDomainForName:suite];
}

static void dirs_tests(void) {
  NSArray *def = PURProviderDirectories(@"/Users/test", nil);
  CHECK_INT([def count], 4);
  CHECK_STR([[def objectAtIndex:0] UTF8String], "/Users/test/Library/Application Support/Purser/providers");
  CHECK_STR([[def objectAtIndex:1] UTF8String], "/Users/test/.local/share/*/share/purser/providers");
  CHECK_STR([[def objectAtIndex:2] UTF8String], "/usr/local/mavergreen/share/purser/providers");
  CHECK_STR([[def objectAtIndex:3] UTF8String], "/usr/local/mavergreen/*/share/purser/providers");

  NSArray *ovr = PURProviderDirectories(@"/Users/test", @"/tmp/a::/tmp/b");
  CHECK_INT([ovr count], 2);
  CHECK_STR([[ovr objectAtIndex:0] UTF8String], "/tmp/a");
  CHECK_STR([[ovr objectAtIndex:1] UTF8String], "/tmp/b");
}

int main(void) {
  @autoreleasepool {
    reset_text_tests();
    icon_tests();
    defaults_tests();
    dirs_tests();
  }
  if (check_failures) {
    printf("mac tests: %d failures\n", check_failures);
    return 1;
  }
  printf("mac tests: ok\n");
  return 0;
}
