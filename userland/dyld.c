/* DarwinX dyld, step 1: start a dynamic program. It loads no libraries yet.
 * The kernel enters here with: sp[0] = the program's mach_header, sp[1] = argc, sp[2..] = argv */
#include "sys.h"
typedef unsigned int u32;
typedef unsigned long u64;

__asm__(".section .text.start,\"ax\"\n"
        ".globl _start\n"
        "_start:\n"
        "  mov %rsp, %rdi\n"
        "  and $-16, %rsp\n"
        "  call dyld_main\n"
        "  hlt\n"
        ".text\n");

static void stop(const char *why) {
    say("dyld: ");
    say(why);
    say("\n");
    sys3(SYS_EXIT, 127, 0, 0);
}

void dyld_main(u64 *sp) {
    const unsigned char *header = (const unsigned char *)sp[0];
    int argc = (int)sp[1];
    char **argv = (char **)&sp[2];
    if (*(const u32 *)header != 0xfeedfacf) stop("not a 64-bit program");

    u32 ncmds = *(const u32 *)(header + 16);
    const unsigned char *c = header + 32;
    u64 entry = 0;
    for (u32 i = 0; i < ncmds; i++) {
        u32 cmd = *(const u32 *)c, size = *(const u32 *)(c + 4);
        if (cmd == 0x80000028) entry = *(const u64 *)(c + 8);      /* LC_MAIN */
        if (cmd == 0xc) stop("libraries are not supported yet");   /* LC_LOAD_DYLIB */
        c += size;
    }
    if (!entry) stop("no LC_MAIN");

    say("dyld: starting program\n");
    int (*program)(int, char **) = (int (*)(int, char **))(header + entry);
    sys3(SYS_EXIT, program(argc, argv), 0, 0);
}
