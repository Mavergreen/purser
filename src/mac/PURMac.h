#import <Cocoa/Cocoa.h>

#include "purser.h"

NSString *PURResetText(int64_t resetsAt, pur_reset_form form, NSTimeZone *tz, NSLocale *locale);
NSImage *PURCapsuleIconImage(double remaining, BOOL stale);
NSImage *PURBarsIconImage(const pur_bar *bars, int count);
BOOL PURProviderDisabled(NSUserDefaults *d, NSString *providerID);
void PURSetProviderDisabled(NSUserDefaults *d, NSString *providerID, BOOL disabled);
NSArray *PURProviderDirectories(NSString *home, NSString *envOverride);
