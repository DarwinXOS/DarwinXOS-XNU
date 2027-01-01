/* DarwinX CoreFoundation: only the class behind @"..." strings so far. Our own code, not Apple's. */
#include <objc/runtime.h>
#include "cfstring.h"

extern void *malloc(unsigned long);
extern int strcmp(const char *, const char *);
extern Class objc_initializeClassPair(Class superclass, const char *name, Class cls, Class meta);

/* compiled programs point every constant string at this, and expect a class to be here */
void *__CFConstantStringClassReference[32];

/* the text as UTF-8. Made once for 16-bit strings and kept */
static const char *utf8(id self, SEL _cmd) {
    constant_string *s = (constant_string *)self;
    if (!(s->flags & 0x10)) return s->data;
    const unsigned short *u = s->data;
    char *out = malloc(s->length * 3 + 1), *p = out;
    if (!out) return "";
    for (long i = 0; i < s->length; i++) {
        unsigned c = u[i];
        if (c >= 0xd800 && c < 0xdc00 && i + 1 < s->length) c = 0x10000 + ((c - 0xd800) << 10) + (u[++i] - 0xdc00);
        if (c < 0x80) *p++ = c;
        else if (c < 0x800) *p++ = 0xc0 | c >> 6, *p++ = 0x80 | (c & 63);
        else if (c < 0x10000) *p++ = 0xe0 | c >> 12, *p++ = 0x80 | (c >> 6 & 63), *p++ = 0x80 | (c & 63);
        else *p++ = 0xf0 | c >> 18, *p++ = 0x80 | (c >> 12 & 63), *p++ = 0x80 | (c >> 6 & 63), *p++ = 0x80 | (c & 63);
    }
    *p = 0;
    return out;
}
static unsigned long length(id self, SEL _cmd) { return ((constant_string *)self)->length; }
static id itself(id self, SEL _cmd) { return self; }
static void nothing(id self, SEL _cmd) {}

__attribute__((constructor)) static void make_string_classes(void) {
    Class string = objc_allocateClassPair(objc_getClass("NSObject"), "NSString", 0);
    class_addMethod(string, sel_registerName("UTF8String"), (IMP)utf8, "*@:");
    class_addMethod(string, sel_registerName("length"), (IMP)length, "Q@:");
    class_addMethod(string, sel_registerName("description"), (IMP)itself, "@@:");
    class_addMethod(string, sel_registerName("copy"), (IMP)itself, "@@:");
    objc_registerClassPair(string);

    void **memory = __CFConstantStringClassReference;
    Class constant = objc_initializeClassPair(string, "__NSCFConstantString", (Class)memory, (Class)&memory[16]);
    class_addMethod(constant, sel_registerName("retain"), (IMP)itself, "@@:");
    class_addMethod(constant, sel_registerName("release"), (IMP)nothing, "v@:");
    class_addMethod(constant, sel_registerName("autorelease"), (IMP)itself, "@@:");
    objc_registerClassPair(constant);
}
