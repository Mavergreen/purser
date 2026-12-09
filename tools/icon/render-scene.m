//
//  render-scene.m
//  Renders a three.js scene off screen with the system WebKit and saves the PNG
//  files the page hands back. Copy to tools/render-scene.m; build.sh compiles
//  and runs it when tools/icon-scene.html exists.
//
//      clang -fobjc-arc -framework Cocoa -framework WebKit tools/render-scene.m -o build/render-scene
//      build/render-scene tools/icon-scene.html Resources/AppIcon.iconset
//
//  What the page does (iconkit.js does it for you):
//      window.webkit.messageHandlers.save.postMessage({ name: "icon_512x512@2x.png", data: canvas.toDataURL("image/png") });
//      window.webkit.messageHandlers.done.postMessage("");
//  Anything posted to the "log" handler is printed, and so are JavaScript errors.
//
//  Needs a WebKit with WKWebView and WebGL on the machine that builds the icon.
//  The finished app contains only the PNG.
//

#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>

@interface Renderer : NSObject <WKScriptMessageHandler, WKNavigationDelegate>
@property (copy) NSString *folder;
@property NSInteger saved;
@end

@implementation Renderer

- (void)userContentController:(WKUserContentController *)controller didReceiveScriptMessage:(WKScriptMessage *)message {
    if ([[message name] isEqualToString:@"log"]) {
        printf("page: %s\n", [[[message body] description] UTF8String]);
    } else if ([[message name] isEqualToString:@"save"]) {
        NSDictionary *body = [message body];
        NSString *data = [body objectForKey:@"data"];
        NSRange comma = [data rangeOfString:@","];
        if (comma.location == NSNotFound) { printf("bad image data for %s\n", [[body objectForKey:@"name"] UTF8String]); return; }
        NSData *png = [[NSData alloc] initWithBase64EncodedString:[data substringFromIndex:comma.location + 1] options:0];
        NSString *path = [self.folder stringByAppendingPathComponent:[body objectForKey:@"name"]];
        if ([png writeToFile:path atomically:YES]) {
            self.saved++;
            NSBitmapImageRep *rep = [NSBitmapImageRep imageRepWithData:png];
            printf("wrote %s (%ld x %ld)\n", [path UTF8String], (long)[rep pixelsWide], (long)[rep pixelsHigh]);
        }
    } else if ([[message name] isEqualToString:@"done"]) {
        exit(self.saved > 0 ? 0 : 1);
    }
}

- (void)webView:(WKWebView *)webView didFailNavigation:(WKNavigation *)navigation withError:(NSError *)error {
    printf("load failed: %s\n", [[error localizedDescription] UTF8String]);
    exit(1);
}

- (void)webView:(WKWebView *)webView didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error {
    printf("load failed: %s\n", [[error localizedDescription] UTF8String]);
    exit(1);
}

@end

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        if (argc < 3) { fprintf(stderr, "usage: render-scene scene.html outputFolder\n"); return 2; }
        NSApplication *application = [NSApplication sharedApplication];
        [application setActivationPolicy:NSApplicationActivationPolicyAccessory];

        Renderer *renderer = [[Renderer alloc] init];
        renderer.folder = [[NSString stringWithUTF8String:argv[2]] stringByStandardizingPath];
        [[NSFileManager defaultManager] createDirectoryAtPath:renderer.folder withIntermediateDirectories:YES attributes:nil error:NULL];

        WKWebViewConfiguration *configuration = [[WKWebViewConfiguration alloc] init];
        for (NSString *name in @[ @"save", @"done", @"log" ]) {
            [[configuration userContentController] addScriptMessageHandler:renderer name:name];
        }
        NSString *report = @"window.onerror = function (m, s, l) { window.webkit.messageHandlers.log.postMessage('error: ' + m + ' (line ' + l + ')'); };";
        [[configuration userContentController] addUserScript:[[WKUserScript alloc] initWithSource:report
                                                                                    injectionTime:WKUserScriptInjectionTimeAtDocumentStart
                                                                                 forMainFrameOnly:YES]];

        // WebGL only draws in a view that is in a window; the window stays off screen.
        NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(-3000, -3000, 1024, 1024) styleMask:NSBorderlessWindowMask
                                                         backing:NSBackingStoreBuffered defer:NO];
        WKWebView *webView = [[WKWebView alloc] initWithFrame:NSMakeRect(0, 0, 1024, 1024) configuration:configuration];
        [webView setNavigationDelegate:renderer];
        [window setContentView:webView];
        [window orderBack:nil];

        NSURL *page = [NSURL fileURLWithPath:[[NSString stringWithUTF8String:argv[1]] stringByStandardizingPath]];
        [webView loadFileURL:page allowingReadAccessToURL:[page URLByDeletingLastPathComponent]];

        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 60 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
            printf("timed out: the page never finished (a JavaScript error, or it never called IK.renderIcon)\n");
            exit(1);
        });
        [application run];
    }
    return 0;
}
