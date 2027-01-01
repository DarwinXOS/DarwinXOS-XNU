/* checks NSLog and @"..." strings against our small Foundation */
#include <objc/NSObject.h>

@interface NSString : NSObject
- (const char *)UTF8String;
- (unsigned long)length;
@end
extern void NSLog(NSString *format, ...);
extern int strcmp(const char *, const char *);
extern int puts(const char *);

int main(void) {
    @autoreleasepool {
        NSString *name = @"DarwinX";
        NSString *accented = @"caf\u00e9";
        NSLog(@"%@ says %d %s %ld%% %@", name, 42, "and", 100L, accented);
        if ([name length] != 7 || strcmp([name UTF8String], "DarwinX") || [accented length] != 4 ||
            strcmp([accented UTF8String], "caf\xc3\xa9")) return 1;
    }
    puts("foundation: all tests passed");
    return 0;
}
