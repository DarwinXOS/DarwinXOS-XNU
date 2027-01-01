#pragma once
#include <stddef.h>
static inline void sys_icache_invalidate(void *p, size_t n) { (void)p; (void)n; }
