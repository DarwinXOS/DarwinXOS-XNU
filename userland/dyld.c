/* DarwinX dyld: loads the libraries a program asks for, connects the symbols, calls main.
 * The kernel enters here with: sp[0] = the program's mach_header, sp[1] = argc, sp[2..] = argv
 * Handles classic and chained fixups, libraries that need libraries, and startup functions.
 * __thread variables are set up here and served by libSystem. Not supported yet: the shared cache, dlopen.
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
#define MAX_LIBRARIES 32

struct segment { u64 vmaddr, vmsize, fileoff, filesize; u32 prot; };
struct image {
    const u8 *header;
    long slide;
    struct segment seg[MAX_SEGMENTS];
    int count;
    const u8 *linkedit;                 /* add a file offset to this to get the address */
    const u32 *info, *symtab, *chains;  /* LC_DYLD_INFO, LC_SYMTAB, LC_DYLD_CHAINED_FIXUPS */
    const char *path;
    int initialized, listed;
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
    im->info = im->symtab = im->chains = 0;
    im->path = "";
    im->initialized = 0;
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
        if (cmd == 0x80000034) im->chains = (const u32 *)c;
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

static u64 lookup(struct image *lib, int libs, const char *name, int weak) {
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
    if (!weak) stop("symbol not found: ", name);
    return 0;
}

/* write library addresses into the program. lazy symbols are bound at once too */
static void bind(struct image *im, struct image *lib, int libs, u32 start, u32 size, int lazy) {
    const u8 *p = im->linkedit + start, *end = p + size;
    const char *name = "";
    int seg = 0;
    u64 off = 0, addend = 0;
    int weak = 0;
    while (p < end) {
        u8 op = *p & 0xf0, imm = *p & 0x0f;
        p++;
        u64 count = 0, skip = 0;
        if (op == 0x00) { if (lazy) continue; break; }
        else if (op == 0x10 || op == 0x30 || op == 0x50) continue;     /* library number, type */
        else if (op == 0x20) uleb(&p);
        else if (op == 0x40) { weak = imm & 1; name = (const char *)p; while (*p++) {} }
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
        for (; count; count--, off += 8 + skip) {
            u64 target = lookup(lib, libs, name, weak);
            *slot(im, seg, off) = target ? target + addend : 0;
        }
    }
}

/* newer programs: each pointer to fix says where the next one is */
static void chained(struct image *im, struct image *lib, int libs) {
    const u8 *data = im->linkedit + im->chains[2];
    const u32 *h = (const u32 *)data;          /* version starts imports symbols count format */
    const u8 *starts = data + h[1], *imports = data + h[2];
    const char *symbols = (const char *)data + h[3];
    u32 count = h[4], format = h[5];
    if (h[6]) stop("compressed symbol names are not supported", "");
    u32 segments = *(const u32 *)starts;
    for (u32 s = 0; s < segments; s++) {
        u32 offset = ((const u32 *)starts)[1 + s];
        if (!offset) continue;
        const u8 *seg = starts + offset;
        unsigned short page_size = *(const unsigned short *)(seg + 4);
        unsigned short kind = *(const unsigned short *)(seg + 6);
        u64 segment_offset = *(const u64 *)(seg + 8);
        unsigned short pages = *(const unsigned short *)(seg + 20);
        const unsigned short *first = (const unsigned short *)(seg + 22);
        if (kind != 2 && kind != 6) stop("unsupported pointer format", "");
        for (u32 page = 0; page < pages; page++) {
            if (first[page] == 0xffff) continue;
            u64 *p = (u64 *)(im->header + segment_offset + (u64)page * page_size + first[page]);
            for (;;) {
                u64 raw = *p, next = (raw >> 51) & 0xfff;
                if (raw >> 63) {                                    /* a symbol from a library */
                    u64 n = raw & 0xffffff, addend = (raw >> 24) & 0xff, entry;
                    const char *name = 0;
                    int weak = 0;
                    if (n >= count) stop("bad import number", "");
                    if (format == 1 || format == 2) {
                        const u32 *e = (const u32 *)imports + n * format;
                        entry = e[0];
                        weak = (entry >> 8) & 1;
                        name = symbols + (entry >> 9);
                        if (format == 2) addend += (long)(int)e[1];
                    } else if (format == 3) {
                        const u64 *e = (const u64 *)imports + n * 2;
                        weak = (e[0] >> 16) & 1;
                        name = symbols + (e[0] >> 32);
                        addend += e[1];
                    } else stop("unsupported import format", "");
                    u64 target = lookup(lib, libs, name, weak);
                    *p = target ? target + addend : 0;
                } else {                                            /* a pointer inside this image */
                    u64 target = raw & 0xfffffffffUL, high = (raw >> 36) & 0xff;
                    target += kind == 6 ? (u64)im->header : (u64)im->slide;
                    *p = target | high << 56;
                }
                if (!next) break;
                p = (u64 *)((u8 *)p + next * 4);
            }
        }
    }
}

