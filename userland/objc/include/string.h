#pragma once
#include <sys/types.h>
__BEGIN_DECLS
void *memcpy(void *, const void *, size_t), *memmove(void *, const void *, size_t), *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);
void *memchr(const void *, int, size_t);
size_t strlen(const char *), strnlen(const char *, size_t);
int strcmp(const char *, const char *), strncmp(const char *, const char *, size_t);
char *strcpy(char *, const char *), *strncpy(char *, const char *, size_t);
size_t strlcpy(char *, const char *, size_t), strlcat(char *, const char *, size_t);
char *strcat(char *, const char *), *strchr(const char *, int), *strrchr(const char *, int), *strstr(const char *, const char *);
char *strdup(const char *), *strndup(const char *, size_t), *strsep(char **, const char *), *strtok_r(char *, const char *, char **);
char *strerror(int);
size_t strcspn(const char *, const char *), strspn(const char *, const char *);
char *strpbrk(const char *, const char *);
int strcasecmp(const char *, const char *), strncasecmp(const char *, const char *, size_t);
__END_DECLS
