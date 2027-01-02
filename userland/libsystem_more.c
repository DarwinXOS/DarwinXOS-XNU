/* more of libSystem, added for libobjc */
#include "sys.h"
typedef unsigned long size_t;
typedef unsigned long u64;
typedef __builtin_va_list va_list;
extern void *malloc(size_t), *memcpy(void *, const void *, size_t);
extern size_t strlen(const char *);
extern int vsnprintf(char *, size_t, const char *, va_list), printf(const char *, ...);
extern void exit(int), _exit(int);
extern int sched_yield(void);

void _Exit(int code) { _exit(code); }
char *__progname = "program";
static int error_number;                                    /* one for the whole process for now */
int *__error(void) { return &error_number; }
static char *empty_environment[] = { 0 };
static char **environment = empty_environment;
char ***_NSGetEnviron(void) { return &environment; }
extern int strncmp(const char *, const char *, size_t);
static char *find_variable(const char *name, int *at) {
    size_t n = strlen(name);
    for (int i = 0; environment[i]; i++)
        if (!strncmp(environment[i], name, n) && environment[i][n] == '=') { if (at) *at = i; return environment[i] + n + 1; }
    return 0;
}
char *getenv(const char *name) { return find_variable(name, 0); }
/* replaced entries are not freed: a program may still hold the old value */
int setenv(const char *name, const char *value, int overwrite) {
    int at = 0, count = 0;
    if (!*name) return -1;
    if (find_variable(name, &at)) { if (!overwrite) return 0; }
    else {
        while (environment[count]) count++;
        char **bigger = malloc((count + 2) * sizeof *bigger);
        if (!bigger) return -1;
        memcpy(bigger, environment, count * sizeof *bigger);
        bigger[count + 1] = 0, environment = bigger, at = count;
    }
    size_t n = strlen(name), v = strlen(value);
    char *entry = malloc(n + v + 2);
    if (!entry) return -1;
    memcpy(entry, name, n), entry[n] = '=', memcpy(entry + n + 1, value, v + 1);
    environment[at] = entry;
    return 0;
}
int unsetenv(const char *name) {
    int at;
    while (find_variable(name, &at))
        for (; environment[at]; at++) environment[at] = environment[at + 1];
    return 0;
}

/* ---- strings ---- */
size_t strlcpy(char *d, const char *s, size_t n) {
    size_t length = strlen(s);
    if (n) { size_t c = length < n ? length : n - 1; memcpy(d, s, c); d[c] = 0; }
    return length;
}
static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
int strncasecmp(const char *a, const char *b, size_t n) {
    for (; n; n--, a++, b++) {
        int x = lower((unsigned char)*a), y = lower((unsigned char)*b);
        if (x != y || !x) return x - y;
    }
    return 0;
}
int strcasecmp(const char *a, const char *b) { return strncasecmp(a, b, -1); }
size_t strspn(const char *s, const char *set) {
    size_t n = 0;
    for (; s[n]; n++) {
        const char *p = set;
        while (*p && *p != s[n]) p++;
        if (!*p) break;
    }
    return n;
}
size_t strcspn(const char *s, const char *set) {
    size_t n = 0;
    for (; s[n]; n++)
        for (const char *p = set; *p; p++)
            if (*p == s[n]) return n;
    return n;
}
char *strerror(int number) { (void)number; return "error"; }
unsigned long long strtoull(const char *s, char **end, int base) {
    unsigned long long v = 0;
    while (*s == ' ') s++;
    int negative = *s == '-';
    if (*s == '-' || *s == '+') s++;
    if ((!base || base == 16) && s[0] == '0' && lower(s[1]) == 'x') s += 2, base = 16;
    if (!base) base = *s == '0' ? 8 : 10;
    for (;; s++) {
        int c = lower((unsigned char)*s);
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : 99;
        if (d >= base) break;
        v = v * base + d;
    }
    if (end) *end = (char *)s;
    return negative ? -v : v;
}
unsigned long strtoul(const char *s, char **end, int base) { return strtoull(s, end, base); }
long strtol(const char *s, char **end, int base) { return strtoull(s, end, base); }
int vasprintf(char **out, const char *format, va_list ap) {
    va_list again;
    __builtin_va_copy(again, ap);
    int n = vsnprintf(0, 0, format, ap);
    *out = malloc(n + 1);
    if (*out) vsnprintf(*out, n + 1, format, again);
    __builtin_va_end(again);
    return *out ? n : -1;
}
int asprintf(char **out, const char *format, ...) {
    va_list ap;
    __builtin_va_start(ap, format);
    int n = vasprintf(out, format, ap);
    __builtin_va_end(ap);
    return n;
}

