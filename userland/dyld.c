/* DarwinX dyld: loads the libraries a program asks for, connects the symbols, calls main.
 * The kernel enters here with: sp[0] = the program's mach_header, sp[1] = argc, sp[2..] = argv
 * Not supported yet: chained fixups, libraries that need other libraries, initializers.
 * No global variables: dyld is one read-only segment. */
#include "sys.h"
typedef unsigned char u8;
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

#define MAX_SEGMENTS 16
#define MAX_LIBRARIES 16

struct segment { u64 vmaddr, vmsize, fileoff, filesize; u32 prot; };
struct image {
    const u8 *header;
    long slide;
    struct segment seg[MAX_SEGMENTS];
    int count;
    const u8 *linkedit;                 /* add a file offset to this to get the address */
    const u32 *info, *symtab;           /* LC_DYLD_INFO and LC_SYMTAB */
};

static void stop(const char *why, const char *what) {
    say("dyld: ");
    say(why);
    say(what);
    say("\n");
    sys3(SYS_EXIT, 127, 0, 0);
}

static int same(const char *a, const char *b) {
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}

static const u8 *next_command(const u8 *c) { return c + ((const u32 *)c)[1]; }

/* read the load commands. header must already be in memory */
static void parse(struct image *im, const u8 *header) {
    if (*(const u32 *)header != 0xfeedfacf) stop("not a 64-bit Mach-O", "");
    u32 ncmds = ((const u32 *)header)[4];
    u64 text = 0, le_addr = 0, le_off = 0;
    im->header = header;
    im->count = 0;
    im->info = im->symtab = 0;
    const u8 *c = header + 32;
    for (u32 i = 0; i < ncmds; i++, c = next_command(c)) {
        u32 cmd = *(const u32 *)c;
        if (cmd == 0x19) {                                             /* LC_SEGMENT_64 */
            const char *name = (const char *)c + 8;
            const u64 *v = (const u64 *)(c + 24);
            if (im->count == MAX_SEGMENTS) stop("too many segments", "");
            struct segment *s = &im->seg[im->count++];
            s->vmaddr = v[0], s->vmsize = v[1], s->fileoff = v[2], s->filesize = v[3];
            s->prot = *(const u32 *)(c + 60);
            if (s->fileoff == 0 && s->filesize) text = s->vmaddr;
            if (same(name, "__LINKEDIT")) le_addr = s->vmaddr, le_off = s->fileoff;
        }
        if (cmd == 0x22 || cmd == 0x80000022) im->info = (const u32 *)c;
        if (cmd == 0x2) im->symtab = (const u32 *)c;
        if (cmd == 0x80000034) stop("chained fixups are not supported yet", "");
    }
    im->slide = (long)header - (long)text;
    im->linkedit = (const u8 *)(le_addr + im->slide - le_off);
}

static const u8 *load(const char *path) {
    u64 first[512];                                                    /* header and load commands */
    long fd = sys3(SYS_OPEN, (long)path, 0, 0);
    if (fd < 0) stop("library not loaded: ", path);
    if (sys6(SYS_PREAD, fd, (long)first, sizeof first, 0, 0, 0) < 32) stop("cannot read ", path);
    const u8 *h = (const u8 *)first;
    if (first[0] == 0 || *(const u32 *)h != 0xfeedfacf || ((const u32 *)h)[5] > sizeof first - 32)
        stop("bad library: ", path);

    u64 end = 0;
    u32 ncmds = ((const u32 *)h)[4];
    const u8 *c = h + 32;
    for (u32 i = 0; i < ncmds; i++, c = next_command(c))
        if (*(const u32 *)c == 0x19) {
            const u64 *v = (const u64 *)(c + 24);
            if (v[0] + v[1] > end) end = v[0] + v[1];
        }
    /* reserve one block, then map each segment of the file into it (a dylib starts at address 0) */
    long base = sys6(SYS_MMAP, 0, end, 3, MAP_PRIVATE_ | MAP_ANON_, -1, 0);
    if (base == -1) stop("no memory for ", path);
    c = h + 32;
    for (u32 i = 0; i < ncmds; i++, c = next_command(c)) {
        if (*(const u32 *)c != 0x19) continue;
        const u64 *v = (const u64 *)(c + 24);                          /* vmaddr vmsize fileoff filesize */
        u32 prot = *(const u32 *)(c + 60);
        if (!v[3]) continue;
        if (sys6(SYS_MMAP, base + v[0], v[3], prot, MAP_PRIVATE_ | MAP_FIXED_, fd, v[2]) == -1)
            stop("cannot map ", path);
        if ((prot & 2) && v[1] > v[3])                                 /* clear what follows the file data */
            for (u64 a = v[3]; a < v[1] && (a & 4095); a++) ((u8 *)(base + v[0]))[a] = 0;
    }
    sys3(SYS_CLOSE, fd, 0, 0);
    return (const u8 *)base;
}

static u64 uleb(const u8 **p) {
    u64 r = 0;
    int shift = 0;
    u8 b;
    do { b = *(*p)++; r |= (u64)(b & 0x7f) << shift; shift += 7; } while (b & 0x80);
    return r;
}

