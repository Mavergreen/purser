#import <Cocoa/Cocoa.h>

#include "purser.h"

NSString *PURResetText(int64_t resetsAt, pur_reset_form form, NSTimeZone *tz, NSLocale *locale);
NSImage *PURIconImage(double remaining, BOOL stale);
BOOL PURClaudeKeychainItemExists(void);
NSData *PURReadClaudeKeychainItem(void);
pur_provider PURSelectedProvider(NSUserDefaults *d);
void PURSetSelectedProvider(NSUserDefaults *d, pur_provider p);
