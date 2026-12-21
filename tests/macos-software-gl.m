// Test helper, never shipped: lets the finished app run on build machines without a GPU. GLFW only accepts hardware
// renderers; preloading this drops that one demand, so macOS falls back to its own software renderer.
#import <AppKit/AppKit.h>
#import <objc/runtime.h>
static id (*original)(id, SEL, const NSOpenGLPixelFormatAttribute*);
static id relaxed(id self, SEL cmd, const NSOpenGLPixelFormatAttribute* a) {
    NSOpenGLPixelFormatAttribute out[64]; int n = 0;
    while (*a && n < 60) {
        BOOL value = NO;  // is this attribute followed by a number?
        switch (*a) { case NSOpenGLPFAAuxBuffers: case NSOpenGLPFAColorSize: case NSOpenGLPFAAlphaSize: case NSOpenGLPFADepthSize: case NSOpenGLPFAStencilSize:
            case NSOpenGLPFAAccumSize: case NSOpenGLPFASampleBuffers: case NSOpenGLPFASamples: case NSOpenGLPFAOpenGLProfile: value = YES; }
        if (*a != NSOpenGLPFAAccelerated) { out[n++] = a[0]; if (value) out[n++] = a[1]; }
        a += value ? 2 : 1;
    }
    out[n] = 0; return original(self, cmd, out);
}
__attribute__((constructor)) static void install(void) {
    Method m = class_getInstanceMethod([NSOpenGLPixelFormat class], @selector(initWithAttributes:));
    original = (void*)method_setImplementation(m, (IMP)relaxed);
}
