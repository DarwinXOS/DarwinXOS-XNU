/* DarwinX threads: a small pthread and thread-local storage on XNU's bsdthread system calls.
 * Locks and join wait by giving up the CPU in a loop. No condition variables yet. */
#include "sys.h"
typedef unsigned long size_t;
extern void *malloc(size_t), free(void *), *memcpy(void *, const void *, size_t), *memset(void *, int, size_t);
extern int puts(const char *);
extern void exit(int);

#define SLOTS 768                  /* like macOS: slots below 768 are directly reachable with %gs */
#define FIRST_DYNAMIC_KEY 256      /* lower slots are reserved for the system */
#define STACK_SIZE (512 * 1024)

typedef struct thread {
    void *tsd[SLOTS];              /* %gs points here. slot 0 = this thread */
    void *(*function)(void *);
    void *argument, *result;
    long stack;
    int port;
    int done, detached;
} *pthread_t;

/* ---- kernel interface ---- */
#ifdef LINUX_TEST
static void set_tsd_base(void *p) { sys3(158, 0x1001, (long)p, 0); }        /* arch_prctl SET_GS */
static void yield(void) { sys3(24, 0, 0, 0); }
#else
static void set_tsd_base(void *p) { sys3(0x3000003, (long)p, 0, 0); }       /* thread_set_tsd_base */
static void yield(void) { sys3(0x100003b, 0, 0, 0); }                       /* swtch_pri */
#endif

pthread_t pthread_self(void) {
    pthread_t self;
    __asm__("movq %%gs:0, %0" : "=r"(self));
    return self;
}
int sched_yield(void) { yield(); return 0; }

void os_unfair_lock_lock(int *l) { while (__atomic_exchange_n(l, 1, __ATOMIC_ACQUIRE)) yield(); }
void os_unfair_lock_unlock(int *l) { __atomic_store_n(l, 0, __ATOMIC_RELEASE); }

/* ---- per-thread values ---- */
static int next_key = FIRST_DYNAMIC_KEY;
static void (*destructor[SLOTS])(void *);

int pthread_key_create(unsigned long *key, void (*d)(void *)) {
    int k = __atomic_fetch_add(&next_key, 1, __ATOMIC_SEQ_CST);
    if (k >= SLOTS) return 35;                                              /* EAGAIN */
    destructor[k] = d;
    *key = k;
    return 0;
}
int pthread_key_init_np(int key, void (*d)(void *)) {          /* a fixed system key */
    if (key < 0 || key >= FIRST_DYNAMIC_KEY) return 22;
    destructor[key] = d;
    return 0;
}
int pthread_is_threaded_np(void) { return 1; }
int pthread_mach_thread_np(pthread_t t) { return t->port; }
int pthread_setname_np(const char *name) { (void)name; return 0; }
int pthread_getname_np(pthread_t t, char *name, size_t n) { (void)t; if (n) *name = 0; return 0; }
int os_unfair_lock_trylock(int *l) { return !__atomic_exchange_n(l, 1, __ATOMIC_ACQUIRE); }

/* a lock its owner may take again */
typedef struct { int lock; unsigned count; pthread_t owner; } recursive_lock_t;
int os_unfair_recursive_lock_trylock(recursive_lock_t *l) {
    if (l->owner == pthread_self()) { l->count++; return 1; }
    if (__atomic_exchange_n(&l->lock, 1, __ATOMIC_ACQUIRE)) return 0;
    l->owner = pthread_self();
    return 1;
}
void os_unfair_recursive_lock_lock(recursive_lock_t *l) { while (!os_unfair_recursive_lock_trylock(l)) yield(); }
void os_unfair_recursive_lock_unlock(recursive_lock_t *l) {
    if (l->count) { l->count--; return; }
    l->owner = 0;
    __atomic_store_n(&l->lock, 0, __ATOMIC_RELEASE);
}
int os_unfair_recursive_lock_tryunlock4objc(recursive_lock_t *l) {
    if (l->owner != pthread_self()) return 0;
    os_unfair_recursive_lock_unlock(l);
    return 1;
}
void os_unfair_recursive_lock_unlock_forked_child(recursive_lock_t *l) { os_unfair_recursive_lock_unlock(l); }

