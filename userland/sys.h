/* raw XNU system calls: no libSystem. LINUX_TEST builds dyld for testing on Linux. */
#ifdef LINUX_TEST
#define SYS_EXIT  60
#define SYS_OPEN  2
#define SYS_CLOSE 3
#define SYS_WRITE 1
#define SYS_PREAD 17
#define SYS_MMAP  9
#define MAP_ANON_ 0x20
#else
#define SYS_EXIT  0x2000001
#define SYS_OPEN  0x2000005
#define SYS_CLOSE 0x2000006
#define SYS_WRITE 0x2000004
#define SYS_PREAD 0x2000099
#define SYS_MMAP  0x20000c5
#define MAP_ANON_ 0x1000
#endif
#define MAP_PRIVATE_ 0x02
#define MAP_FIXED_   0x10

/* returns -1 on any error */
static inline long sys6(long n, long a, long b, long c, long d, long e, long f) {
    long ret;
    unsigned char failed;
    register long r10 __asm__("r10") = d;
    register long r8 __asm__("r8") = e;
    register long r9 __asm__("r9") = f;
    __asm__ volatile("syscall; setc %1" : "=a"(ret), "=qm"(failed), "+d"(c), "+r"(r10), "+r"(r8), "+r"(r9)
                     : "a"(n), "D"(a), "S"(b) : "rcx", "r11", "memory", "cc");
#ifdef LINUX_TEST
    failed = (unsigned long)ret > -4096UL;
#endif
    return failed ? -1 : ret;
}
static inline long sys3(long n, long a, long b, long c) { return sys6(n, a, b, c, 0, 0, 0); }
static inline void say(const char *s) {
    long n = 0;
    while (s[n]) n++;
    sys3(SYS_WRITE, 1, (long)s, n);
}
