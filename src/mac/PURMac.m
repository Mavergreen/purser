#import "PURMac.h"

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

static NSImage *imageFromAlpha(const uint8_t *alpha, int w, int h) {
  NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
                                                                  pixelsWide:w
                                                                  pixelsHigh:h
                                                               bitsPerSample:8
                                                             samplesPerPixel:4
                                                                    hasAlpha:YES
                                                                    isPlanar:NO
                                                              colorSpaceName:NSDeviceRGBColorSpace
                                                                 bytesPerRow:w * 4
                                                                bitsPerPixel:32];
  unsigned char *data = [rep bitmapData];
  NSInteger rowBytes = [rep bytesPerRow];
  NSInteger row, x;
  NSSize ptSize = NSMakeSize(w / 2.0, h / 2.0);
  NSImage *image;
  for (row = 0; row < h; row++) {
    for (x = 0; x < w; x++) {
      unsigned char *px = data + row * rowBytes + x * 4;
      px[0] = px[1] = px[2] = 0;
      px[3] = alpha[(h - 1 - row) * w + x];
    }
  }
  [rep setSize:ptSize];
  image = [[NSImage alloc] initWithSize:ptSize];
  [image addRepresentation:rep];
  [image setTemplate:YES];
  return image;
}

NSImage *PURCapsuleIconImage(double remaining, BOOL stale) {
  uint8_t alpha[36 * 36];
  pur_icon_capsule_alpha(remaining, stale ? 1 : 0, alpha);
  return imageFromAlpha(alpha, 36, 36);
}

NSImage *PURBarsIconImage(const pur_bar *bars, int count) {
  uint8_t alpha[PUR_MAX_ICON_WIDTH * PUR_ICON_HEIGHT];
  int w = 36, h = PUR_ICON_HEIGHT;
  pur_icon_bars_alpha(bars, count, &w, &h, alpha);
  return imageFromAlpha(alpha, w, h);
}

static NSString *const kDisabledProvidersKey = @"disabledProviders";

BOOL PURProviderDisabled(NSUserDefaults *d, NSString *providerID) {
  NSArray *list;
  if (!providerID || [providerID length] == 0) return NO;
  list = [d stringArrayForKey:kDisabledProvidersKey];
  return list ? [list containsObject:providerID] : NO;
}

void PURSetProviderDisabled(NSUserDefaults *d, NSString *providerID, BOOL disabled) {
  NSArray *existing;
  NSMutableArray *updated;
  if (!providerID || [providerID length] == 0) return;
  existing = [d stringArrayForKey:kDisabledProvidersKey];
  updated = existing ? [existing mutableCopy] : [NSMutableArray array];
  [updated removeObject:providerID];
  if (disabled) [updated addObject:providerID];
  [updated sortUsingSelector:@selector(compare:)];
  [d setObject:updated forKey:kDisabledProvidersKey];
}

NSArray *PURProviderDirectories(NSString *home, NSString *envOverride) {
  if (envOverride && [envOverride length] > 0) {
    NSArray *parts = [envOverride componentsSeparatedByString:@":"];
    NSMutableArray *dirs = [NSMutableArray array];
    for (NSString *part in parts) {
      if ([part length] > 0) [dirs addObject:part];
    }
    return dirs;
  }
  return @[
    [home stringByAppendingPathComponent:@"Library/Application Support/Purser/providers"],
    [home stringByAppendingPathComponent:@".local/share/*/share/purser/providers"],
    @"/usr/local/mavergreen/share/purser/providers",
    @"/usr/local/mavergreen/*/share/purser/providers"
  ];
}
