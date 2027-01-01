#pragma once
#include <sys/types.h>
#include <stdarg.h>
__BEGIN_DECLS
typedef struct __sFILE FILE;
typedef long long fpos_t;
size_t fread(void *, size_t, size_t, FILE *); int fseek(FILE *, long, int); long ftell(FILE *);
extern FILE *__stdinp, *__stdoutp, *__stderrp;
#define stdin __stdinp
#define stdout __stdoutp
#define stderr __stderrp
#define EOF (-1)
int printf(const char *, ...), fprintf(FILE *, const char *, ...), sprintf(char *, const char *, ...);
int snprintf(char *, size_t, const char *, ...), vsnprintf(char *, size_t, const char *, va_list);
int asprintf(char **, const char *, ...), vasprintf(char **, const char *, va_list);
int vfprintf(FILE *, const char *, va_list);
int puts(const char *), putchar(int), fputs(const char *, FILE *), fputc(int, FILE *), fflush(FILE *);
size_t fwrite(const void *, size_t, size_t, FILE *);
int remove(const char *);
FILE *fopen(const char *, const char *);
int fclose(FILE *);
int fileno(FILE *);
char *fgets(char *, int, FILE *);
__END_DECLS