static int is_dependency(u32 cmd) {             /* load, weak load, re-export */
    return cmd == 0xc || cmd == 0x80000018 || cmd == 0x8000001f;
}

/* load every library that im needs, unless it is already loaded */
static void load_dependencies(struct image *im, struct image *lib, int *libs) {
    const u8 *c = im->header + 32;
    for (u32 n = ((const u32 *)im->header)[4]; n; n--, c = next_command(c)) {
        if (!is_dependency(*(const u32 *)c)) continue;
        const char *path = (const char *)c + ((const u32 *)c)[2];
        int i = 0;
        while (i < *libs && !same(lib[i].path, path)) i++;
        if (i < *libs) continue;
        if (*libs == MAX_LIBRARIES) stop("too many libraries", "");
        parse(&lib[*libs], load(path));
        lib[(*libs)++].path = path;
    }
}

typedef void (*initializer)(int, char **, char **);

/* tell libSystem where an image's __thread variables and their starting values are */
static void thread_locals(struct image *im, struct image *lib, int libs) {
    u64 records = 0, count = 0, start = -1UL, initial_end = 0, end = 0;
    const u8 *c = im->header + 32;
    for (u32 n = ((const u32 *)im->header)[4]; n; n--, c = next_command(c)) {
        if (*(const u32 *)c != 0x19) continue;
        u32 sections = *(const u32 *)(c + 64);
        for (const u8 *s = c + 72; sections; sections--, s += 80) {
            u64 addr = *(const u64 *)(s + 32) + im->slide, size = *(const u64 *)(s + 40);
            u32 type = *(const u32 *)(s + 64) & 0xff;
            if (type == 0x13) records = addr, count = size / 24;   /* variables */
            if (type == 0x11 || type == 0x12) {                    /* starting values, zeros */
                if (addr < start) start = addr;
                if (addr + size > end) end = addr + size;
                if (type == 0x11 && addr + size > initial_end) initial_end = addr + size;
            }
        }
    }
    if (!count) return;
    void (*setup)(u64, u64, u64, u64, u64) =
        (void (*)(u64, u64, u64, u64, u64))lookup(lib, libs, "__tlv_setup", 0);
    setup(records, count, start, initial_end ? initial_end - start : 0, end - start);
}

/* the address of a library's symbol, or 0 */
static u64 find_in(struct image *im, const char *name) { return lookup(im, 1, name, 1); }

