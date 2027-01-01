/* DarwinX libSystem: our own small start, not Apple's. Add functions as programs need them.
 * No floating point in printf, no errno yet. Threads are in pthread.c. */
#include "sys.h"
typedef unsigned long size_t;
typedef __builtin_va_list va_list;
#define va_start __builtin_va_start
#define va_arg   __builtin_va_arg
#define va_end   __builtin_va_end

/* ---- process ---- */
void _exit(int code) {
    sys3(SYS_EXIT, code, 0, 0);
    __builtin_unreachable();
}
void exit(int code) { _exit(code); }
void abort(void) { _exit(134); }
long write(int fd, const void *buf, size_t n) { return sys3(SYS_WRITE, fd, (long)buf, n); }

/* ---- memory and strings ---- */
void *memcpy(void *d, const void *s, size_t n) {
    char *a = d; const char *b = s;
    while (n--) *a++ = *b++;
    return d;
}
void *memmove(void *d, const void *s, size_t n) {
    char *a = d; const char *b = s;
    if (a < b) while (n--) *a++ = *b++;
    else while (n--) a[n] = b[n];
    return d;
}
void *memset(void *d, int c, size_t n) {
    char *a = d;
    while (n--) *a++ = c;
    return d;
}
void bzero(void *d, size_t n) { memset(d, 0, n); }
void __bzero(void *d, size_t n) { memset(d, 0, n); }
int memcmp(const void *x, const void *y, size_t n) {
    const unsigned char *a = x, *b = y;
    for (; n--; a++, b++) if (*a != *b) return *a - *b;
    return 0;
}
size_t strlen(const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    return n;
}
int strncmp(const char *a, const char *b, size_t n) {
    for (; n; n--, a++, b++) {
        if (*a != *b) return (unsigned char)*a - (unsigned char)*b;
        if (!*a) break;
    }
    return 0;
}
int strcmp(const char *a, const char *b) { return strncmp(a, b, -1); }
char *strcpy(char *d, const char *s) { return memcpy(d, s, strlen(s) + 1); }
char *strncpy(char *d, const char *s, size_t n) {
    size_t i = 0;
    for (; i < n && s[i]; i++) d[i] = s[i];
    for (; i < n; i++) d[i] = 0;
    return d;
}
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
char *strchr(const char *s, int c) {
    for (;; s++) {
        if (*s == (char)c) return (char *)s;
        if (!*s) return 0;
    }
}
char *strstr(const char *s, const char *t) {
    size_t n = strlen(t);
    if (!n) return (char *)s;
    for (; *s; s++) if (!strncmp(s, t, n)) return (char *)s;
    return 0;
}
int atoi(const char *s) {
    int sign = 1, v = 0;
    while (*s == ' ' || (*s >= '\t' && *s <= '\r')) s++;
    if (*s == '-' || *s == '+') sign = *s++ == '-' ? -1 : 1;
    while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0';
    return v * sign;
}

