#pragma once
#include <sys/types.h>
__BEGIN_DECLS
ssize_t write(int, const void *, size_t), read(int, void *, size_t);
int close(int), unlink(const char *), access(const char *, int);
pid_t getpid(void);
uid_t geteuid(void), getuid(void);
gid_t getegid(void), getgid(void);
int issetugid(void), usleep(unsigned), fork(void);
int fsync(int);
#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
int ftruncate(int, off_t);
ssize_t pread(int, void *, size_t, off_t);
off_t lseek(int, off_t, int);
long sysconf(int);
int getentropy(void *, size_t);
unsigned sleep(unsigned);
__END_DECLS