int pthread_setspecific(unsigned long key, const void *value) {
    if (key >= SLOTS) return 22;                                            /* EINVAL */
    pthread_self()->tsd[key] = (void *)value;
    return 0;
}
void *pthread_getspecific(unsigned long key) { return key < SLOTS ? pthread_self()->tsd[key] : 0; }

/* ---- thread start and exit ---- */
static void finish(pthread_t t, void *result) {
    for (int round = 0; round < 4; round++)
        for (int k = 0; k < SLOTS; k++) {
            void *v = t->tsd[k];
            if (v && destructor[k]) { t->tsd[k] = 0; destructor[k](v); }
        }
    t->result = result;
    long stack = t->stack;
    int port = t->port;
    if (__atomic_exchange_n(&t->done, 1, __ATOMIC_SEQ_CST) || t->detached) free(t);
#ifdef LINUX_TEST
    (void)stack, (void)port;
    for (;;) sys3(60, 0, 0, 0);
#else
    for (;;) sys6(0x2000169, stack, STACK_SIZE, port, 0, 0, 0);             /* bsdthread_terminate */
#endif
}
void pthread_exit(void *result) {
    if (!pthread_self()->stack) exit(0);                                    /* the main thread */
    finish(pthread_self(), result);
    __builtin_unreachable();
}

__attribute__((used, force_align_arg_pointer))
static void thread_main(pthread_t t, int port) {
    t->port = port;
    set_tsd_base(t->tsd);
    finish(t, t->function(t->argument));
}

#ifndef LINUX_TEST
/* the kernel starts new threads here: rdi = our thread structure, rsi = its port */
void thread_start(void);
__asm__(".text\n"
        "_thread_start:\n"
        "  and $-16, %rsp\n"
        "  call _thread_main\n"
        "  ud2\n");
#endif

int pthread_create(pthread_t *out, const void *attributes, void *(*function)(void *), void *argument) {
    (void)attributes;
    pthread_t t = malloc(sizeof *t);
    long stack = sys6(SYS_MMAP, 0, STACK_SIZE, 3, MAP_PRIVATE_ | MAP_ANON_, -1, 0);
    if (!t || stack == -1) return 35;
    memset(t, 0, sizeof *t);
    t->tsd[0] = t;
    t->function = function;
    t->argument = argument;
    t->stack = stack;
    *out = t;
    long r;
#ifdef LINUX_TEST
    void **top = (void **)(stack + STACK_SIZE);
    *--top = t;
    register long r10 __asm__("r10") = 0;
    register long r8 __asm__("r8") = 0;
    __asm__ volatile("syscall\n test %%rax, %%rax\n jnz 1f\n"
                     " pop %%rdi\n xor %%esi, %%esi\n and $-16, %%rsp\n call _thread_main\n ud2\n 1:"
                     : "=a"(r) : "a"(56L), "D"(0x50f00L), "S"(top), "d"(0L), "r"(r10), "r"(r8)
                     : "rcx", "r11", "memory");
    if (r < 0) r = -1;
#else
    /* flag 0x01000000: we supply the stack and the thread structure */
    r = sys6(0x2000168, (long)function, (long)argument, stack + STACK_SIZE, (long)t, 0x01000000, 0);
#endif
    if (r == -1) { free(t); return 35; }
    return 0;
}
int pthread_join(pthread_t t, void **result) {
    while (!__atomic_load_n(&t->done, __ATOMIC_SEQ_CST)) yield();
    if (result) *result = t->result;
    free(t);
    return 0;
}
int pthread_detach(pthread_t t) {
    t->detached = 1;
    if (__atomic_exchange_n(&t->done, 1, __ATOMIC_SEQ_CST)) free(t);        /* it had already ended */
    return 0;
}

