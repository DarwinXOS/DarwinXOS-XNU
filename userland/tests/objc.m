/* checks Apple's Objective-C runtime: classes, messages, categories, protocols, ARC, blocks, weak, threads */
#include <objc/NSObject.h>
#include <objc/runtime.h>

extern int printf(const char *, ...);
extern int strcmp(const char *, const char *);
typedef struct thread *pthread_t;
extern int pthread_create(pthread_t *, const void *, void *(*)(void *), void *), pthread_join(pthread_t, void **);

static int failures, loaded, initialized, freed;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failures++; } } while (0)

@protocol Speaking
- (const char *)sound;
@end

@interface Animal : NSObject <Speaking> { int legs_; }
@property (nonatomic) int legs;
+ (instancetype)animalWithLegs:(int)legs;
- (const char *)sound;
@end
@implementation Animal
@synthesize legs = legs_;
+ (void)load { loaded++; }
+ (void)initialize { if (self == [Animal class]) initialized++; }
+ (instancetype)animalWithLegs:(int)legs { Animal *a = [self new]; a.legs = legs; return a; }
- (const char *)sound { return "..."; }
- (void)dealloc { __atomic_add_fetch(&freed, 1, __ATOMIC_SEQ_CST); }
@end

@interface Dog : Animal
@end
@implementation Dog
- (const char *)sound { return "Woof"; }
@end

@interface Animal (Counting)
- (int)feet;
@end
@implementation Animal (Counting)
- (int)feet { return self.legs; }
@end

struct pair { long a, b, c; };
@interface Maker : NSObject
- (struct pair)pair;
@end
@implementation Maker
- (struct pair)pair { return (struct pair){1, 2, 3}; }
@end

static void *worker(void *arg) {
    long total = 0;
    for (int i = 0; i < 2000; i++) @autoreleasepool {
        Dog *d = [Dog animalWithLegs:4];
        @synchronized ((__bridge id)arg) { total += [d feet]; }
    }
    return (void *)total;
}

int main(void) {
    CHECK(loaded == 1);
    @autoreleasepool {
        Animal *a = [Dog animalWithLegs:4];
        CHECK(initialized == 1);
        CHECK(!strcmp([a sound], "Woof"));
        CHECK([a feet] == 4);
        CHECK([a isKindOfClass:[Animal class]] && [a conformsToProtocol:@protocol(Speaking)]);
        CHECK([a respondsToSelector:@selector(feet)]);
        CHECK(!strcmp(class_getName([a class]), "Dog"));
        CHECK([objc_getClass("Dog") superclass] == [Animal class]);
        printf("Dog says %s and has %d feet\n", [a sound], [a feet]);
        struct pair p = [[Maker new] pair];
        CHECK(p.a == 1 && p.c == 3);

        __weak Animal *weak;
        @autoreleasepool {
            Animal *short_lived = [Animal new];
            weak = short_lived;
            CHECK(weak != nil);
        }
        CHECK(weak == nil);

        __block int sum = 0;
        void (^add)(int) = ^(int n) { sum += n + a.legs; };
        void (^copy)(int) = [add copy];
        copy(1);
        CHECK(sum == 5);
    }
    CHECK(freed >= 2);

    NSObject *lock = [NSObject new];
    pthread_t t[4];
    for (int i = 0; i < 4; i++) CHECK(!pthread_create(&t[i], 0, worker, (__bridge void *)lock));
    for (int i = 0; i < 4; i++) {
        void *result = 0;
        CHECK(!pthread_join(t[i], &result));
        CHECK((long)result == 8000);
    }
    CHECK(freed >= 8002);

    if (failures) return 1;
    printf("objc: all tests passed\n");
    return 0;
}
