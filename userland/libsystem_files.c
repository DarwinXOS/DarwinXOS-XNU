/* files and folders: thin layers over XNU's own system calls.
 * These always use XNU's numbers and XNU's way of reporting errors, also in the Linux test build
 * (the test loader answers them the way XNU does). */
typedef unsigned long size_t;
typedef __builtin_va_list va_list;
extern int *__error(void);
extern void *malloc(size_t), free(void *), *memcpy(void *, const void *, size_t), *memmove(void *, const void *, size_t);
extern size_t strlen(const char *);
extern int strcmp(const char *, const char *);

/* returns the kernel's result, or -1 with errno set (XNU marks a failure with the carry flag) */
static long call(long number, long a, long b, long c, long d) {
    long result;
    unsigned char failed;
    register long r10 __asm__("r10") = d;
    __asm__ volatile("syscall; setc %1" : "=a"(result), "=qm"(failed), "+d"(c), "+r"(r10)
                     : "a"(0x2000000 | number), "D"(a), "S"(b) : "rcx", "r8", "r9", "r11", "memory", "cc");
    if (!failed) return result;
    *__error() = result;
    return -1;
}
#define P(x) ((long)(x))

long read(int fd, void *p, size_t n)                 { return call(3, fd, P(p), n, 0); }
long write(int fd, const void *p, size_t n)          { return call(4, fd, P(p), n, 0); }
int close(int fd)                                    { return call(6, fd, 0, 0, 0); }
int link(const char *a, const char *b)               { return call(9, P(a), P(b), 0, 0); }
int unlink(const char *p)                            { return call(10, P(p), 0, 0, 0); }
int chdir(const char *p)                             { return call(12, P(p), 0, 0, 0); }
int chmod(const char *p, int mode)                   { return call(15, P(p), mode, 0, 0); }
int chown(const char *p, unsigned u, unsigned g)     { return call(16, P(p), u, g, 0); }
int access(const char *p, int how)                   { return call(33, P(p), how, 0, 0); }
int dup(int fd)                                      { return call(41, fd, 0, 0, 0); }
int symlink(const char *to, const char *name)        { return call(57, P(to), P(name), 0, 0); }
long readlink(const char *p, char *out, size_t n)    { return call(58, P(p), P(out), n, 0); }
int umask(int mask)                                  { return call(60, mask, 0, 0, 0); }
int dup2(int from, int to)                           { return call(90, from, to, 0, 0); }
int fsync(int fd)                                    { return call(95, fd, 0, 0, 0); }
long writev(int fd, const void *pieces, int count)   { return call(121, fd, P(pieces), count, 0); }
int fchmod(int fd, int mode)                         { return call(124, fd, mode, 0, 0); }
int rename(const char *from, const char *to)         { return call(128, P(from), P(to), 0, 0); }
int mkdir(const char *p, int mode)                   { return call(136, P(p), mode, 0, 0); }
int rmdir(const char *p)                             { return call(137, P(p), 0, 0, 0); }
long pread(int fd, void *p, size_t n, long at)       { return call(153, fd, P(p), n, at); }
long pwrite(int fd, const void *p, size_t n, long at){ return call(154, fd, P(p), n, at); }
long lseek(int fd, long at, int whence)              { return call(199, fd, at, whence, 0); }
int truncate(const char *p, long n)                  { return call(200, P(p), n, 0, 0); }
int ftruncate(int fd, long n)                        { return call(201, fd, n, 0, 0); }

int open(const char *path, int flags, ...) {
    va_list ap;
    __builtin_va_start(ap, flags);
    int mode = flags & 0x200 /* O_CREAT */ ? __builtin_va_arg(ap, int) : 0;
    __builtin_va_end(ap);
    return call(5, P(path), flags, mode, 0);
}
int creat(const char *path, int mode) { return open(path, 0x601, mode); }
int fcntl(int fd, int command, ...) {
    va_list ap;
    __builtin_va_start(ap, command);
    long argument = __builtin_va_arg(ap, long);
    __builtin_va_end(ap);
    return call(92, fd, command, argument, 0);
}
int remove(const char *path) {
    if (!unlink(path)) return 0;
    return rmdir(path);
}

