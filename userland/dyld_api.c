/* The questions libobjc asks dyld. Our dyld has no writable data, so this lives in libSystem:
 * before any initializer runs, dyld hands over the list of loaded images. */
typedef unsigned long u64;
typedef unsigned int u32;
typedef unsigned char u8;

extern int strcmp(const char *, const char *), strncmp(const char *, const char *, unsigned long);

#define MAX_IMAGES 33
static const u8 *header_of[MAX_IMAGES];
static const char *path_of[MAX_IMAGES];
static const u8 *program;
static u32 images;

/* dyld calls this once: dependencies first, the program last */
void _dyld_register_images(const u8 *const *headers, const char *const *paths, u32 count) {
    images = count < MAX_IMAGES ? count : MAX_IMAGES;
    for (u32 i = 0; i < images; i++) header_of[i] = headers[i], path_of[i] = paths[i];
    program = images ? header_of[images - 1] : 0;
}

/* ---- sections and segments ---- */
static long slide_of(const u8 *header) {
    const u8 *c = header + 32;
    for (u32 n = ((const u32 *)header)[4]; n; n--, c += ((const u32 *)c)[1])
        if (*(const u32 *)c == 0x19) {
            const u64 *v = (const u64 *)(c + 24);
            if (v[2] == 0 && v[3]) return (long)header - (long)v[0];
        }
    return 0;
}
/* section == 0: the whole segment. segment == 0: any __DATA or __AUTH segment */
static u8 *find(const u8 *header, const char *segment, const char *section, u64 *size) {
    long slide = slide_of(header);
    const u8 *c = header + 32;
    for (u32 n = ((const u32 *)header)[4]; n; n--, c += ((const u32 *)c)[1]) {
        if (*(const u32 *)c != 0x19) continue;
        const char *name = (const char *)c + 8;
        if (segment ? strncmp(name, segment, 16) : strncmp(name, "__DATA", 6) && strncmp(name, "__AUTH", 6)) continue;
        if (!section) {
            *size = *(const u64 *)(c + 32);
            return (u8 *)(*(const u64 *)(c + 24) + slide);
        }
        const u8 *s = c + 72;
        for (u32 k = *(const u32 *)(c + 64); k; k--, s += 80)
            if (!strncmp((const char *)s, section, 16)) {
                *size = *(const u64 *)(s + 40);
                return (u8 *)(*(const u64 *)(s + 32) + slide);
            }
    }
    *size = 0;
    return 0;
}
u8 *getsectiondata(const u8 *header, const char *segment, const char *section, u64 *size) {
    return find(header, segment, section, size);
}
u8 *getsegmentdata(const u8 *header, const char *segment, u64 *size) { return find(header, segment, 0, size); }

struct section_result { void *buffer; u64 size; };
struct section_result _dyld_lookup_section_info(const u8 *header, void *unused, int kind) {
    static const char *const names[] = {                 /* kinds 6 and up are the Objective-C sections */
        "__objc_imageinfo", "__objc_selrefs", "__objc_msgrefs", "__objc_classrefs", "__objc_superrefs",
        "__objc_protorefs", "__objc_classlist", "__objc_nlclslist", "__objc_stublist", "__objc_catlist",
        "__objc_catlist2", "__objc_nlcatlist", "__objc_protolist", "__objc_fork_ok", "__objc_rawisa" };
    struct section_result r = { 0, 0 };
    (void)unused;
    if (kind >= 6 && kind < 6 + (int)(sizeof names / sizeof names[0]))
        r.buffer = find(header, 0, names[kind - 6], &r.size);
    return r;
}

/* ---- which image is this? ---- */
const u8 *_dyld_get_prog_image_header(void) { return program; }
static int image_containing(const void *address) {
    for (u32 i = 0; i < images; i++) {
        long slide = slide_of(header_of[i]);
        const u8 *c = header_of[i] + 32;
        for (u32 n = ((const u32 *)header_of[i])[4]; n; n--, c += ((const u32 *)c)[1]) {
            if (*(const u32 *)c != 0x19 || !strcmp((const char *)c + 8, "__PAGEZERO")) continue;
            const u64 *v = (const u64 *)(c + 24);
            if ((u64)address - (v[0] + slide) < v[1]) return i;
        }
    }
    return -1;
}
const u8 *dyld_image_header_containing_address(const void *a) {
    int i = image_containing(a);
    return i < 0 ? 0 : header_of[i];
}
const char *dyld_image_path_containing_address(const void *a) {
    int i = image_containing(a);
    return i < 0 ? 0 : path_of[i];
}

/* ---- telling libobjc about the images ---- */
struct mapped_info { const u8 *header; const char *path; void *sections; u32 flags; };
struct callbacks {
    u64 version;
    void (*mapped)(unsigned, const struct mapped_info *, void (^)(u32));
    void (*load)(const struct mapped_info *);
};
static void (*load_image)(const struct mapped_info *);
void _dyld_objc_register_callbacks(const struct callbacks *c) {
    struct mapped_info info[MAX_IMAGES];
    u32 count = 0;
    for (u32 i = images; i--; ) {                        /* the program first, as libobjc expects */
        u64 size;
        if (!find(header_of[i], 0, "__objc_imageinfo", &size)) continue;
        info[count++] = (struct mapped_info){ header_of[i], path_of[i], 0, 0 };
    }
    c->mapped(count, info, ^(u32 index) { (void)index; });   /* our data is always writable */
    load_image = c->load;
}
/* dyld calls this once _objc_init has returned: run the +load methods, dependencies first */
void _dyld_objc_run_loads(void) {
    for (u32 i = 0; load_image && i < images; i++) {
        u64 size;
        if (!find(header_of[i], 0, "__objc_imageinfo", &size)) continue;
        struct mapped_info info = { header_of[i], path_of[i], 0, 0 };
        load_image(&info);
    }
}

/* ---- there is no shared cache and no dlopen yet ---- */
int dyld_program_sdk_at_least(u64 version) { (void)version; return 1; }
u32 dyld_get_active_platform(void) { return 1; }                /* macOS */
int dyld_shared_cache_some_image_overridden(void) { return 1; }
int _dyld_is_memory_immutable(const void *a, u64 n) { (void)a, (void)n; return 0; }
const void *_dyld_get_shared_cache_range(u64 *size) { *size = 0; return 0; }
int _dyld_get_image_uuid(const u8 *h, u8 *uuid) { (void)h, (void)uuid; return 0; }
const u8 *_dyld_get_dlopen_image_header(void *handle) { (void)handle; return 0; }
const void *_dyld_for_objc_header_opt_ro(void) { return 0; }
const void *_dyld_for_objc_header_opt_rw(void) { return 0; }
const char *_dyld_get_objc_selector(const char *name) { (void)name; return 0; }
u32 _dyld_objc_class_count(void) { return 0; }
void _dyld_for_each_objc_class(const char *name, void *block) { (void)name, (void)block; }
void _dyld_for_each_objc_protocol(const char *name, void *block) { (void)name, (void)block; }
void *dlopen(const char *path, int mode) { (void)path, (void)mode; return 0; }
void *dlsym(void *handle, const char *name) { (void)handle, (void)name; return 0; }
char *dlerror(void) { return "dlopen is not supported yet"; }
int dladdr(const void *address, void *info) { (void)address, (void)info; return 0; }
