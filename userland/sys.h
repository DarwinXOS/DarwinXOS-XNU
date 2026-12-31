/* raw XNU system calls: no libSystem */
#ifndef SYS_WRITE
#define SYS_WRITE 0x2000004
#define SYS_EXIT  0x2000001
#endif
static inline long sys3(long n, long a, long b, long c) {
    long r;
    __asm__ volatile("syscall" : "=a"(r), "+d"(c) : "a"(n), "D"(a), "S"(b)
                     : "rcx", "r8", "r9", "r10", "r11", "memory", "cc");
    return r;
}
static inline void say(const char *s) {
    long n = 0;
    while (s[n]) n++;
    sys3(SYS_WRITE, 1, (long)s, n);
}
