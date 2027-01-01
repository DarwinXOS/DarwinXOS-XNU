/* threads, locks, once, per-thread values and __thread variables */
typedef unsigned long size_t;
typedef struct thread *pthread_t;
typedef struct { long sig; char opaque[56]; } pthread_mutex_t;
typedef struct { long sig; char opaque[8]; } pthread_mutexattr_t, pthread_once_t;
extern int printf(const char *, ...);
extern int pthread_create(pthread_t *, const void *, void *(*)(void *), void *);
extern int pthread_join(pthread_t, void **);
extern int pthread_mutex_lock(pthread_mutex_t *), pthread_mutex_unlock(pthread_mutex_t *);
extern int pthread_mutex_init(pthread_mutex_t *, const pthread_mutexattr_t *);
extern int pthread_mutexattr_init(pthread_mutexattr_t *), pthread_mutexattr_settype(pthread_mutexattr_t *, int);
extern int pthread_once(pthread_once_t *, void (*)(void)), sched_yield(void);
extern int pthread_key_create(unsigned long *, void (*)(void *)), pthread_setspecific(unsigned long, const void *);
extern void *pthread_getspecific(unsigned long);

#define THREADS 4
#define ROUNDS 2000
static pthread_mutex_t lock = { 0x32AAABA7, { 0 } }, recursive;
static pthread_once_t once = { 0x30B1BCBA, { 0 } };
static int counter, once_runs, destroyed;
static unsigned long key;
static __thread int local = 5;          /* starts at 5 in every thread */
static __thread long zeroed[100];       /* starts at 0 in every thread */

static void count_once(void) { once_runs++; }
static void destroy(void *value) { (void)value; __atomic_add_fetch(&destroyed, 1, __ATOMIC_SEQ_CST); }

static void *work(void *argument) {
    long id = (long)argument, ok = local == 5 && zeroed[99] == 0;
    pthread_once(&once, count_once);
    pthread_setspecific(key, argument);
    local += id;
    zeroed[99] = id;
    for (int i = 0; i < ROUNDS; i++) {
        pthread_mutex_lock(&lock);
        int seen = counter;
        if (i % 100 == 0) sched_yield();        /* invite another thread to interfere */
        counter = seen + 1;
        pthread_mutex_unlock(&lock);
    }
    pthread_mutex_lock(&recursive);
    pthread_mutex_lock(&recursive);
    pthread_mutex_unlock(&recursive);
    pthread_mutex_unlock(&recursive);
    ok = ok && local == 5 + id && zeroed[99] == id && pthread_getspecific(key) == argument;
    return (void *)(ok ? id * 10 : -1);
}

int main(void) {
    pthread_mutexattr_t attributes;
    pthread_mutexattr_init(&attributes);
    pthread_mutexattr_settype(&attributes, 2);  /* recursive */
    pthread_mutex_init(&recursive, &attributes);
    pthread_key_create(&key, destroy);

    int failures = 0;
    local = 100;                                /* must not be visible to other threads */
    pthread_t t[THREADS];
    for (long i = 0; i < THREADS; i++)
        if (pthread_create(&t[i], 0, work, (void *)(i + 1))) { printf("threads: FAILED create\n"); return 1; }
    for (long i = 0; i < THREADS; i++) {
        void *result = 0;
        pthread_join(t[i], &result);
        if ((long)result != (i + 1) * 10) failures++, printf("threads: FAILED thread %ld\n", i + 1);
    }
    if (counter != THREADS * ROUNDS) failures++, printf("threads: FAILED mutex %d\n", counter);
    if (once_runs != 1) failures++, printf("threads: FAILED once\n");
    if (destroyed != THREADS) failures++, printf("threads: FAILED destructors %d\n", destroyed);
    if (local != 100) failures++, printf("threads: FAILED main thread variable\n");
    if (!failures) printf("threads: all tests passed (%d threads)\n", THREADS);
    return failures;
}