/* ---- malloc: a first-fit free list over mmap'ed blocks ---- */
struct chunk { size_t size; struct chunk *next; };              /* 16 bytes, then the data */
static struct chunk *free_list;
static int heap_lock;
extern void os_unfair_lock_lock(int *), os_unfair_lock_unlock(int *);
static void release(void *p) {                                  /* the lock is held */
    struct chunk *c = (struct chunk *)p - 1;
    c->next = free_list;
    free_list = c;
}
void free(void *p) {
    if (!p) return;
    os_unfair_lock_lock(&heap_lock);
    release(p);
    os_unfair_lock_unlock(&heap_lock);
}
/* the blocks we got from the kernel, so malloc_size can tell our pointers from others */
static struct { char *start; size_t size; } arena[512];
static int arenas;
static void *allocate(size_t n) {                               /* the lock is held */
    if (n > 1UL << 40) return 0;
    n = n ? (n + 15) & ~15UL : 16;
    for (;;) {
        for (struct chunk **p = &free_list; *p; p = &(*p)->next) {
            struct chunk *c = *p;
            if (c->size < n) continue;
            if (c->size >= n + 32) {                            /* split */
                struct chunk *rest = (struct chunk *)((char *)(c + 1) + n);
                rest->size = c->size - n - 16;
                rest->next = c->next;
                *p = rest;
                c->size = n;
            } else *p = c->next;
            return c + 1;
        }
        size_t block = (n + 16 + 0xfffff) & ~0xfffffUL;         /* whole megabytes */
        long m = sys6(SYS_MMAP, 0, block, 3, MAP_PRIVATE_ | MAP_ANON_, -1, 0);
        if (m == -1 || arenas == 512) return 0;
        arena[arenas].start = (char *)m;
        arena[arenas++].size = block;
        struct chunk *c = (struct chunk *)m;
        c->size = block - 16;
        release(c + 1);
    }
}
void *malloc(size_t n) {
    os_unfair_lock_lock(&heap_lock);
    void *p = allocate(n);
    os_unfair_lock_unlock(&heap_lock);
    return p;
}
void *calloc(size_t a, size_t b) {
    size_t n;
    if (__builtin_mul_overflow(a, b, &n)) return 0;
    void *p = malloc(n);
    if (p) memset(p, 0, n);
    return p;
}
void *realloc(void *p, size_t n) {
    if (!p) return malloc(n);
    size_t old = ((struct chunk *)p - 1)->size;
    if (old >= n) return p;
    void *q = malloc(n);
    if (q) { memcpy(q, p, old); free(p); }
    return q;
}
size_t malloc_size(const void *p) {
    for (int i = 0; i < arenas; i++)
        if ((size_t)((const char *)p - arena[i].start) < arena[i].size)
            return (size_t)p & 15 ? 0 : ((const struct chunk *)p - 1)->size;
    return 0;
}
void *aligned_malloc(size_t align, size_t n) {
    if (align <= 16) return malloc(n);
    char *p = malloc(n + align + 32);
    if (!p) return 0;
    char *q = (char *)(((size_t)p + 32 + align - 1) & ~(align - 1));
    os_unfair_lock_lock(&heap_lock);
    struct chunk *front = (struct chunk *)p - 1, *c = (struct chunk *)q - 1;
    c->size = front->size - (q - p);
    front->size = q - p - 16;
    release(p);                                                 /* give back the part before */
    os_unfair_lock_unlock(&heap_lock);
    return q;
}
int posix_memalign(void **out, size_t align, size_t n) {
    void *p = aligned_malloc(align, n);
    if (!p) return 12;
    *out = p;
    return 0;
}
void *reallocf(void *p, size_t n) {
    void *q = realloc(p, n);
    if (!q) free(p);
    return q;
}
static struct { void *reserved; } default_zone;
void *malloc_default_zone(void) { return &default_zone; }

char *strdup(const char *s) {
    char *d = malloc(strlen(s) + 1);
    return d ? strcpy(d, s) : 0;
}

/* ---- output ---- */
struct out { char *buf; size_t room, used, total; int fd; };
static void put(struct out *o, char c) {
    o->total++;
    if (o->fd >= 0) {
        o->buf[o->used++] = c;
        if (o->used == o->room) { write(o->fd, o->buf, o->used); o->used = 0; }
    } else if (o->used + 1 < o->room) o->buf[o->used++] = c;
}
/* %d %i %u %x %X %p %s %c %% with - 0 width precision l ll z */
static void format(struct out *o, const char *f, va_list ap) {
    for (; *f; f++) {
        if (*f != '%') { put(o, *f); continue; }
        int left = 0, zero = 0, width = 0, precision = -1, wide = 0;
        for (f++; *f == '-' || *f == '0'; f++) *f == '-' ? (left = 1) : (zero = 1);
        if (*f == '*') { width = va_arg(ap, int); f++; if (width < 0) left = 1, width = -width; }
        while (*f >= '0' && *f <= '9') width = width * 10 + *f++ - '0';
        if (*f == '.') {
            precision = 0;
            if (*++f == '*') { precision = va_arg(ap, int); f++; }
            while (*f >= '0' && *f <= '9') precision = precision * 10 + *f++ - '0';
        }
        while (*f == 'l' || *f == 'z') wide = 1, f++;
        if (!*f) break;
        char digits[24], one[2] = { 0, 0 };
        const char *text = digits, *prefix = "";
        int length = 0;
        if (*f == 's') {
            text = va_arg(ap, const char *);
            if (!text) text = "(null)";
            while ((precision < 0 || length < precision) && text[length]) length++;
            zero = 0;
        } else if (*f == 'd' || *f == 'i' || *f == 'u' || *f == 'x' || *f == 'X' || *f == 'p') {
            unsigned long v;
            unsigned base = (*f == 'x' || *f == 'X' || *f == 'p') ? 16 : 10;
            if (*f == 'p') v = (unsigned long)va_arg(ap, void *), prefix = "0x";
            else if (*f == 'd' || *f == 'i') {
                long s = wide ? va_arg(ap, long) : va_arg(ap, int);
                v = s;
                if (s < 0) v = -(unsigned long)s, prefix = "-";
            } else v = wide ? va_arg(ap, unsigned long) : va_arg(ap, unsigned);
            char *end = digits + sizeof digits, *p = end;
            do { *--p = (*f == 'X' ? "0123456789ABCDEF" : "0123456789abcdef")[v % base]; v /= base; } while (v);
            text = p;
            length = end - p;
        } else {
            one[0] = *f == 'c' ? (char)va_arg(ap, int) : *f;
            text = one;
            length = 1;
            zero = 0;
        }
        int pad = width - length - (int)strlen(prefix);
        if (!left && !zero) while (pad-- > 0) put(o, ' ');
        while (*prefix) put(o, *prefix++);
        if (!left && zero) while (pad-- > 0) put(o, '0');
        for (int i = 0; i < length; i++) put(o, text[i]);
        if (left) while (pad-- > 0) put(o, ' ');
    }
}
static int to_fd(int fd, const char *f, va_list ap) {
    char buf[256];
    struct out o = { buf, sizeof buf, 0, 0, fd };
    format(&o, f, ap);
    if (o.used) write(fd, buf, o.used);
    return o.total;
}
int vsnprintf(char *s, size_t n, const char *f, va_list ap) {
    struct out o = { s, n, 0, 0, -1 };
    format(&o, f, ap);
    if (n) s[o.used] = 0;
    return o.total;
}
int snprintf(char *s, size_t n, const char *f, ...) {
    va_list ap; va_start(ap, f);
    int r = vsnprintf(s, n, f, ap);
    va_end(ap);
    return r;
}
int sprintf(char *s, const char *f, ...) {
    va_list ap; va_start(ap, f);
    int r = vsnprintf(s, -1UL >> 1, f, ap);
    va_end(ap);
    return r;
}
int vprintf(const char *f, va_list ap) { return to_fd(1, f, ap); }
int printf(const char *f, ...) {
    va_list ap; va_start(ap, f);
    int r = to_fd(1, f, ap);
    va_end(ap);
    return r;
}

