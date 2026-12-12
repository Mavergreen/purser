#import "PURStatusController.h"

#include <stdlib.h>

#import "PURMac.h"

#define PUR_PROVIDER_TIMEOUT_S 30

static int64_t now_s(void) { return (int64_t)[[NSDate date] timeIntervalSince1970]; }

@interface PURProviderSlot : NSObject {
 @public
  pur_state _state;
}
@property(nonatomic, copy) NSString *providerID;
@property(nonatomic, copy) NSString *path;
@property(nonatomic, copy) NSString *displayName;
@end

@implementation PURProviderSlot
- (instancetype)initWithID:(NSString *)providerID path:(NSString *)path {
  self = [super init];
  if (self) {
    char fallback[64];
    _providerID = [providerID copy];
    _path = [path copy];
    pur_title_case_id([providerID UTF8String], fallback, sizeof fallback);
    _displayName = [NSString stringWithUTF8String:fallback];
    pur_state_init(&_state);
  }
  return self;
}
@end

@implementation PURStatusController {
  NSUserDefaults *_defaults;
  NSStatusItem *_item;
  NSMenu *_menu;
  NSTimer *_timer;
  dispatch_queue_t _queue;
  NSMutableArray *_providers;
  BOOL _smokeReported;
}

- (instancetype)initWithDefaults:(NSUserDefaults *)defaults {
  self = [super init];
  if (self) {
    _defaults = defaults;
    _providers = [NSMutableArray array];
    _queue = dispatch_queue_create("dev.mavergreen.purser.fetch", DISPATCH_QUEUE_CONCURRENT);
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
  [self discoverProviders];
  [self redraw];
  _timer = [NSTimer timerWithTimeInterval:300 target:self selector:@selector(timerFired:) userInfo:nil repeats:YES];
  [[NSRunLoop mainRunLoop] addTimer:_timer forMode:NSRunLoopCommonModes];
  [[[NSWorkspace sharedWorkspace] notificationCenter] addObserver:self
                                                         selector:@selector(didWake:)
                                                             name:NSWorkspaceDidWakeNotification
                                                           object:nil];
  [self fetchAllEnabledInteractive:NO];
}

- (void)discoverProviders {
  NSDictionary *env = [[NSProcessInfo processInfo] environment];
  NSArray *dirs = PURProviderDirectories(NSHomeDirectory(), env[@"PURSER_PROVIDERS_DIR"]);
  const char *cdirs[16];
  int ndirs = 0;
  pur_discovered found[PUR_MAX_PROVIDERS];
  int nfound, i;
  NSMutableDictionary *byID = [NSMutableDictionary dictionary];
  NSMutableArray *updated = [NSMutableArray array];

  for (NSString *dir in dirs) {
    if (ndirs >= 16) break;
    cdirs[ndirs++] = [dir fileSystemRepresentation];
  }
  for (PURProviderSlot *slot in _providers) {
    byID[slot.providerID] = slot;
  }

  nfound = pur_discover_providers(cdirs, ndirs, found, PUR_MAX_PROVIDERS);
  for (i = 0; i < nfound; i++) {
    NSString *pid = [NSString stringWithUTF8String:found[i].id];
    NSString *path = [NSString stringWithUTF8String:found[i].path];
    PURProviderSlot *slot = byID[pid];
    if (slot) {
      slot.path = path;
      [updated addObject:slot];
    } else {
      [updated addObject:[[PURProviderSlot alloc] initWithID:pid path:path]];
    }
  }
  _providers = updated;
}

- (PURProviderSlot *)slotForID:(NSString *)providerID {
  for (PURProviderSlot *slot in _providers) {
    if ([slot.providerID isEqualToString:providerID]) return slot;
  }
  return nil;
}

- (BOOL)isSlotEnabled:(PURProviderSlot *)slot {
  return !PURProviderDisabled(_defaults, slot.providerID);
}

- (void)timerFired:(NSTimer *)timer {
  [self discoverProviders];
  [self redraw];
  [self fetchAllEnabledInteractive:NO];
}

- (void)didWake:(NSNotification *)note {
  [self discoverProviders];
  [self redraw];
  [self fetchAllEnabledInteractive:NO];
}

#pragma mark Drawing

- (void)redraw {
  int64_t now = now_s();
  pur_bar bars[PUR_MAX_BARS];
  pur_menu_provider mp[PUR_MAX_PROVIDERS];
  int nbars = 0, nmp = 0;
  char tip[512];

  for (PURProviderSlot *slot in _providers) {
    BOOL enabled = [self isSlotEnabled:slot];
    if (nmp < PUR_MAX_PROVIDERS) {
      mp[nmp].id = [slot.providerID UTF8String];
      mp[nmp].display_name = [slot.displayName UTF8String];
      mp[nmp].enabled = enabled ? 1 : 0;
      mp[nmp].state = &slot->_state;
      mp[nmp].reset_texts = NULL;
      nmp++;
    }
    if (enabled && nbars < PUR_MAX_BARS) {
      bars[nbars].remaining = pur_state_remaining(&slot->_state);
      bars[nbars].stale = pur_is_stale(&slot->_state, now);
      nbars++;
    }
  }

  [_item setImage:PURBarsIconImage(bars, nbars)];
  if (pur_tooltip_text(mp, nmp, now, tip, sizeof tip)) {
    [_item setToolTip:[NSString stringWithUTF8String:tip]];
  }
  if (!_smokeReported) {
    _smokeReported = YES;
    const char *smoke = getenv("PURSER_SMOKE");
    if (smoke && strcmp(smoke, "1") == 0) fprintf(stderr, "purser: status item ready\n");
  }
  if (_menu) [self rebuildMenu];
}

- (NSString *)resetTextFor:(const pur_window *)w now:(int64_t)now {
  if (!w->resets_at) return nil;
  return PURResetText(w->resets_at, pur_reset_form_for(w->resets_at, now), [NSTimeZone localTimeZone],
                      [NSLocale currentLocale]);
}

- (NSMenu *)buildServicesSubmenu {
  NSMenu *sub = [[NSMenu alloc] initWithTitle:@"Services"];
  [sub setAutoenablesItems:NO];
  for (PURProviderSlot *slot in _providers) {
    NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:slot.displayName
                                                  action:@selector(toggleService:)
                                           keyEquivalent:@""];
    [item setTarget:self];
    [item setRepresentedObject:slot.providerID];
    [item setState:[self isSlotEnabled:slot] ? NSOnState : NSOffState];
    [sub addItem:item];
  }
  return sub;
}

