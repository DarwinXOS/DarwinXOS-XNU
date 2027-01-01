#pragma once
#include <sys/types.h>
__BEGIN_DECLS
typedef struct { int quot, rem; } div_t;
typedef struct { long quot, rem; } ldiv_t;
typedef struct { long long quot, rem; } lldiv_t;
div_t div(int, int); ldiv_t ldiv(long, long); lldiv_t lldiv(long long, long long);
void *malloc(size_t), *calloc(size_t, size_t), *realloc(void *, size_t), free(void *);
void abort(void) __dead2;
void exit(int) __dead2;
void _exit(int) __dead2;
void _Exit(int) __dead2;
int atoi(const char *);
long strtol(const char *, char **, int);
unsigned long strtoul(const char *, char **, int);
long long strtoll(const char *, char **, int);
unsigned long long strtoull(const char *, char **, int);
char *getenv(const char *);
void *reallocf(void *, size_t), arc4random_buf(void *, size_t);
uint32_t arc4random(void), arc4random_uniform(uint32_t);
int posix_memalign(void **, size_t, size_t);
int atexit(void (*)(void));
void qsort(void *, size_t, size_t, int (*)(const void *, const void *));
int abs(int);
long labs(long);
long long llabs(long long);
__END_DECLS
