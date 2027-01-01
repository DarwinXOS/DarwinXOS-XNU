/* What libobjc needs from the C++ runtime. Exceptions are not supported yet: throwing one stops the program. */
extern int puts(const char *);
extern void exit(int);
static __attribute__((noreturn)) void unsupported(const char *what) {
    puts(what);
    exit(134);
    __builtin_unreachable();
}
#define STOP(name, symbol, why) __attribute__((visibility("hidden"))) void name(void) __asm__(symbol); \
    void name(void) { unsupported(why); }
#define NOTE "objc: exceptions are not supported yet"
STOP(s1, "___cxa_throw", NOTE)            STOP(s2, "___cxa_rethrow", NOTE)
STOP(s3, "___cxa_begin_catch", NOTE)      STOP(s4, "___cxa_end_catch", NOTE)
STOP(s5, "___cxa_allocate_exception", NOTE) STOP(s6, "___cxa_free_exception", NOTE)
STOP(s7, "__Unwind_Resume", NOTE)         STOP(s8, "___gxx_personality_v0", NOTE)
STOP(s9, "__ZSt9terminatev", "objc: terminate")
STOP(s10, "__ZNSt11logic_errorC2EPKc", NOTE)
STOP(s11, "__ZNSt12length_errorD1Ev", NOTE)
STOP(s12, "__ZNSt20bad_array_new_lengthC1Ev", NOTE)
STOP(s13, "__ZNSt20bad_array_new_lengthD1Ev", NOTE)
STOP(s14, "__ZNSt9exceptionD2Ev", NOTE)
STOP(s15, "__ZNKSt9exception4whatEv", NOTE)
STOP(s16, "_swift_retain", "objc: Swift objects are not supported")
STOP(s17, "_swift_release", "objc: Swift objects are not supported")

/* nothing can be thrown, so nothing is ever found */
__attribute__((visibility("hidden"))) long nothing(void) __asm__("___cxa_current_exception_type");
long nothing(void) { return 0; }
__attribute__((visibility("hidden"))) long set_terminate(void) __asm__("__ZSt13set_terminatePFvvE");
long set_terminate(void) { return 0; }
#define NONE(name, symbol) __attribute__((visibility("hidden"))) long name(void) __asm__(symbol); long name(void) { return 0; }
NONE(u1, "__Unwind_GetCFA") NONE(u2, "__Unwind_GetIP") NONE(u3, "_unw_get_proc_info") NONE(u4, "_unw_get_reg")
NONE(u5, "_unw_getcontext") NONE(u6, "_unw_init_local") NONE(u7, "_unw_step")

/* the type records of C++ exception classes, referred to but never used */
__attribute__((visibility("hidden"))) void *vt1[8] __asm__("__ZTVN10__cxxabiv117__class_type_infoE");
__attribute__((visibility("hidden"))) void *vt2[8] __asm__("__ZTVN10__cxxabiv120__si_class_type_infoE");
__attribute__((visibility("hidden"))) void *vt3[8] __asm__("__ZTVSt12length_error");
