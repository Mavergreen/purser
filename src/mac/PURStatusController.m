#import "PURStatusController.h"

#include <stdlib.h>
#include <unistd.h>

#import "PURMac.h"

typedef struct {
  pur_status status;
  pur_usage usage;
  BOOL renewFailed;
} PURFetchResult;

static int is_executable(const char *path) { return access(path, X_OK) == 0; }

static int64_t now_s(void) { return (int64_t)[[NSDate date] timeIntervalSince1970]; }

@implementation PURStatusController {
  NSUserDefaults *_defaults;
  NSStatusItem *_item;
  NSMenu *_menu;
  NSTimer *_timer;
  NSURLSession *_session;
  dispatch_queue_t _queue;
  pur_state _states[2];
  BOOL _smokeReported;
}

- (instancetype)initWithDefaults:(NSUserDefaults *)defaults {
  self = [super init];
  if (self) {
    _defaults = defaults;
    pur_state_init(&_states[PUR_CLAUDE]);
    pur_state_init(&_states[PUR_CODEX]);
    _queue = dispatch_queue_create("dev.mavergreen.purser.fetch", DISPATCH_QUEUE_SERIAL);
    NSURLSessionConfiguration *config = [NSURLSessionConfiguration ephemeralSessionConfiguration];
    [config setTimeoutIntervalForRequest:30];
    [config setTimeoutIntervalForResource:45];
    [config setRequestCachePolicy:NSURLRequestReloadIgnoringLocalCacheData];
    _session = [NSURLSession sessionWithConfiguration:config];
  }
  return self;
}

- (void)start {
  _menu = [[NSMenu alloc] initWithTitle:@"Purser"];
  [_menu setAutoenablesItems:NO];
  [_menu setDelegate:self];
  _item = [[NSStatusBar systemStatusBar] statusItemWithLength:NSVariableStatusItemLength];
  [_item setHighlightMode:YES];
  [_item setMenu:_menu];
  [self redraw];
  _timer = [NSTimer timerWithTimeInterval:300 target:self selector:@selector(timerFired:) userInfo:nil repeats:YES];
  [[NSRunLoop mainRunLoop] addTimer:_timer forMode:NSRunLoopCommonModes];
  [[[NSWorkspace sharedWorkspace] notificationCenter] addObserver:self
                                                         selector:@selector(didWake:)
                                                             name:NSWorkspaceDidWakeNotification
                                                           object:nil];
  [self fetch:PURSelectedProvider(_defaults) allowKeychain:NO];
}

- (pur_provider)selected {
  return PURSelectedProvider(_defaults);
}

- (void)timerFired:(NSTimer *)timer {
  [self redraw];
  [self fetch:[self selected] allowKeychain:NO];
}

- (void)didWake:(NSNotification *)note {
  [self redraw];
  [self fetch:[self selected] allowKeychain:NO];
}

#pragma mark Drawing

- (void)redraw {
  pur_provider p = [self selected];
  pur_state *s = &_states[p];
  double remaining = (s->has_last && s->last.weekly.present) ? 100 - s->last.weekly.used : -1;
  [_item setImage:PURIconImage(remaining, pur_is_stale(s, now_s()) ? YES : NO)];
  if (!_smokeReported) {
    _smokeReported = YES;
    const char *smoke = getenv("PURSER_SMOKE");
    if (smoke && strcmp(smoke, "1") == 0) fprintf(stderr, "purser: status item ready\n");
  }
  if (_menu) [self rebuildMenu];
}

- (NSString *)resetTextFor:(const pur_window *)w now:(int64_t)now {
  if (!w->present) return nil;
  return PURResetText(w->resets_at, pur_reset_form_for(w->resets_at, now), [NSTimeZone localTimeZone],
                      [NSLocale currentLocale]);
}

