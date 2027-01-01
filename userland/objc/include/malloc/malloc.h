#pragma once
#include <sys/types.h>
__BEGIN_DECLS
typedef struct _malloc_zone_t { void *reserved; } malloc_zone_t;
malloc_zone_t *malloc_default_zone(void);
malloc_zone_t *malloc_zone_from_ptr(const void *);
void *malloc_zone_malloc(malloc_zone_t *, size_t), *malloc_zone_calloc(malloc_zone_t *, size_t, size_t);
void malloc_zone_free(malloc_zone_t *, void *);
size_t malloc_size(const void *), malloc_good_size(size_t);
unsigned malloc_zone_batch_malloc(malloc_zone_t *, size_t, void **, unsigned);
void malloc_zone_batch_free(malloc_zone_t *, void **, unsigned);
__END_DECLS
typedef unsigned long malloc_zone_malloc_options_t;
#define MALLOC_ZONE_MALLOC_OPTION_CLEAR 1
#define MALLOC_ZONE_MALLOC_DEFAULT_ALIGN 16
static inline void *malloc_zone_malloc_with_options(malloc_zone_t *z, size_t a, size_t s, malloc_zone_malloc_options_t o) {
    (void)z; (void)a; void *p = __builtin_malloc(s); if (p && (o & 1)) __builtin_memset(p, 0, s); return p;
}