/* ---- random numbers. TEST quality only: mixed from the processor's clock ---- */
void arc4random_buf(void *buffer, size_t n) {
    static u64 state;
    if (!state) state = __builtin_ia32_rdtsc() | 1;
    for (unsigned char *p = buffer; n--; ) {
        state ^= state << 13, state ^= state >> 7, state ^= state << 17;
        *p++ = state >> 24;
    }
}
unsigned arc4random(void) { unsigned v; arc4random_buf(&v, sizeof v); return v; }
unsigned arc4random_uniform(unsigned below) { return below ? arc4random() % below : 0; }

/* ---- Mach and files: only what libobjc touches ---- */
unsigned mach_task_self_ = 1;
int mach_port_deallocate(unsigned task, unsigned name) { (void)task, (void)name; return 0; }
char *mach_error_string(int error) { (void)error; return "mach error"; }
static int pages(u64 *address, u64 size) {
    long m = sys6(SYS_MMAP, 0, size, 3, MAP_PRIVATE_ | MAP_ANON_, -1, 0);
    if (m == -1) return 3;
    *address = m;
    return 0;
}
int vm_allocate(unsigned task, u64 *address, u64 size, int flags) { (void)task, (void)flags; return pages(address, size); }
int vm_deallocate(unsigned task, u64 address, u64 size) { (void)task, (void)address, (void)size; return 0; }
int vm_remap(void) { return 5; }
/* libobjc asks where other threads are before it frees old method caches. We cannot tell it yet,
 * so we name one thread we know nothing about: the old caches are then kept, which is safe */
int task_threads(unsigned task, unsigned **list, unsigned *count) {
    u64 a;
    (void)task;
    if (pages(&a, 4096)) return 5;
    *list = (unsigned *)a;
    (*list)[0] = ~0u;
    *count = 1;
    return 0;
}
int thread_get_state(void) { return 5; }

int fileno(int *stream) { return *stream; }
int getpid(void) { return 1; }
unsigned geteuid(void) { return 0; }
int issetugid(void) { return 0; }
int nanosleep(const void *wanted, void *left) { (void)wanted, (void)left; sched_yield(); return 0; }

void abort_with_reason(unsigned space, u64 code, const char *reason, u64 flags) {
    (void)space, (void)code, (void)flags;
    printf("abort: %s\n", reason ? reason : "no reason");
    exit(134);
}
void os_fault_with_payload(void) {}
int backtrace(void **out, int n) { (void)out, (void)n; return 0; }
char **backtrace_symbols(void *const *frames, int n) { (void)frames, (void)n; return 0; }
void backtrace_symbols_fd(void *const *frames, int n, int fd) { (void)frames, (void)n, (void)fd; }
const char *dispatch_queue_get_label(void *queue) { (void)queue; return ""; }

/* programs with cleanup code refer to this; it runs only while an exception travels up, which cannot happen yet */
void _Unwind_Resume(void *exception) { (void)exception; printf("exceptions are not supported yet\n"); exit(134); }

/* the program's name and environment, as it was started with them */
__attribute__((constructor)) static void set_name(int argc, char **argv, char **envp) {
    if (envp) environment = envp;
    if (argc < 1) return;
    __progname = argv[0];
    for (char *p = argv[0]; *p; p++) if (*p == '/') __progname = p + 1;
}