- (void)rebuildMenu {
  pur_provider p = [self selected];
  pur_state *s = &_states[p];
  int64_t now = now_s();
  pur_row rows[16];
  NSString *weekly = [self resetTextFor:&s->last.weekly now:now];
  NSString *fiveHour = [self resetTextFor:&s->last.five_hour now:now];
  int n = pur_menu_rows(p, s, now, [weekly UTF8String], [fiveHour UTF8String], rows, 16);
  int i;
  [_menu removeAllItems];
  for (i = 0; i < n; i++) {
    pur_row *r = &rows[i];
    NSMenuItem *item;
    if (r->kind == PUR_ROW_SEPARATOR) {
      [_menu addItem:[NSMenuItem separatorItem]];
      continue;
    }
    item = [[NSMenuItem alloc] initWithTitle:[NSString stringWithUTF8String:r->title] action:NULL keyEquivalent:@""];
    [item setEnabled:r->enabled ? YES : NO];
    switch (r->kind) {
    case PUR_ROW_PROVIDER:
      [item setAction:@selector(chooseProvider:)];
      [item setTarget:self];
      [item setTag:r->provider];
      [item setState:r->checked ? NSOnState : NSOffState];
      break;
    case PUR_ROW_CHECK_FOR_UPDATES:
      [item setAction:@selector(checkForUpdates:)];
      [item setTarget:self];
      break;
    case PUR_ROW_QUIT:
      [item setAction:@selector(terminate:)];
      [item setTarget:NSApp];
      break;
    default:
      break;
    }
    [_menu addItem:item];
  }
}

#pragma mark Menu

- (void)menuNeedsUpdate:(NSMenu *)menu {
  [self rebuildMenu];
}

- (void)menuWillOpen:(NSMenu *)menu {
  pur_provider p = [self selected];
  if (pur_should_fetch_on_menu_open(&_states[p], now_s())) [self fetch:p allowKeychain:YES];
}

- (void)chooseProvider:(NSMenuItem *)sender {
  pur_provider p = [sender tag] == PUR_CODEX ? PUR_CODEX : PUR_CLAUDE;
  PURSetSelectedProvider(_defaults, p);
  [self redraw];
  [self fetch:p allowKeychain:YES];
}

- (void)checkForUpdates:(NSMenuItem *)sender {
  NSTask *task = [[NSTask alloc] init];
  [task setLaunchPath:@"/usr/bin/open"];
  [task setArguments:@[ @PURSER_UPDATER_APP_PATH, @"--args", @"--user" ]];
  @try {
    [task launch];
  } @catch (NSException *e) {
    NSLog(@"Purser: could not open the updater: %@", e);
  }
}

#pragma mark Fetching

- (void)fetch:(pur_provider)p allowKeychain:(BOOL)allowKeychain {
  pur_state *s = &_states[p];
  int64_t now = now_s();
  if (!pur_begin_fetch(s, now)) return;
  BOOL renewAllowed = pur_renewal_allowed(s, now) ? YES : NO;
  dispatch_async(_queue, ^{
    PURFetchResult result = [self runFetch:p allowKeychain:allowKeychain renewAllowed:renewAllowed];
    dispatch_async(dispatch_get_main_queue(), ^{
      pur_state *st = &self->_states[p];
      if (result.renewFailed) st->last_renew_failure = now_s();
      pur_finish_fetch(st, result.status, result.status == PUR_OK ? &result.usage : NULL, now_s());
      [self redraw];
    });
  });
}

- (pur_status)readCredentials:(pur_provider)p allowKeychain:(BOOL)allowKeychain into:(pur_credentials *)c {
  NSDictionary *env = [[NSProcessInfo processInfo] environment];
  const char *home = [NSHomeDirectory() fileSystemRepresentation];
  char path[1024];
  char *buf = NULL;
  size_t len = 0;
  pur_status st;
  memset(c, 0, sizeof *c);
  if (p == PUR_CODEX) {
    if (pur_codex_auth_path([env[@"CODEX_HOME"] fileSystemRepresentation], home, path, sizeof path) != 0)
      return PUR_UNEXPECTED;
    if (pur_read_file(path, &buf, &len) != 0) return pur_read_codex_credentials(NULL, 0, c);
    st = pur_read_codex_credentials(buf, len, c);
    free(buf);
    return st;
  }
  if (pur_claude_credentials_path([env[@"CLAUDE_CONFIG_DIR"] fileSystemRepresentation], home, path, sizeof path) != 0)
    return PUR_UNEXPECTED;
  if (pur_read_file(path, &buf, &len) == 0) {
    st = pur_read_claude_credentials(buf, len, now_s(), c);
    free(buf);
    return st;
  }
  PURKeychainItemState item = PURClaudeKeychainItemState(NULL);
  if (item == PURKeychainAbsent) return pur_read_claude_credentials(NULL, 0, now_s(), c);
  if (!allowKeychain) return PUR_KEYCHAIN;
  NSData *data = PURReadClaudeKeychainItem();
  if (!data) return PUR_KEYCHAIN;
  return pur_read_claude_credentials([data bytes], [data length], now_s(), c);
}

