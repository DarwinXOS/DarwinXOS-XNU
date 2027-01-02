/* more of libSystem: what Apple's CoreFoundation and Foundation call while they start and in simple use.
 * Anything else they may call is a placeholder that stops with "missing: name" (see userland/darwin/build.py) */
typedef unsigned long size_t;
typedef unsigned long u64;
#include "sys.h"
extern void *malloc(size_t), free(void *), *memcpy(void *, const void *, size_t);
extern size_t strlen(const char *);
extern int sched_yield(void), snprintf(char *, size_t, const char *, ...);

unsigned getuid(void) { return 0; }
unsigned getgid(void) { return 0; }
unsigned getegid(void) { return 0; }

void *memchr(const void *s, int c, size_t n) {
    for (const unsigned char *p = s; n; p++, n--) if (*p == (unsigned char)c) return (void *)p;
    return 0;
}
char *strrchr(const char *s, int c) {
    const char *last = 0;
    do if (*s == (char)c) last = s; while (*s++);
    return (char *)last;
}
char *strpbrk(const char *s, const char *set) {
    for (; *s; s++) for (const char *p = set; *p; p++) if (*p == *s) return (char *)s;
    return 0;
}
size_t strnlen(const char *s, size_t n) { size_t i = 0; while (i < n && s[i]) i++; return i; }
size_t strlcat(char *d, const char *s, size_t n) {
    size_t a = strnlen(d, n), b = strlen(s);
    if (a < n) { size_t c = b < n - a ? b : n - a - 1; memcpy(d + a, s, c); d[a + c] = 0; }
    return a + b;
}
static void swap(char *a, char *b, size_t size) { while (size--) { char t = *a; *a++ = *b; *b++ = t; } }
static void sift(char *base, size_t at, size_t n, size_t size, int (*cmp)(const void *, const void *)) {
    for (size_t c; (c = 2 * at + 1) < n; at = c) {
        if (c + 1 < n && cmp(base + c * size, base + (c + 1) * size) < 0) c++;
        if (cmp(base + at * size, base + c * size) >= 0) return;
        swap(base + at * size, base + c * size, size);
    }
}
void qsort(void *v, size_t n, size_t size, int (*cmp)(const void *, const void *)) {
    char *base = v;
    for (size_t i = n / 2; i--; ) sift(base, i, n, size, cmp);
    while (n > 1) { n--; swap(base, base + n * size, size); sift(base, 0, n, size, cmp); }
}
void *bsearch(const void *key, const void *base, size_t n, size_t size, int (*cmp)(const void *, const void *)) {
    size_t low = 0;
    while (low < n) {
        size_t mid = low + (n - low) / 2;
        const char *p = (const char *)base + mid * size;
        int c = cmp(key, p);
        if (!c) return (void *)p;
        if (c < 0) n = mid; else low = mid + 1;
    }
    return 0;
}

/* ---- atomics and locks ---- */
int OSAtomicIncrement32(volatile int *p) { return __sync_add_and_fetch(p, 1); }
int OSAtomicDecrement32(volatile int *p) { return __sync_sub_and_fetch(p, 1); }
int OSAtomicDecrement32Barrier(volatile int *p) { return __sync_sub_and_fetch(p, 1); }
_Bool OSAtomicCompareAndSwapPtrBarrier(void *old, void *new, void *volatile *p) { return __sync_bool_compare_and_swap(p, old, new); }
void OSMemoryBarrier(void) { __sync_synchronize(); }
void OSSpinLockLock(volatile int *l) { while (__sync_lock_test_and_set(l, 1)) sched_yield(); }
void OSSpinLockUnlock(volatile int *l) { __sync_lock_release(l); }

/* ---- once ---- */
void dispatch_once_f(long *token, void *context, void (*function)(void *)) {
    if (__atomic_load_n(token, __ATOMIC_ACQUIRE) == ~0L) return;
    if (__sync_bool_compare_and_swap(token, 0, 1)) {
        function(context);
        __atomic_store_n(token, ~0L, __ATOMIC_RELEASE);
    } else while (__atomic_load_n(token, __ATOMIC_ACQUIRE) != ~0L) sched_yield();
}
struct block { void *isa; int flags, reserved; void (*invoke)(void *); };
void dispatch_once(long *token, void *block) { dispatch_once_f(token, block, ((struct block *)block)->invoke); }

