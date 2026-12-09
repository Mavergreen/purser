#import <Cocoa/Cocoa.h>
#include <stdlib.h>
#include <unistd.h>
#import <Security/Security.h>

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
  NSImage *img = PURIconImage(50, NO);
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
}

static void defaults_tests(void) {
  NSString *suite = @"dev.mavergreen.purser.test";
  NSUserDefaults *d = [[NSUserDefaults alloc] initWithSuiteName:suite];
  [d removePersistentDomainForName:suite];
  CHECK_INT(PURSelectedProvider(d), PUR_CLAUDE);
  PURSetSelectedProvider(d, PUR_CODEX);
  CHECK_INT(PURSelectedProvider(d), PUR_CODEX);
  CHECK_STR([[d stringForKey:@"selectedProvider"] UTF8String], "codex");
  [d setObject:@"bogus" forKey:@"selectedProvider"];
  CHECK_INT(PURSelectedProvider(d), PUR_CLAUDE);
  [d removePersistentDomainForName:suite];
}

/* A locked keychain is reported as locked without a search, so a background check never asks to unlock it. */
static void keychain_tests(void) {
  static const char svc[] = "Claude Code-credentials", pw[] = "purser-test";
  NSString *path = [NSTemporaryDirectory()
      stringByAppendingPathComponent:[NSString stringWithFormat:@"purser-test-%d.keychain", (int)getpid()]];
  SecKeychainRef kc = NULL;
  CHECK(SecKeychainCreate([path fileSystemRepresentation], (UInt32)strlen(pw), pw, NO, NULL, &kc) == errSecSuccess);
  if (!kc) return;
  CHECK_INT(PURClaudeKeychainItemState(kc), PURKeychainAbsent);
  CHECK(SecKeychainAddGenericPassword(kc, (UInt32)strlen(svc), svc, 4, "test", 6, "secret", NULL) == errSecSuccess);
  CHECK_INT(PURClaudeKeychainItemState(kc), PURKeychainPresent);
  CHECK(SecKeychainLock(kc) == errSecSuccess);
  CHECK_INT(PURClaudeKeychainItemState(kc), PURKeychainLocked);
  SecKeychainDelete(kc);
  CFRelease(kc);
}

int main(void) {
  @autoreleasepool {
    reset_text_tests();
    icon_tests();
    defaults_tests();
    keychain_tests();
  }
  if (check_failures) {
    printf("mac tests: %d failures\n", check_failures);
    return 1;
  }
  printf("mac tests: ok\n");
  return 0;
}
