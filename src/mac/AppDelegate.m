#import "AppDelegate.h"

#import "PURStatusController.h"

@implementation AppDelegate {
  PURStatusController *_controller;
}

- (void)applicationDidFinishLaunching:(NSNotification *)note {
  _controller = [[PURStatusController alloc] initWithDefaults:[NSUserDefaults standardUserDefaults]];
  [_controller start];
}

@end