- (BOOL)renewClaude:(const pur_credentials *)before {
  NSDictionary *env = [[NSProcessInfo processInfo] environment];
  char claude[1024];
  const char *argv[5];
  NSString *cwd;
  if (pur_find_claude([env[@"PATH"] UTF8String], is_executable, claude, sizeof claude) != 0) return NO;
  cwd = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Caches/dev.mavergreen.purser"];
  [[NSFileManager defaultManager] createDirectoryAtPath:cwd withIntermediateDirectories:YES attributes:nil error:NULL];
  pur_renew_argv(claude, argv);
  pur_run_with_timeout((char *const *)argv, [cwd fileSystemRepresentation], PUR_RENEW_STDIN_LINE, 0.8, 8);
  return YES;
}

- (PURFetchResult)runFetch:(pur_provider)p allowKeychain:(BOOL)allowKeychain renewAllowed:(BOOL)renewAllowed {
  PURFetchResult result;
  pur_credentials creds;
  BOOL renewed = NO;
  memset(&result, 0, sizeof result);
  result.status = [self readCredentials:p allowKeychain:allowKeychain into:&creds];
  for (;;) {
    if (result.status == PUR_OK) result.status = [self request:p credentials:&creds usage:&result.usage];
    if (p != PUR_CLAUDE || result.status != PUR_NEEDS_REFRESH || renewed || !renewAllowed) break;
    renewed = YES;
    int64_t before = creds.expires_at;
    if (![self renewClaude:&creds]) {
      result.status = PUR_NO_CLAUDE;
      break;
    }
    pur_status reread = [self readCredentials:p allowKeychain:allowKeychain into:&creds];
    pur_renew_next next = pur_after_renewal(reread, before, creds.expires_at, &result.status);
    if (next == PUR_RENEW_FAILED) result.renewFailed = YES;
    if (next != PUR_RENEW_RETRY) break;
    result.status = reread;
  }
  memset(&creds, 0, sizeof creds);
  return result;
}

- (pur_status)request:(pur_provider)p credentials:(const pur_credentials *)c usage:(pur_usage *)usage {
  static pur_request req;
  __block NSData *body = nil;
  __block NSInteger status = 0;
  __block BOOL failed = NO;
  dispatch_semaphore_t done = dispatch_semaphore_create(0);
  NSMutableURLRequest *r;
  int i;
  pur_status st;
  pur_usage_request(p, c, PURSER_VERSION, &req);
  r = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:[NSString stringWithUTF8String:req.url]]
                              cachePolicy:NSURLRequestReloadIgnoringLocalCacheData
                          timeoutInterval:30];
  for (i = 0; i < req.nheaders; i++)
    [r setValue:[NSString stringWithUTF8String:req.value[i]] forHTTPHeaderField:[NSString stringWithUTF8String:req.name[i]]];
  memset(&req, 0, sizeof req);
  NSURLSessionDataTask *task = [_session dataTaskWithRequest:r
               completionHandler:^(NSData *data, NSURLResponse *response, NSError *error) {
                 if (error || ![response isKindOfClass:[NSHTTPURLResponse class]]) {
                   failed = YES;
                 } else {
                   status = [(NSHTTPURLResponse *)response statusCode];
                   body = data;
                 }
                 dispatch_semaphore_signal(done);
               }];
  [task resume];
  if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 60 * NSEC_PER_SEC)) != 0) {
    [task cancel];
    return pur_classify_response(p, 1, 0, NULL, 0);
  }
  st = pur_classify_response(p, failed ? 1 : 0, (int)status, [body bytes], [body length]);
  if (st != PUR_OK) return st;
  return p == PUR_CODEX ? pur_parse_codex_usage([body bytes], [body length], usage)
                        : pur_parse_claude_usage([body bytes], [body length], usage);
}

@end
