/* checks the real CoreFoundation and Foundation: constant strings, formatting, collections */
typedef signed char BOOL;
typedef unsigned long NSUInteger;
extern int printf(const char *, ...);
extern int strcmp(const char *, const char *);
__attribute__((objc_root_class)) @interface NSObject @end
@interface NSString : NSObject
- (const char *)UTF8String;
- (NSUInteger)length;
- (BOOL)isEqualToString:(NSString *)other;
- (NSString *)stringByAppendingString:(NSString *)other;
+ (id)stringWithFormat:(NSString *)format, ...;
@end
@interface NSArray : NSObject
+ (id)arrayWithObjects:(const id *)objects count:(NSUInteger)count;
- (NSUInteger)count;
- (id)objectAtIndexedSubscript:(NSUInteger)i;
@end
@interface NSDictionary : NSObject
+ (id)dictionaryWithObjects:(const id *)objects forKeys:(const id *)keys count:(NSUInteger)count;
- (NSUInteger)count;
- (id)objectForKeyedSubscript:(id)key;
@end
@interface NSNumber : NSObject
+ (id)numberWithInt:(int)i;
- (int)intValue;
@end

#define CHECK(x) do { if (!(x)) { printf("cf-test: FAILED line %d\n", __LINE__); return 1; } } while (0)

int main(void) {
    @autoreleasepool {
        NSString *a = @"Darwin";
        CHECK([a length] == 6 && !strcmp([a UTF8String], "Darwin"));
        NSString *b = [a stringByAppendingString:@"X"];
        CHECK([b isEqualToString:@"DarwinX"]);
        NSString *f = [NSString stringWithFormat:@"%@ has %d", b, 7];
        CHECK(!strcmp([f UTF8String], "DarwinX has 7"));
        NSArray *list = @[a, b, @3];
        CHECK([list count] == 3 && [list[1] isEqualToString:b] && [list[2] intValue] == 3);
        NSDictionary *d = @{@"one": @1, @"two": @2};
        CHECK([d count] == 2 && [d[@"two"] intValue] == 2);
        printf("%s\n", [f UTF8String]);
    }
    printf("cf-test: all tests passed\n");
    return 0;
}