/* ---- information about files. Mac programs ask for the names ending in $INODE64 ---- */
int stat_(const char *p, void *out)  __asm__("_stat$INODE64");
int fstat_(int fd, void *out)        __asm__("_fstat$INODE64");
int lstat_(const char *p, void *out) __asm__("_lstat$INODE64");
int statfs_(const char *p, void *out) __asm__("_statfs$INODE64");
int fstatfs_(int fd, void *out)      __asm__("_fstatfs$INODE64");
int stat_(const char *p, void *out)  { return call(338, P(p), P(out), 0, 0); }
int fstat_(int fd, void *out)        { return call(339, fd, P(out), 0, 0); }
int lstat_(const char *p, void *out) { return call(340, P(p), P(out), 0, 0); }
int statfs_(const char *p, void *out) { return call(345, P(p), P(out), 0, 0); }
int fstatfs_(int fd, void *out)      { return call(346, fd, P(out), 0, 0); }
/* older programs use the plain names: with the same (modern) layout */
int stat(const char *p, void *out)  { return stat_(p, out); }
int fstat(int fd, void *out)        { return fstat_(fd, out); }
int lstat(const char *p, void *out) { return lstat_(p, out); }

/* ---- folders ---- */
struct dirent {                                         /* as the kernel writes it */
    unsigned long inode, seek;
    unsigned short length, name_length;
    unsigned char type;
    char name[1024];
};
typedef struct { int fd; long used, have, base; char buffer[8192]; } DIR;

static DIR *folder_of(int fd) {
    DIR *d = fd < 0 ? 0 : malloc(sizeof *d);
    if (d) d->fd = fd, d->used = d->have = d->base = 0;
    return d;
}
DIR *opendir_(const char *path) __asm__("_opendir$INODE64");
DIR *fdopendir_(int fd) __asm__("_fdopendir$INODE64");
struct dirent *readdir_(DIR *d) __asm__("_readdir$INODE64");
int readdir_r_(DIR *d, struct dirent *entry, struct dirent **result) __asm__("_readdir_r$INODE64");
void rewinddir_(DIR *d) __asm__("_rewinddir$INODE64");
DIR *opendir_(const char *path) { return folder_of(open(path, 0x100000 /* O_DIRECTORY */)); }
DIR *fdopendir_(int fd) { return folder_of(fd); }
struct dirent *readdir_(DIR *d) {
    if (d->used >= d->have) {
        long n = call(344, d->fd, P(d->buffer), sizeof d->buffer, P(&d->base));
        if (n <= 0) return 0;
        d->used = 0, d->have = n;
    }
    struct dirent *e = (struct dirent *)(d->buffer + d->used);
    if (!e->length) return 0;
    d->used += e->length;
    return e;
}
int readdir_r_(DIR *d, struct dirent *entry, struct dirent **result) {
    int *error = __error(), before = *error;
    *error = 0;
    struct dirent *next = readdir_(d);
    int failed = next ? 0 : *error;
    if (next) memcpy(entry, next, __builtin_offsetof(struct dirent, name) + next->name_length + 1);
    *result = next ? entry : 0;
    *error = before;
    return failed;
}
void rewinddir_(DIR *d) { lseek(d->fd, 0, 0); d->used = d->have = d->base = 0; }
int dirfd(DIR *d) { return d->fd; }
int closedir(DIR *d) {
    int r = close(d->fd);
    free(d);
    return r;
}

/* ---- paths ---- */
char *getcwd(char *out, size_t size) {
    char path[1024];
    int fd = open(".", 0);
    if (fd < 0) return 0;
    int r = fcntl(fd, 50 /* F_GETPATH */, path);
    close(fd);
    if (r < 0) return 0;
    size_t n = strlen(path) + 1;
    if (!out) { if (size < n) size = n; out = malloc(size); }
    if (!out || size < n) { *__error() = 34 /* ERANGE */; return 0; }
    return memcpy(out, path, n);
}

