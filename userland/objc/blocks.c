/* On macOS CoreFoundation turns the Blocks runtime's placeholders into real classes, so that blocks
 * can be retained and copied with messages. Until we have CoreFoundation, libobjc does it. */
#include <objc/runtime.h>

extern void *_NSConcreteStackBlock[32], *_NSConcreteMallocBlock[32], *_NSConcreteGlobalBlock[32];
extern void *_Block_copy(const void *);
extern void _Block_release(const void *);
extern Class objc_initializeClassPair(Class superclass, const char *name, Class cls, Class meta);

static id copy(id self, SEL _cmd) { return (id)_Block_copy((void *)self); }
static id keep(id self, SEL _cmd) { return self; }
static void drop(id self, SEL _cmd) {}
static void release_copy(id self, SEL _cmd) { _Block_release((void *)self); }

static void make(void **memory, const char *name, IMP retain, IMP release) {
    Class cls = objc_initializeClassPair(objc_getClass("NSObject"), name, (Class)memory, (Class)&memory[16]);
    class_addMethod(cls, sel_registerName("retain"), retain, "@@:");
    class_addMethod(cls, sel_registerName("release"), release, "v@:");
    class_addMethod(cls, sel_registerName("copy"), (IMP)copy, "@@:");
    objc_registerClassPair(cls);
}
/* dyld calls this after _objc_init */
void _objc_setup_blocks(void) {
    make(_NSConcreteStackBlock, "__NSStackBlock__", (IMP)keep, (IMP)drop);
    make(_NSConcreteMallocBlock, "__NSMallocBlock__", (IMP)copy, (IMP)release_copy);
    make(_NSConcreteGlobalBlock, "__NSGlobalBlock__", (IMP)keep, (IMP)drop);
}
