/* DarwinX libSystem: our own small start, not Apple's. Add functions as programs need them. */
#include "sys.h"
typedef unsigned long size_t;

size_t strlen(const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    return n;
}
long write(int fd, const void *buf, size_t n) { return sys3(SYS_WRITE, fd, (long)buf, n); }
void _exit(int code) {
    sys3(SYS_EXIT, code, 0, 0);
    __builtin_unreachable();
}
void exit(int code) { _exit(code); }
int puts(const char *s) {
    write(1, s, strlen(s));
    write(1, "\n", 1);
    return 0;
}
/* Mac programs refer to this for lazy binding. Our dyld binds everything first, so it never runs */
void stub_binder(void) __asm__("dyld_stub_binder");
void stub_binder(void) { _exit(126); }