/* ---- mutex and once. the layouts fit inside Apple's types ---- */
typedef struct { long signature; int lock, count, type; pthread_t owner; char rest[32]; } mutex_t;
typedef struct { long signature; int type; } mutexattr_t;
#define RECURSIVE 2

int pthread_mutexattr_init(mutexattr_t *a) { a->signature = 0; a->type = 0; return 0; }
int pthread_mutexattr_settype(mutexattr_t *a, int type) { a->type = type; return 0; }
int pthread_mutexattr_destroy(mutexattr_t *a) { (void)a; return 0; }
int pthread_mutex_init(mutex_t *m, const mutexattr_t *a) {
    memset(m, 0, sizeof *m);
    m->type = a ? a->type : 0;
    return 0;
}
static int is_recursive(mutex_t *m) { return m->type == RECURSIVE || m->signature == 0x32AAABA2; }
int pthread_mutex_trylock(mutex_t *m) {
    if (is_recursive(m) && m->owner == pthread_self()) { m->count++; return 0; }
    if (__atomic_exchange_n(&m->lock, 1, __ATOMIC_ACQUIRE)) return 16;      /* EBUSY */
    m->owner = pthread_self();
    return 0;
}
int pthread_mutex_lock(mutex_t *m) {
    while (pthread_mutex_trylock(m)) yield();
    return 0;
}
int pthread_mutex_unlock(mutex_t *m) {
    if (m->count) { m->count--; return 0; }
    m->owner = 0;
    __atomic_store_n(&m->lock, 0, __ATOMIC_RELEASE);
    return 0;
}
int pthread_mutex_destroy(mutex_t *m) { (void)m; return 0; }