/* run the startup functions of an image, after those of the libraries it needs */
static void initialize(struct image *im, struct image *lib, int libs, int argc, char **argv) {
    if (im->initialized) return;
    im->initialized = 1;
    const u8 *c = im->header + 32;
    for (u32 n = ((const u32 *)im->header)[4]; n; n--, c = next_command(c)) {
        if (!is_dependency(*(const u32 *)c)) continue;
        const char *path = (const char *)c + ((const u32 *)c)[2];
        for (int i = 0; i < libs; i++)
            if (same(lib[i].path, path)) initialize(&lib[i], lib, libs, argc, argv);
    }
    /* libobjc starts itself: _objc_init runs its own constructors, so they must not run twice */
    void (*objc_init)(void) = (void (*)(void))find_in(im, "__objc_init");
    if (objc_init) {
        objc_init();
        void (*loads)(void) = (void (*)(void))lookup(lib, libs, "__dyld_objc_run_loads", 1);
        if (loads) loads();
        void (*blocks)(void) = (void (*)(void))find_in(im, "__objc_setup_blocks");
        if (blocks) blocks();
        return;
    }
    c = im->header + 32;
    for (u32 n = ((const u32 *)im->header)[4]; n; n--, c = next_command(c)) {
        if (*(const u32 *)c != 0x19) continue;
        u32 sections = *(const u32 *)(c + 64);
        for (const u8 *s = c + 72; sections; sections--, s += 80) {
            u64 addr = *(const u64 *)(s + 32) + im->slide, size = *(const u64 *)(s + 40);
            u32 type = *(const u32 *)(s + 64) & 0xff;
            if (type == 0x9)                                       /* pointers to functions */
                for (u64 i = 0; i < size / 8; i++)
                    ((initializer *)addr)[i](argc, argv, argv + argc + 1);
            if (type == 0x16)                                      /* offsets from the header */
                for (u64 i = 0; i < size / 4; i++)
                    ((initializer)(im->header + ((const u32 *)addr)[i]))(argc, argv, argv + argc + 1);
        }
    }
}

/* add a library to the list after the libraries it needs */
static void order(struct image *im, struct image *lib, int libs, const u8 **headers, const char **paths, u32 *count) {
    if (im->listed) return;
    im->listed = 1;
    const u8 *c = im->header + 32;
    for (u32 n = ((const u32 *)im->header)[4]; n; n--, c = next_command(c)) {
        if (!is_dependency(*(const u32 *)c)) continue;
        const char *path = (const char *)c + ((const u32 *)c)[2];
        for (int i = 0; i < libs; i++)
            if (same(lib[i].path, path)) order(&lib[i], lib, libs, headers, paths, count);
    }
    headers[*count] = im->header;
    paths[(*count)++] = im->path;
}

static void fix(struct image *im, struct image *lib, int libs) {
    if (im->chains) chained(im, lib, libs);
    else if (im->info) {
        rebase(im);
        bind(im, lib, libs, im->info[4], im->info[5], 0);          /* bind */
        bind(im, lib, libs, im->info[8], im->info[9], 1);          /* lazy bind */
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
    const u8 *c = header + 32;
    for (u32 n = ((const u32 *)header)[4]; n; n--, c = next_command(c))
        if (*(const u32 *)c == 0x80000028) entry = *(const u64 *)(c + 8);      /* LC_MAIN */
    if (!entry) stop("no LC_MAIN", "");

    load_dependencies(&program, lib, &libs);
    for (int i = 0; i < libs; i++) load_dependencies(&lib[i], lib, &libs);     /* libs grows */

    for (int i = 0; i < libs; i++) fix(&lib[i], lib, libs);
    fix(&program, lib, libs);
    for (int i = 0; i < libs; i++) thread_locals(&lib[i], lib, libs);
    thread_locals(&program, lib, libs);
    /* tell libSystem what is loaded, dependencies first and the program last */
    void (*note)(const u8 **, const char **, u32) =
        (void (*)(const u8 **, const char **, u32))lookup(lib, libs, "__dyld_register_images", 1);
    if (note) {
        const u8 *headers[MAX_LIBRARIES + 1];
        const char *paths[MAX_LIBRARIES + 1];
        u32 count = 0;
        for (int i = 0; i < libs; i++) lib[i].listed = 0;
        for (int i = 0; i < libs; i++) order(&lib[i], lib, libs, headers, paths, &count);
        headers[count] = header;
        paths[count++] = argc ? argv[0] : "";
        note(headers, paths, count);
    }
    initialize(&program, lib, libs, argc, argv);

    int (*start)(int, char **, char **) = (int (*)(int, char **, char **))(header + entry);
    int result = start(argc, argv, argv + argc + 1);
    sys3(SYS_EXIT, result, 0, 0);
}
