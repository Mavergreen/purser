#import <Cocoa/Cocoa.h>
#import <Security/Security.h>

#include "purser.h"

NSString *PURResetText(int64_t resetsAt, pur_reset_form form, NSTimeZone *tz, NSLocale *locale);
NSImage *PURIconImage(double remaining, BOOL stale);
typedef enum { PURKeychainAbsent, PURKeychainPresent, PURKeychainLocked } PURKeychainItemState;
/* Whether Claude Code's Keychain item exists, without ever showing a dialog. keychain is NULL for the user's
   search list. */
PURKeychainItemState PURClaudeKeychainItemState(SecKeychainRef keychain);
NSData *PURReadClaudeKeychainItem(void);
pur_provider PURSelectedProvider(NSUserDefaults *d);
void PURSetSelectedProvider(NSUserDefaults *d, pur_provider p);
