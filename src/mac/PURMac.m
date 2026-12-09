#import "PURMac.h"

#import <Security/Security.h>

NSString *PURResetText(int64_t resetsAt, pur_reset_form form, NSTimeZone *tz, NSLocale *locale) {
  NSString *template;
  NSDateFormatter *f;
  switch (form) {
  case PUR_RESET_TODAY:
    template = @"jmm";
    break;
  case PUR_RESET_THIS_WEEK:
    template = @"EEEjmm";
    break;
  case PUR_RESET_LATER:
    template = @"MMMd";
    break;
  default:
    return nil;
  }
  f = [[NSDateFormatter alloc] init];
  [f setLocale:locale];
  [f setTimeZone:tz];
  [f setDateFormat:[NSDateFormatter dateFormatFromTemplate:template options:0 locale:locale]];
  return [f stringFromDate:[NSDate dateWithTimeIntervalSince1970:(NSTimeInterval)resetsAt]];
}

NSImage *PURIconImage(double remaining, BOOL stale) {
  uint8_t alpha[36 * 36];
  NSBitmapImageRep *rep;
  unsigned char *data;
  NSInteger row, x, rowBytes;
  NSImage *image;
  pur_icon_alpha(remaining, stale ? 1 : 0, alpha);
  rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
                                                pixelsWide:36
                                                pixelsHigh:36
                                             bitsPerSample:8
                                           samplesPerPixel:4
                                                  hasAlpha:YES
                                                  isPlanar:NO
                                            colorSpaceName:NSDeviceRGBColorSpace
                                               bytesPerRow:36 * 4
                                              bitsPerPixel:32];
  data = [rep bitmapData];
  rowBytes = [rep bytesPerRow];
  for (row = 0; row < 36; row++) {
    for (x = 0; x < 36; x++) {
      unsigned char *px = data + row * rowBytes + x * 4;
      px[0] = px[1] = px[2] = 0;
      px[3] = alpha[(35 - row) * 36 + x];
    }
  }
  [rep setSize:NSMakeSize(18, 18)];
  image = [[NSImage alloc] initWithSize:NSMakeSize(18, 18)];
  [image addRepresentation:rep];
  [image setTemplate:YES];
  return image;
}

static const char kClaudeService[] = "Claude Code-credentials";

PURKeychainItemState PURClaudeKeychainItemState(SecKeychainRef keychain) {
  SecKeychainRef kc = keychain;
  SecKeychainStatus status = 0;
  Boolean wasAllowed = true;
  OSStatus st;
  BOOL locked;
  if (!kc && SecKeychainCopyDefault(&kc) != errSecSuccess) kc = NULL;
  locked = kc && SecKeychainGetStatus(kc, &status) == errSecSuccess && !(status & kSecUnlockStateStatus);
  if (kc && kc != keychain) CFRelease(kc);
  if (locked) return PURKeychainLocked;
  SecKeychainGetUserInteractionAllowed(&wasAllowed);
  SecKeychainSetUserInteractionAllowed(false);
  st = SecKeychainFindGenericPassword(keychain, (UInt32)strlen(kClaudeService), kClaudeService, 0, NULL, NULL, NULL,
                                      NULL);
  SecKeychainSetUserInteractionAllowed(wasAllowed);
  if (st == errSecSuccess) return PURKeychainPresent;
  if (st == errSecInteractionNotAllowed || st == errSecAuthFailed) return PURKeychainLocked;
  return PURKeychainAbsent;
}

NSData *PURReadClaudeKeychainItem(void) {
  UInt32 len = 0;
  void *bytes = NULL;
  NSData *result;
  OSStatus st = SecKeychainFindGenericPassword(NULL, (UInt32)strlen(kClaudeService), kClaudeService, 0, NULL, &len, &bytes, NULL);
  if (st != errSecSuccess || !bytes) return nil;
  result = [NSData dataWithBytes:bytes length:len];
  SecKeychainItemFreeContent(NULL, bytes);
  return result;
}

pur_provider PURSelectedProvider(NSUserDefaults *d) {
  NSString *v = [d stringForKey:@"selectedProvider"];
  return [v isEqualToString:@"codex"] ? PUR_CODEX : PUR_CLAUDE;
}

void PURSetSelectedProvider(NSUserDefaults *d, pur_provider p) {
  [d setObject:(p == PUR_CODEX ? @"codex" : @"claude") forKey:@"selectedProvider"];
}