typedef struct { long signature; int state; } once_t;
int pthread_once(once_t *o, void (*function)(void)) {
    int expected = 0;
    if (__atomic_compare_exchange_n(&o->state, &expected, 1, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
        function();
        __atomic_store_n(&o->state, 2, __ATOMIC_SEQ_CST);
    } else while (__atomic_load_n(&o->state, __ATOMIC_SEQ_CST) != 2) yield();
    return 0;
}

/* ---- __thread variables ---- */
struct tlv { void *thunk; unsigned long key, offset; };
static struct { const char *initial; size_t initial_size, size; } tlv_image[SLOTS];
static void free_block(void *p) { free(p); }

/* dyld calls this once for each program or library that has __thread variables */
void _tlv_setup(struct tlv *v, size_t count, const char *initial, size_t initial_size, size_t size) {
    unsigned long key;
    if (pthread_key_create(&key, free_block)) { puts("libSystem: too many thread-local images"); exit(127); }
    tlv_image[key].initial = initial;
    tlv_image[key].initial_size = initial_size;
    tlv_image[key].size = size;
    for (size_t i = 0; i < count; i++) v[i].key = key;
}
__attribute__((used))
static char *tlv_allocate(struct tlv *v) {          /* first use in this thread */
    char *block = malloc(tlv_image[v->key].size);
    if (!block) { puts("libSystem: no memory for thread-local variables"); exit(127); }
    memset(block, 0, tlv_image[v->key].size);
    memcpy(block, tlv_image[v->key].initial, tlv_image[v->key].initial_size);
    pthread_setspecific(v->key, block);
    return block;
}
/* compiled code calls this with rdi = the variable's record and expects its address in rax.
 * every other register must stay as it was */
void _tlv_bootstrap(void);
__asm__(".text\n"
        ".globl __tlv_bootstrap\n"
        "__tlv_bootstrap:\n"
        "  movq 8(%rdi), %rax\n"
        "  movq %gs:0(,%rax,8), %rax\n"
        "  testq %rax, %rax\n"
        "  jz 1f\n"
        "  addq 16(%rdi), %rax\n"
        "  ret\n"
        "1:\n"
        "  pushq %rbp\n"
        "  movq %rsp, %rbp\n"
        "  pushq %rdi\n  pushq %rsi\n  pushq %rdx\n  pushq %rcx\n"
        "  pushq %r8\n   pushq %r9\n   pushq %r10\n  pushq %r11\n"
        "  subq $128, %rsp\n"
        "  movdqu %xmm0, 0(%rsp)\n   movdqu %xmm1, 16(%rsp)\n"
        "  movdqu %xmm2, 32(%rsp)\n  movdqu %xmm3, 48(%rsp)\n"
        "  movdqu %xmm4, 64(%rsp)\n  movdqu %xmm5, 80(%rsp)\n"
        "  movdqu %xmm6, 96(%rsp)\n  movdqu %xmm7, 112(%rsp)\n"
        "  call _tlv_allocate\n"
        "  movdqu 0(%rsp), %xmm0\n   movdqu 16(%rsp), %xmm1\n"
        "  movdqu 32(%rsp), %xmm2\n  movdqu 48(%rsp), %xmm3\n"
        "  movdqu 64(%rsp), %xmm4\n  movdqu 80(%rsp), %xmm5\n"
        "  movdqu 96(%rsp), %xmm6\n  movdqu 112(%rsp), %xmm7\n"
        "  addq $128, %rsp\n"
        "  popq %r11\n  popq %r10\n  popq %r9\n  popq %r8\n"
        "  popq %rcx\n  popq %rdx\n  popq %rsi\n  popq %rdi\n"
        "  popq %rbp\n"
        "  addq 16(%rdi), %rax\n"
        "  ret\n");

/* ---- the first thread, set up before the program runs ---- */
static struct thread main_thread;
__attribute__((constructor)) static void start_threads(void) {
    main_thread.tsd[0] = &main_thread;
    set_tsd_base(main_thread.tsd);
#ifndef LINUX_TEST
    /* bsdthread_register: tell the kernel where new threads start */
    if (sys6(0x200016e, (long)thread_start, 0, sizeof main_thread, 0, 0, 0) == -1)
        puts("libSystem: thread registration failed");
#endif
}

/* ---- condition variables: a counter that waiters watch, giving up the processor meanwhile.
 * Every signal wakes all waiters, which programs must expect anyway ---- */
typedef struct { long signature; unsigned changes; char rest[36]; } condition;     /* 48 bytes, as on macOS */
int pthread_cond_init(condition *c, const void *attributes) { (void)attributes; c->signature = 0x3CB0B1BB; c->changes = 0; return 0; }
int pthread_cond_destroy(condition *c) { (void)c; return 0; }
int pthread_cond_broadcast(condition *c) { __atomic_add_fetch(&c->changes, 1, __ATOMIC_RELEASE); return 0; }
int pthread_cond_signal(condition *c) { return pthread_cond_broadcast(c); }
int pthread_cond_wait(condition *c, mutex_t *mutex) {
    unsigned seen = __atomic_load_n(&c->changes, __ATOMIC_ACQUIRE);
    pthread_mutex_unlock(mutex);
    while (__atomic_load_n(&c->changes, __ATOMIC_ACQUIRE) == seen) yield();
    pthread_mutex_lock(mutex);
    return 0;
}
/* the time is counted in processor ticks, taken as nanoseconds (as mach_absolute_time does) */
int pthread_cond_timedwait_relative_np(condition *c, mutex_t *mutex, const long *wait) {
    unsigned seen = __atomic_load_n(&c->changes, __ATOMIC_ACQUIRE);
    unsigned long long end = __builtin_ia32_rdtsc() + wait[0] * 1000000000ULL + wait[1];
    int result = 0;
    pthread_mutex_unlock(mutex);
    while (__atomic_load_n(&c->changes, __ATOMIC_ACQUIRE) == seen) {
        if (__builtin_ia32_rdtsc() >= end) { result = 60 /* ETIMEDOUT */; break; }
        yield();
    }
    pthread_mutex_lock(mutex);
    return result;
}
int pthread_condattr_init(void *a) { (void)a; return 0; }
int pthread_condattr_destroy(void *a) { (void)a; return 0; }
