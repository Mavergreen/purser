#import <Cocoa/Cocoa.h>

@interface PURStatusController : NSObject <NSMenuDelegate>
- (instancetype)initWithDefaults:(NSUserDefaults *)defaults;
- (void)start;
@end