/* ---- time. the processor's clock, taken as 1 tick = 1 ns ---- */
u64 mach_absolute_time(void) { return __builtin_ia32_rdtsc(); }
int mach_timebase_info(unsigned *info) { info[0] = 1; info[1] = 1; return 0; }

/* ---- character classes: ASCII only ---- */
static unsigned classes(int c) {
    unsigned m = 0;
    int upper = c >= 'A' && c <= 'Z', low = c >= 'a' && c <= 'z', digit = c >= '0' && c <= '9';
    if (upper || low) m |= 0x100;
    if (c < 32 || c == 127) m |= 0x200;
    if (digit) m |= 0x400;
    if (c > 32 && c < 127) m |= 0x800;
    if (low) m |= 0x1000;
    if (c > 32 && c < 127 && !upper && !low && !digit) m |= 0x2000;
    if (c == ' ' || (c >= 9 && c <= 13)) m |= 0x4000;
    if (upper) m |= 0x8000;
    if (digit || ((c | 32) >= 'a' && (c | 32) <= 'f')) m |= 0x10000;
    if (c == ' ' || c == '\t') m |= 0x20000;
    if (c >= 32 && c < 127) m |= 0x40000;
    return m;
}
struct { char magic[8], encoding[32]; void *sgetrune, *sputrune; int invalid; unsigned type[256]; int lower[256], upper[256]; char rest[512]; } _DefaultRuneLocale;
__attribute__((constructor)) static void fill_runes(void) {
    for (int c = 0; c < 256; c++) {
        _DefaultRuneLocale.type[c] = c < 128 ? classes(c) : 0;
        _DefaultRuneLocale.lower[c] = c >= 'A' && c <= 'Z' ? c + 32 : c;
        _DefaultRuneLocale.upper[c] = c >= 'a' && c <= 'z' ? c - 32 : c;
    }
}
int __maskrune(int c, unsigned long mask) { return c >= 0 && c < 128 ? classes(c) & mask : 0; }
int __tolower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
int __toupper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }

/* ---- threads. (this file is linked after pthread.o, so the first thread is set up before note_first) ---- */
extern void *pthread_self(void);
static void *first_thread;
__attribute__((constructor)) static void note_first(void) { first_thread = pthread_self(); }
int pthread_atfork(void (*a)(void), void (*b)(void), void (*c)(void)) { return 0; }   /* no fork yet */
int pthread_main_np(void) { return pthread_self() == first_thread; }
void *pthread_main_thread_np(void) { return first_thread; }
int pthread_equal(void *a, void *b) { return a == b; }
int pthread_threadid_np(void *t, u64 *id) { *id = (u64)(t ? t : pthread_self()); return 0; }
int atexit(void (*f)(void)) { (void)f; return 0; }            /* NOT run at exit yet */
long atol(const char *s) { extern long strtol(const char *, char **, int); return strtol(s, 0, 10); }

/* ---- the program's arguments ---- */
static int argument_count; static char **arguments;
__attribute__((constructor)) static void note_arguments(int argc, char **argv) { argument_count = argc; arguments = argv; }
int *_NSGetArgc(void) { return &argument_count; }
char ***_NSGetArgv(void) { return &arguments; }
int _NSGetExecutablePath(char *out, unsigned *size) {
    const char *p = arguments && arguments[0] ? arguments[0] : "/";
    unsigned n = strlen(p) + 1;
    if (*size < n) { *size = n; return -1; }
    memcpy(out, p, n);
    return 0;
}

/* ---- malloc zones: one heap ---- */
extern void *realloc(void *, size_t), *calloc(size_t, size_t), *malloc_default_zone(void), *aligned_malloc(size_t, size_t);
void *malloc_zone_malloc(void *z, size_t n) { return malloc(n); }
void *malloc_zone_calloc(void *z, size_t a, size_t b) { return calloc(a, b); }
void *malloc_zone_realloc(void *z, void *p, size_t n) { return realloc(p, n); }
void *malloc_zone_memalign(void *z, size_t a, size_t n) { return aligned_malloc(a, n); }
void malloc_zone_free(void *z, void *p) { free(p); }
void *malloc_zone_from_ptr(const void *p) { return malloc_default_zone(); }
void *malloc_create_zone(size_t start, unsigned flags) { return malloc_default_zone(); }
void malloc_set_zone_name(void *z, const char *name) {}
const char *malloc_get_zone_name(void *z) { return "default"; }
size_t malloc_good_size(size_t n) { return (n + 15) & ~15UL; }

