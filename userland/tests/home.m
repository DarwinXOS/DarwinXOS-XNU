/* checks the user's folders, and counts in Documents how often it ran: the count stays across restarts
 * when DarwinX starts from disk */
typedef signed char BOOL;
typedef unsigned long NSUInteger;
extern int printf(const char *, ...);
__attribute__((objc_root_class)) @interface NSObject @end
@interface NSString : NSObject
+ (id)stringWithContentsOfFile:(NSString *)path encoding:(NSUInteger)encoding error:(id *)error;
+ (id)stringWithFormat:(NSString *)format, ...;
- (BOOL)writeToFile:(NSString *)path atomically:(BOOL)atomically encoding:(NSUInteger)encoding error:(id *)error;
- (BOOL)isEqualToString:(NSString *)other;
- (NSString *)stringByAppendingPathComponent:(NSString *)part;
- (int)intValue;
- (const char *)UTF8String;
@end
@interface NSArray : NSObject
- (NSUInteger)count;
- (id)objectAtIndexedSubscript:(NSUInteger)i;
@end
@interface NSFileManager : NSObject
+ (NSFileManager *)defaultManager;
- (BOOL)fileExistsAtPath:(NSString *)path;
@end
extern NSString *NSHomeDirectory(void);
extern NSArray *NSSearchPathForDirectoriesInDomains(NSUInteger folder, NSUInteger places, BOOL expandTilde);

int main(void) {
    @autoreleasepool {
        static const struct { int number; NSString *path; } wanted[] = {
            { 9, @"/Users/darwinx/Documents" }, { 15, @"/Users/darwinx/Downloads" },
            { 12, @"/Users/darwinx/Desktop" }, { 14, @"/Users/darwinx/Library/Application Support" },
        };
        NSFileManager *files = [NSFileManager defaultManager];
        if (![NSHomeDirectory() isEqualToString:@"/Users/darwinx"]) {
            printf("home-test: FAILED, home is %s\n", [NSHomeDirectory() UTF8String]);
            return 1;
        }
        for (int i = 0; i < 4; i++) {
            NSArray *found = NSSearchPathForDirectoriesInDomains(wanted[i].number, 1, 1);
            if ([found count] != 1 || ![found[0] isEqualToString:wanted[i].path] || ![files fileExistsAtPath:found[0]]) {
                printf("home-test: FAILED, %s\n", [wanted[i].path UTF8String]);
                return 1;
            }
        }
        NSArray *apps = NSSearchPathForDirectoriesInDomains(1, 2, 1);
        if ([apps count] != 1 || ![apps[0] isEqualToString:@"/Applications"] || ![files fileExistsAtPath:apps[0]]) {
            printf("home-test: FAILED, Applications\n");
            return 1;
        }
        printf("home-test: folders found\n");
        NSString *note = [NSSearchPathForDirectoriesInDomains(9, 1, 1)[0] stringByAppendingPathComponent:@"runs.txt"];
        int runs = [[NSString stringWithContentsOfFile:note encoding:4 error:0] intValue] + 1;
        if ([[NSString stringWithFormat:@"%d", runs] writeToFile:note atomically:1 encoding:4 error:0])
            printf("home-test: saved in Documents, run number %d\n", runs);
        else
            printf("home-test: this disk is read-only, nothing saved (start with run-disk.bat)\n");
    }
    return 0;
}
