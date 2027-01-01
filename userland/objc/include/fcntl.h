#pragma once
#include <sys/types.h>
__BEGIN_DECLS
int open(const char *, int, ...);
#define O_RDONLY 0
#define O_WRONLY 1
#define O_CREAT 0x200
#define O_EXCL 0x800
#define O_NOFOLLOW 0x100
#define O_TRUNC 0x400
__END_DECLS
