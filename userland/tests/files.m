/* checks real files through Foundation: read, write, list a folder, delete.
 * It writes under /tmp, so the disk must be mounted there first (the shell's "mount" command) */
typedef signed char BOOL;
typedef unsigned long NSUInteger;
extern int printf(const char *, ...);
extern int strcmp(const char *, const char *);
extern int open(const char *, int, ...), close(int), *__error(void), rmdir(const char *), unlink(const char *);
extern int chdir(const char *), symlink(const char *, const char *);
extern char *getcwd(char *, unsigned long), *realpath(const char *, char *) __asm__("_realpath$DARWIN_EXTSN");
__attribute__((objc_root_class)) @interface NSObject @end
@class NSError;
@interface NSString : NSObject
+ (id)stringWithContentsOfFile:(NSString *)path encoding:(NSUInteger)encoding error:(NSError **)error;
- (BOOL)writeToFile:(NSString *)path atomically:(BOOL)atomically encoding:(NSUInteger)encoding error:(NSError **)error;
- (BOOL)isEqualToString:(NSString *)other;
- (NSString *)stringByAppendingPathComponent:(NSString *)part;
- (NSUInteger)length;
- (const char *)UTF8String;
@end
@interface NSArray : NSObject
- (NSUInteger)count;
- (BOOL)containsObject:(id)object;
@end
@interface NSFileManager : NSObject
+ (NSFileManager *)defaultManager;
- (BOOL)fileExistsAtPath:(NSString *)path;
- (BOOL)createDirectoryAtPath:(NSString *)path withIntermediateDirectories:(BOOL)yes attributes:(id)a error:(NSError **)error;
- (NSArray *)contentsOfDirectoryAtPath:(NSString *)path error:(NSError **)error;
- (BOOL)removeItemAtPath:(NSString *)path error:(NSError **)error;
@end

#define UTF8 4
#define CHECK(x) do { if (!(x)) { printf("files-test: FAILED line %d (error %d)\n", __LINE__, *__error()); return 1; } \
                      printf("files-test: ok %s\n", step); } while (0)

int main(void) {
    int probe = open("/tmp/.probe", 0x601, 0644);                  /* write, create, empty */
    if (probe < 0) { printf("files-test: cannot write in /tmp (error %d). Type mount first\n", *__error()); return 1; }
    close(probe);
    unlink("/tmp/.probe");
    @autoreleasepool {
        NSFileManager *files = [NSFileManager defaultManager];
        NSString *folder = @"/tmp/files-test", *note = [folder stringByAppendingPathComponent:@"note.txt"];
        const char *step;
        [files removeItemAtPath:folder error:0];                    /* left over from an earlier run */

        step = "read /etc/motd";
        NSString *motd = [NSString stringWithContentsOfFile:@"/etc/motd" encoding:UTF8 error:0];
        CHECK(motd && [motd length] > 10);
        step = "make a folder";
        CHECK([files createDirectoryAtPath:folder withIntermediateDirectories:1 attributes:0 error:0]);
        step = "write a file";
        CHECK([@"saved by Foundation, café" writeToFile:note atomically:1 encoding:UTF8 error:0]);
        step = "read it back";
        CHECK([[NSString stringWithContentsOfFile:note encoding:UTF8 error:0] isEqualToString:@"saved by Foundation, café"]);
        step = "list the folder";
        NSArray *list = [files contentsOfDirectoryAtPath:folder error:0];
        CHECK([list count] == 1 && [list containsObject:@"note.txt"]);
        step = "current folder";
        char here[1024], full[1024];
        CHECK(!chdir("/tmp/files-test") && getcwd(here, sizeof here) && !strcmp(here, "/tmp/files-test"));
        step = "follow a link";
        CHECK(!symlink("note.txt", "link") && realpath("../files-test/./link", full) && !strcmp(full, "/tmp/files-test/note.txt"));
        chdir("/");
        step = "delete";
        CHECK([files removeItemAtPath:folder error:0] && ![files fileExistsAtPath:folder]);
    }
    printf("files-test: all tests passed\n");
    return 0;
}
