//
//  icon-sheet.m
//  Makes the preview sheet for an app icon: the icon on a light and on a dark
//  background at 512, 128, 32 and 16 points, with the two smallest also magnified
//  four times. Look at the sheet after every render; it shows what the Dock, the
//  Finder and a list view will make of the icon, which a transparent PNG viewed
//  on its own does not. Copy to tools/icon-sheet.m; build.sh compiles and runs it.
//
//      clang -fobjc-arc -framework Cocoa tools/icon-sheet.m -o build/icon-sheet
//      build/icon-sheet Resources/AppIcon.iconset/icon_512x512@2x.png build/icon-sheet.png
//
//  Under the large picture, left to right: 128, 32 and 16 points at true size,
//  then 32 and 16 points magnified.
//
//  It also measures how the object sits in its frame and prints a warning when
//  that differs from the system's own icons, which nearly fill the frame and
//  rest almost on its bottom edge (about 4 percent clear below the object, 2 to
//  3 percent above). An icon with more space beneath it floats above its
//  neighbors in the Dock. Fix the scene until no warning is printed.
//

#import <Cocoa/Cocoa.h>

// The icon scaled to `pixels`, the way the system scales it when it shows the icon smaller.
static NSBitmapImageRep *Scaled(NSImage *icon, NSInteger pixels) {
    NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:pixels pixelsHigh:pixels
                                                                 bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
                                                                colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext *context = [NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
    [context setImageInterpolation:NSImageInterpolationHigh];
    [NSGraphicsContext setCurrentContext:context];
    [[NSColor clearColor] set];
    NSRectFillUsingOperation(NSMakeRect(0, 0, pixels, pixels), NSCompositeCopy);
    [icon drawInRect:NSMakeRect(0, 0, pixels, pixels) fromRect:NSZeroRect operation:NSCompositeSourceOver fraction:1];
    [NSGraphicsContext restoreGraphicsState];
    return rep;
}

// Prints the clear space around the solid part of the icon (the shadow does not count),
// and warns when the object sits high or small compared with the system's icons.
static void ReportFit(NSImage *icon) {
    NSInteger n = 512;
    NSBitmapImageRep *rep = Scaled(icon, n);
    unsigned char *data = [rep bitmapData];
    NSInteger rowBytes = [rep bytesPerRow], samples = [rep samplesPerPixel];
    NSInteger minX = n, maxX = -1, minY = n, maxY = -1;       // y counts from the top
    for (NSInteger y = 0; y < n; y++) {
        for (NSInteger x = 0; x < n; x++) {
            if (data[y * rowBytes + x * samples + 3] > 230) {
                if (x < minX) minX = x;
                if (x > maxX) maxX = x;
                if (y < minY) minY = y;
                if (y > maxY) maxY = y;
            }
        }
    }
    if (maxX < 0) { printf("warning: the icon has no solid pixels\n"); return; }
    double left = 100.0 * minX / n, right = 100.0 * (n - 1 - maxX) / n;
    double top = 100.0 * minY / n, bottom = 100.0 * (n - 1 - maxY) / n;
    printf("object in frame: %.0f%% clear below, %.0f%% above, %.0f%% left, %.0f%% right\n", bottom, top, left, right);
    if (bottom > 8.5) {
        printf("warning: the object sits high (%.0f%% clear below it; system icons leave about 4%%). It will float above its neighbors in the Dock.\n", bottom);
    }
    if (top > 6.0 && left > 6.0 && right > 6.0) {
        printf("warning: the object is small in its frame; system icons leave 2 to 3%% at the top or reach the sides.\n");
    }
    if (bottom < 1.5 || top < 1.0 || left < 1.0 || right < 1.0) {
        printf("warning: the object touches the edge of the frame and may be cut off.\n");
    }
    // Nothing may still be visible on the outermost row or column: a shadow has to fade out before the edge.
    NSInteger atEdge = 0;
    for (NSInteger t = 0; t < n; t++) {
        NSInteger edge[4] = { data[t * samples + 3], data[(n - 1) * rowBytes + t * samples + 3],
                              data[t * rowBytes + 3], data[t * rowBytes + (n - 1) * samples + 3] };
        for (NSInteger k = 0; k < 4; k++) if (edge[k] > atEdge) atEdge = edge[k];
    }
    if (atEdge > 10) {
        printf("warning: the shadow (or the object) is cut off at the frame edge instead of ending before it.\n");
    }
}

static void Draw(NSBitmapImageRep *rep, NSRect rect) {
    [rep drawInRect:rect fromRect:NSZeroRect operation:NSCompositeSourceOver fraction:1 respectFlipped:NO hints:nil];
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        if (argc < 3) { fprintf(stderr, "usage: icon-sheet icon.png sheet.png\n"); return 2; }
        NSImage *icon = [[NSImage alloc] initWithContentsOfFile:[NSString stringWithUTF8String:argv[1]]];
        if (!icon) { fprintf(stderr, "icon-sheet: cannot read %s\n", argv[1]); return 1; }

        NSInteger half = 560, height = 760;
        NSBitmapImageRep *sheet = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:half * 2 pixelsHigh:height
                                                                       bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
                                                                      colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
        NSGraphicsContext *context = [NSGraphicsContext graphicsContextWithBitmapImageRep:sheet];
        [NSGraphicsContext setCurrentContext:context];
        NSArray *backgrounds = @[ [NSColor colorWithCalibratedWhite:0.86 alpha:1], [NSColor colorWithCalibratedWhite:0.15 alpha:1] ];
        for (NSInteger side = 0; side < 2; side++) {
            CGFloat x = side * half;
            [(NSColor *)[backgrounds objectAtIndex:side] set];
            NSRectFill(NSMakeRect(x, 0, half, height));
            [context setImageInterpolation:NSImageInterpolationNone];
            Draw(Scaled(icon, 512), NSMakeRect(x + 24, height - 24 - 512, 512, 512));
            Draw(Scaled(icon, 128), NSMakeRect(x + 24, 48, 128, 128));
            Draw(Scaled(icon, 32), NSMakeRect(x + 176, 48, 32, 32));
            Draw(Scaled(icon, 16), NSMakeRect(x + 224, 48, 16, 16));
            Draw(Scaled(icon, 32), NSMakeRect(x + 272, 48, 128, 128));
            Draw(Scaled(icon, 16), NSMakeRect(x + 424, 48, 64, 64));
        }
        NSString *path = [NSString stringWithUTF8String:argv[2]];
        if (![[sheet representationUsingType:NSPNGFileType properties:@{}] writeToFile:path atomically:YES]) {
            fprintf(stderr, "icon-sheet: cannot write %s\n", argv[2]);
            return 1;
        }
        printf("wrote %s\n", argv[2]);
        ReportFit(icon);
    }
    return 0;
}