/* Mac headers call stdout and stderr __stdoutp and __stderrp. Ours are unbuffered */
typedef struct { int fd; } FILE;
static FILE streams[3] = { { 0 }, { 1 }, { 2 } };
FILE *__stdinp = &streams[0], *__stdoutp = &streams[1], *__stderrp = &streams[2];
int fprintf(FILE *s, const char *f, ...) {
    va_list ap; va_start(ap, f);
    int r = to_fd(s->fd, f, ap);
    va_end(ap);
    return r;
}
int fputs(const char *t, FILE *s) { write(s->fd, t, strlen(t)); return 0; }
size_t fwrite(const void *p, size_t a, size_t b, FILE *s) { write(s->fd, p, a * b); return b; }
int fputc(int c, FILE *s) { char x = c; write(s->fd, &x, 1); return (unsigned char)x; }
int putchar(int c) { return fputc(c, __stdoutp); }
int fflush(FILE *s) { (void)s; return 0; }
int puts(const char *s) {
    write(1, s, strlen(s));
    write(1, "\n", 1);
    return 0;
}

/* ---- checked versions that Apple's compiler emits ---- */
unsigned long __stack_chk_guard = 0x595e9fbd94fda700UL;          /* test value, not random */
void __stack_chk_fail(void) { puts("stack overflow detected"); abort(); }
static void check(size_t n, size_t size) { if (n > size) { puts("buffer overflow detected"); abort(); } }
void *__memcpy_chk(void *d, const void *s, size_t n, size_t size) { check(n, size); return memcpy(d, s, n); }
void *__memmove_chk(void *d, const void *s, size_t n, size_t size) { check(n, size); return memmove(d, s, n); }
void *__memset_chk(void *d, int c, size_t n, size_t size) { check(n, size); return memset(d, c, n); }
char *__strcpy_chk(char *d, const char *s, size_t size) { check(strlen(s) + 1, size); return strcpy(d, s); }
char *__strcat_chk(char *d, const char *s, size_t size) { check(strlen(d) + strlen(s) + 1, size); return strcat(d, s); }
char *__strncpy_chk(char *d, const char *s, size_t n, size_t size) { check(n, size); return strncpy(d, s, n); }
int __snprintf_chk(char *s, size_t n, int flag, size_t size, const char *f, ...) {
    (void)flag; check(n, size);
    va_list ap; va_start(ap, f);
    int r = vsnprintf(s, n, f, ap);
    va_end(ap);
    return r;
}
int __sprintf_chk(char *s, int flag, size_t size, const char *f, ...) {
    (void)flag;
    va_list ap; va_start(ap, f);
    int r = vsnprintf(s, size, f, ap);
    va_end(ap);
    check((size_t)r + 1, size);
    return r;
}

/* Mac programs refer to this for lazy binding. Our dyld binds everything first, so it never runs */
void stub_binder(void) __asm__("dyld_stub_binder");
void stub_binder(void) { _exit(126); }