static u64 *slot(struct image *im, int seg, u64 off) {
    if (seg >= im->count || off + 8 > im->seg[seg].vmsize) stop("bad fixup address", "");
    return (u64 *)(im->seg[seg].vmaddr + im->slide + off);
}

/* add the slide to every pointer stored in the image */
static void rebase(struct image *im) {
    if (!im->info) return;
    const u8 *p = im->linkedit + im->info[2], *end = p + im->info[3];
    int seg = 0;
    u64 off = 0;
    while (p < end) {
        u8 op = *p & 0xf0, imm = *p & 0x0f;
        p++;
        u64 count = 0, skip = 0;
        if (op == 0x00) break;
        else if (op == 0x10) continue;                                 /* type: pointers only */
        else if (op == 0x20) seg = imm, off = uleb(&p);
        else if (op == 0x30) off += uleb(&p);
        else if (op == 0x40) off += imm * 8;
        else if (op == 0x50) count = imm;
        else if (op == 0x60) count = uleb(&p);
        else if (op == 0x70) count = 1, skip = uleb(&p);
        else if (op == 0x80) count = uleb(&p), skip = uleb(&p);
        else stop("unknown rebase opcode", "");
        for (; count; count--, off += 8 + skip) *slot(im, seg, off) += im->slide;
    }
}

static u64 lookup(struct image *lib, int libs, const char *name) {
    for (int i = 0; i < libs; i++) {
        const u32 *st = lib[i].symtab;                                 /* symoff nsyms stroff */
        if (!st) continue;
        const u8 *sym = lib[i].linkedit + st[2];
        const char *strings = (const char *)lib[i].linkedit + st[4];
        for (u32 n = 0; n < st[3]; n++, sym += 16) {
            u8 type = sym[4];
            if ((type & 0xe0) || !(type & 0x01) || (type & 0x0e) != 0x0e) continue;
            if (same(strings + *(const u32 *)sym, name)) return *(const u64 *)(sym + 8) + lib[i].slide;
        }
    }
    stop("symbol not found: ", name);
    return 0;
}

/* write library addresses into the program. lazy symbols are bound at once too */
static void bind(struct image *im, struct image *lib, int libs, u32 start, u32 size, int lazy) {
    const u8 *p = im->linkedit + start, *end = p + size;
    const char *name = "";
    int seg = 0;
    u64 off = 0, addend = 0;
    while (p < end) {
        u8 op = *p & 0xf0, imm = *p & 0x0f;
        p++;
        u64 count = 0, skip = 0;
        if (op == 0x00) { if (lazy) continue; break; }
        else if (op == 0x10 || op == 0x30 || op == 0x50) continue;     /* library number, type */
        else if (op == 0x20) uleb(&p);
        else if (op == 0x40) { name = (const char *)p; while (*p++) {} }
        else if (op == 0x60) {                                         /* signed addend */
            const u8 *q = p;
            u64 v = uleb(&p);
            int bits = 7 * (int)(p - q);
            if (bits < 64 && (p[-1] & 0x40)) v |= ~0UL << bits;
            addend = v;
        }
        else if (op == 0x70) seg = imm, off = uleb(&p);
        else if (op == 0x80) off += uleb(&p);
        else if (op == 0x90) count = 1;
        else if (op == 0xa0) count = 1, skip = uleb(&p);
        else if (op == 0xb0) count = 1, skip = imm * 8;
        else if (op == 0xc0) count = uleb(&p), skip = uleb(&p);
        else stop("unknown bind opcode", "");
        for (; count; count--, off += 8 + skip) *slot(im, seg, off) = lookup(lib, libs, name) + addend;
    }
}

void dyld_main(u64 *sp) {
    const u8 *header = (const u8 *)sp[0];
    int argc = (int)sp[1];
    char **argv = (char **)&sp[2];

    struct image program, lib[MAX_LIBRARIES];
    int libs = 0;
    parse(&program, header);

    u64 entry = 0;
    u32 ncmds = ((const u32 *)header)[4];
    const u8 *c = header + 32;
    for (u32 i = 0; i < ncmds; i++, c = next_command(c)) {
        u32 cmd = *(const u32 *)c;
        if (cmd == 0x80000028) entry = *(const u64 *)(c + 8);          /* LC_MAIN */
        if (cmd == 0xc || cmd == 0x80000018) {                         /* LC_LOAD_DYLIB */
            const char *path = (const char *)c + ((const u32 *)c)[2];
            if (libs == MAX_LIBRARIES) stop("too many libraries", "");
            parse(&lib[libs], load(path));
            const u8 *d = lib[libs].header + 32;
            for (u32 n = ((const u32 *)lib[libs].header)[4]; n; n--, d = next_command(d))
                if (*(const u32 *)d == 0xc) stop("a library needs another library: ", path);
            libs++;
        }
    }
    if (!entry) stop("no LC_MAIN", "");

    for (int i = 0; i < libs; i++) rebase(&lib[i]);
    rebase(&program);
    if (program.info) {
        bind(&program, lib, libs, program.info[4], program.info[5], 0);    /* bind */
        bind(&program, lib, libs, program.info[8], program.info[9], 1);    /* lazy bind */
    }

    int (*start)(int, char **, char **) = (int (*)(int, char **, char **))(header + entry);
    sys3(SYS_EXIT, start(argc, argv, argv + argc + 1), 0, 0);
}