/* ---- images: nothing is ever unloaded ---- */
void _dyld_register_func_for_remove_image(void *f) {}
unsigned dyld_get_program_sdk_version(void) { return 0x000a0f00; }

/* ---- thread attributes: accepted and ignored ---- */
int pthread_attr_init(void *a) { return 0; }
int pthread_attr_destroy(void *a) { return 0; }
int pthread_attr_setdetachstate(void *a, int s) { return 0; }
int pthread_attr_setscope(void *a, int s) { return 0; }
int pthread_attr_setstacksize(void *a, size_t n) { return 0; }
int pthread_attr_getstacksize(void *a, size_t *n) { *n = 512 * 1024; return 0; }
int pthread_attr_set_qos_class_np(void *a, unsigned c, int p) { return 0; }

/* ---- "in this locale" variants: there is only the C locale ---- */
typedef __builtin_va_list va_list;
extern int vsnprintf(char *, size_t, const char *, va_list), strncasecmp(const char *, const char *, size_t);
extern long strtol(const char *, char **, int);
extern unsigned long strtoul(const char *, char **, int);
int snprintf_l(char *s, size_t n, void *locale, const char *f, ...) {
    va_list ap; __builtin_va_start(ap, f);
    int r = vsnprintf(s, n, f, ap);
    __builtin_va_end(ap);
    return r;
}
int strncasecmp_l(const char *a, const char *b, size_t n, void *l) { return strncasecmp(a, b, n); }
long strtol_l(const char *s, char **e, int b, void *l) { return strtol(s, e, b); }
long long strtoll_l(const char *s, char **e, int b, void *l) { return strtol(s, e, b); }
long long strtoll(const char *s, char **e, int b) { return strtol(s, e, b); }
unsigned long strtoul_l(const char *s, char **e, int b, void *l) { return strtoul(s, e, b); }

/* ---- the program's name ---- */
extern char *__progname;
const char *getprogname(void) { return __progname; }

/* ---- the clock, and the date in it. No time zones yet: local time is UTC ---- */
#ifdef LINUX_TEST
#define SYS_GETTIMEOFDAY 96
#else
#define SYS_GETTIMEOFDAY 0x2000074
#endif
struct timeval { long seconds; int microseconds; int pad; };
int gettimeofday(struct timeval *t, void *zone) {
    t->microseconds = t->pad = 0;
    return sys6(SYS_GETTIMEOFDAY, (long)t, (long)zone, 0, 0, 0, 0) == -1 ? -1 : 0;
}
long time(long *out) {
    struct timeval t;
    long now = gettimeofday(&t, 0) ? -1 : t.seconds;
    if (out) *out = now;
    return now;
}
struct tm { int sec, min, hour, mday, mon, year, wday, yday, isdst; long gmtoff; char *zone; };
struct tm *localtime_r(const long *when, struct tm *out) {
    long s = *when % 86400, days = *when / 86400;
    if (s < 0) s += 86400, days--;
    out->sec = s % 60, out->min = s / 60 % 60, out->hour = s / 3600;
    out->wday = ((days + 4) % 7 + 7) % 7;                    /* 1 January 1970 was a Thursday */
    int year = 1970;
    for (;;) {
        int length = 365 + (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0));
        if (days >= length) days -= length, year++;
        else if (days < 0) year--, days += 365 + (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0));
        else break;
    }
    out->yday = days, out->year = year - 1900;
    int leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    static const int lengths[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int month = 0;
    while (days >= lengths[month] + (month == 1 && leap)) days -= lengths[month] + (month == 1 && leap), month++;
    out->mon = month, out->mday = days + 1;
    out->isdst = 0, out->gmtoff = 0, out->zone = "UTC";
    return out;
}
struct tm *localtime(const long *when) { static struct tm result; return localtime_r(when, &result); }
/* numbers only: %Y %y %m %d %H %M %S %j %F %T %z %Z %% */
size_t strftime(char *out, size_t size, const char *format, const struct tm *t) {
    size_t n = 0;
    for (const char *f = format; *f; f++) {
        char piece[32] = { *f, 0 };
        if (*f == '%' && f[1]) {
            int year = t->year + 1900;
            switch (*++f) {
                case 'Y': snprintf(piece, 32, "%d", year); break;
                case 'y': snprintf(piece, 32, "%02d", year % 100); break;
                case 'm': snprintf(piece, 32, "%02d", t->mon + 1); break;
                case 'd': snprintf(piece, 32, "%02d", t->mday); break;
                case 'H': snprintf(piece, 32, "%02d", t->hour); break;
                case 'M': snprintf(piece, 32, "%02d", t->min); break;
                case 'S': snprintf(piece, 32, "%02d", t->sec); break;
                case 'j': snprintf(piece, 32, "%03d", t->yday + 1); break;
                case 'F': snprintf(piece, 32, "%d-%02d-%02d", year, t->mon + 1, t->mday); break;
                case 'T': snprintf(piece, 32, "%02d:%02d:%02d", t->hour, t->min, t->sec); break;
                case 'z': memcpy(piece, "+0000", 6); break;
                case 'Z': memcpy(piece, "UTC", 4); break;
                case '%': piece[0] = '%', piece[1] = 0; break;
                default: piece[0] = '%', piece[1] = *f, piece[2] = 0;
            }
        }
        size_t length = strlen(piece);
        if (n + length >= size) return 0;
        memcpy(out + n, piece, length), n += length;
    }
    if (!size) return 0;
    out[n] = 0;
    return n;
}