- (void)rebuildMenu {
  int64_t now = now_s();
  pur_menu_provider mp[PUR_MAX_PROVIDERS];
  const char *resetPtrs[PUR_MAX_PROVIDERS][PUR_MAX_WINDOWS];
  NSMutableArray *retainedStrings = [NSMutableArray array];
  pur_row rows[192];
  int nmp = 0, nrows, i;

  for (PURProviderSlot *slot in _providers) {
    int w;
    if (nmp >= PUR_MAX_PROVIDERS) break;
    mp[nmp].id = [slot.providerID UTF8String];
    mp[nmp].display_name = [slot.displayName UTF8String];
    mp[nmp].enabled = [self isSlotEnabled:slot] ? 1 : 0;
    mp[nmp].state = &slot->_state;
    for (w = 0; w < PUR_MAX_WINDOWS; w++) {
      resetPtrs[nmp][w] = NULL;
      if (slot->_state.has_last && w < slot->_state.last.nwindows) {
        NSString *rt = [self resetTextFor:&slot->_state.last.windows[w] now:now];
        if (rt) {
          [retainedStrings addObject:rt];
          resetPtrs[nmp][w] = [rt UTF8String];
        }
      }
    }
    mp[nmp].reset_texts = resetPtrs[nmp];
    nmp++;
  }

  nrows = pur_menu_rows(mp, nmp, now, rows, (int)(sizeof rows / sizeof rows[0]));
  [_menu removeAllItems];
  for (i = 0; i < nrows; i++) {
    pur_row *r = &rows[i];
    NSMenuItem *item;
    if (r->kind == PUR_ROW_SEPARATOR) {
      [_menu addItem:[NSMenuItem separatorItem]];
      continue;
    }
    item = [[NSMenuItem alloc] initWithTitle:[NSString stringWithUTF8String:r->title] action:NULL keyEquivalent:@""];
    [item setEnabled:r->enabled ? YES : NO];
    if (r->indented) [item setIndentationLevel:1];
    switch (r->kind) {
    case PUR_ROW_SERVICE_HEADER:
      if (r->provider_index >= 0 && r->provider_index < (int)[_providers count]) {
        PURProviderSlot *slot = _providers[(NSUInteger)r->provider_index];
        [item setAction:@selector(refreshService:)];
        [item setTarget:self];
        [item setRepresentedObject:slot.providerID];
        [item setImage:PURCapsuleIconImage(r->remaining, r->stale ? YES : NO)];
      }
      break;
    case PUR_ROW_SERVICES_MENU:
      [item setSubmenu:[self buildServicesSubmenu]];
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
  [self discoverProviders];
  [self rebuildMenu];
}

- (void)menuWillOpen:(NSMenu *)menu {
  int64_t now = now_s();
  [self discoverProviders];
  [self redraw];
  for (PURProviderSlot *slot in _providers) {
    if ([self isSlotEnabled:slot] && pur_should_fetch_on_menu_open(&slot->_state, now)) {
      [self fetchSlot:slot interactive:YES];
    }
  }
}

- (void)refreshService:(NSMenuItem *)sender {
  NSString *pid = [sender representedObject];
  PURProviderSlot *slot = [self slotForID:pid];
  if (slot) [self fetchSlot:slot interactive:YES];
}

- (void)toggleService:(NSMenuItem *)sender {
  NSString *pid = [sender representedObject];
  BOOL nowDisabled = !PURProviderDisabled(_defaults, pid);
  PURSetProviderDisabled(_defaults, pid, nowDisabled);
  [self redraw];
  if (!nowDisabled) {
    PURProviderSlot *slot = [self slotForID:pid];
    if (slot) [self fetchSlot:slot interactive:YES];
  }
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

- (void)fetchAllEnabledInteractive:(BOOL)interactive {
  for (PURProviderSlot *slot in _providers) {
    if ([self isSlotEnabled:slot]) [self fetchSlot:slot interactive:interactive];
  }
}

- (void)fetchSlot:(PURProviderSlot *)slot interactive:(BOOL)interactive {
  if (!pur_begin_fetch(&slot->_state, interactive ? 1 : 0, now_s())) return;
  NSString *providerID = [slot.providerID copy];
  NSString *path = [slot.path copy];
  dispatch_async(_queue, ^{
    pur_provider_result result;
    pur_run_provider([path fileSystemRepresentation], interactive ? 1 : 0, PURSER_VERSION, PUR_PROVIDER_TIMEOUT_S,
                     &result);
    dispatch_async(dispatch_get_main_queue(), ^{
      PURProviderSlot *current = [self slotForID:providerID];
      if (!current) return;
      if (result.name[0]) current.displayName = [NSString stringWithUTF8String:result.name];
      pur_finish_fetch(&current->_state, &result, now_s());
      [self redraw];
    });
  });
}

@end
