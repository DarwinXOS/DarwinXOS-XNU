#pragma once
#include <sys/types.h>
__BEGIN_DECLS
struct stat { unsigned long st_mode, st_size, st_dev, st_ino, st_nlink; uid_t st_uid; };
int stat(const char *, struct stat *), fstat(int, struct stat *), lstat(const char *, struct stat *);
#define S_ISREG(m) (((m) & 0170000) == 0100000)
#define S_ISLNK(m) (((m) & 0170000) == 0120000)
__END_DECLS
#define S_IRUSR 0400
#define S_IWUSR 0200
#define ALLPERMS 07777
#define S_IFMT 0170000
#define S_IFREG 0100000
#define S_IFSOCK 0140000
#define S_IFIFO 0010000
#define S_IFCHR 0020000