/* ---- the standard folders, by macOS's numbers. "~" stands for the user's home ---- */
static const char *const folders[] = {                    /* NSSearchPathDirectory */
    0, "Applications", 0, 0, 0, "Library", 0, "Users", 0, "Documents", 0, 0, "Desktop", "Library/Caches",
    "Library/Application Support", "Downloads", 0, "Movies", "Music", "Pictures", 0, "Public", "Library/PreferencePanes"
};
/* the state holds the folder, the places still to name (user 1, this computer 2, system 8) and a mark */
unsigned NSStartSearchPathEnumeration(unsigned folder, unsigned places) {
    if (folder >= sizeof folders / sizeof *folders || !folders[folder]) return 0;
    return folder << 16 | (places & 11) | 0x100;
}
unsigned NSGetNextSearchPathEnumeration(unsigned state, char *path) {
    unsigned folder = state >> 16, places = state & 11;
    if (!places) return 0;
    unsigned place = places & -places;
    const char *name = folders[folder], *start = place == 1 ? "~/" : place == 2 ? "/" : "/System/";
    size_t a = strlen(start);
    memcpy(path, start, a), memcpy(path + a, name, strlen(name) + 1);
    return state & ~place;
}

/* ---- the one user. Programs still run as the administrator (number 0) ---- */
struct passwd {
    char *name, *password;
    unsigned uid, gid;
    long change;
    char *kind, *full_name, *home, *shell;
    long expire;
};
static struct passwd *the_user(unsigned uid, struct passwd *out) {
    *out = (struct passwd){ "darwinx", "*", uid, 20, 0, "", "DarwinX", "/Users/darwinx", "/bin/sh", 0 };
    return out;
}
static int knows(const char *name) { const char *us = "darwinx"; while (*us && *name == *us) us++, name++; return !*us && !*name; }
struct passwd *getpwuid(unsigned uid) { static struct passwd one; return uid == 0 || uid == 501 ? the_user(uid, &one) : 0; }
struct passwd *getpwnam(const char *name) { static struct passwd one; return knows(name) ? the_user(501, &one) : 0; }
/* the _r forms: our strings never move, so the caller's buffer is not needed */
int getpwuid_r(unsigned uid, struct passwd *out, char *buffer, size_t size, struct passwd **result) {
    *result = uid == 0 || uid == 501 ? the_user(uid, out) : 0;
    return 0;
}
int getpwnam_r(const char *name, struct passwd *out, char *buffer, size_t size, struct passwd **result) {
    *result = knows(name) ? the_user(501, out) : 0;
    return 0;
}

int flsl(long v) { return v ? 64 - __builtin_clzl(v) : 0; }
int fls(int v) { return v ? 32 - __builtin_clz(v) : 0; }

/* a thread never has an identity of its own: the answer is "no such thing", and the program's is used */
int pthread_getugid_np(unsigned *uid, unsigned *gid) { return 3 /* ESRCH */; }