/* the path without "." ".." and symbolic links. It must exist */
char *realpath_(const char *path, char *out) __asm__("_realpath$DARWIN_EXTSN");
char *realpath_(const char *path, char *out) {
    char done[1024] = "", rest[2048], target[1024];
    size_t length = strlen(path), at = 0;
    int links = 0;
    if (!length) { *__error() = 2; return 0; }
    if (path[0] != '/') {
        if (!getcwd(done, sizeof done)) return 0;
        if (!done[1]) done[0] = 0;
        at = strlen(done);
    }
    if (length >= sizeof rest) goto too_long;
    memcpy(rest, path, length + 1);
    for (char *p = rest; *p; ) {
        while (*p == '/') p++;
        size_t n = 0;
        while (p[n] && p[n] != '/') n++;
        if (!n) break;
        if (n == 1 && p[0] == '.') { p += n; continue; }
        if (n == 2 && p[0] == '.' && p[1] == '.') {
            while (at && done[--at] != '/') {}
            done[at] = 0;
            p += n;
            continue;
        }
        if (at + n + 2 > sizeof done) goto too_long;
        size_t before = at;
        done[at++] = '/';
        memcpy(done + at, p, n);
        done[at += n] = 0;
        p += n;
        long got = readlink(done, target, sizeof target - 1);
        if (got < 0) {
            if (*__error() != 22 /* EINVAL: not a link */) return 0;
            continue;
        }
        if (++links > 32) { *__error() = 62 /* ELOOP */; return 0; }
        size_t left = strlen(p);
        if (got + left >= sizeof rest) goto too_long;
        memmove(rest + got, p, left + 1);
        memcpy(rest, target, got);
        p = rest;
        at = target[0] == '/' ? 0 : before;
        done[at] = 0;
    }
    if (!at) done[at++] = '/', done[at] = 0;
    if (!out) out = malloc(at + 1);
    return out ? memcpy(out, done, at + 1) : 0;
too_long:
    *__error() = 63 /* ENAMETOOLONG */;
    return 0;
}
char *realpath(const char *path, char *out) { return realpath_(path, out); }

/* ---- walking a tree of folders. Follows the FTW_PHYS (do not follow links) and FTW_DEPTH flags ---- */
struct FTW { int base, level; };
typedef int (*visitor)(const char *path, const void *info, int type, struct FTW *where);
static int walk(char *path, size_t length, int base, int level, visitor visit, int flags) {
    char info[144];                                              /* the kernel's struct stat */
    int (*look)(const char *, void *) = flags & 1 /* FTW_PHYS */ ? lstat_ : stat_;
    struct FTW where = { base, level };
    if (look(path, info)) return visit(path, info, 4 /* FTW_NS */, &where);
    unsigned kind = *(unsigned short *)(info + 4) & 0170000;     /* st_mode */
    if (kind == 0120000) return visit(path, info, 5 /* FTW_SL */, &where);
    if (kind != 0040000) return visit(path, info, 0 /* FTW_F */, &where);
    int depth_first = flags & 4, result = 0;
    DIR *d = opendir_(path);
    if (!d) return visit(path, info, 2 /* FTW_DNR */, &where);
    if (!depth_first) result = visit(path, info, 1 /* FTW_D */, &where);
    struct dirent *e;
    while (!result && (e = readdir_(d))) {
        if (!strcmp(e->name, ".") || !strcmp(e->name, "..")) continue;
        size_t slash = path[length - 1] == '/' ? 0 : 1, total = length + slash + e->name_length;
        if (total >= 1024) { *__error() = 63 /* ENAMETOOLONG */; result = -1; break; }
        if (slash) path[length] = '/';
        memcpy(path + length + slash, e->name, e->name_length + 1);
        result = walk(path, total, length + slash, level + 1, visit, flags);
        path[length] = 0;
    }
    closedir(d);
    if (!result && depth_first) result = visit(path, info, 3 /* FTW_DP */, &where);
    return result;
}
int nftw_(const char *start, visitor visit, int descriptors, int flags) __asm__("_nftw$INODE64");
int nftw_(const char *start, visitor visit, int descriptors, int flags) {
    (void)descriptors;
    char path[1024];
    size_t length = strlen(start);
    if (!length || length >= sizeof path) { *__error() = length ? 63 : 2; return -1; }
    memcpy(path, start, length + 1);
    int base = length;
    while (base && path[base - 1] != '/') base--;
    return walk(path, length, base, 0, visit, flags);
}
