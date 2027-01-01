#pragma once
#include <sys/types.h>
__BEGIN_DECLS
void *mmap(void *, size_t, int, int, int, off_t); int munmap(void *, size_t), mprotect(void *, size_t, int);
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_PRIVATE 2
#define MAP_FIXED 0x10
#define MAP_ANON 0x1000
#define MAP_FAILED ((void *)-1)
__END_DECLS
