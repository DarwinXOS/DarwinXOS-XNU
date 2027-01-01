#pragma once
#include <sys/types.h>
__BEGIN_DECLS
typedef void *_SIMPLE_STRING;
_SIMPLE_STRING _simple_salloc(void);
int _simple_sprintf(_SIMPLE_STRING, const char *, ...), _simple_vsprintf(_SIMPLE_STRING, const char *, __builtin_va_list);
int _simple_sappend(_SIMPLE_STRING, const char *);
char *_simple_string(_SIMPLE_STRING);
void _simple_sfree(_SIMPLE_STRING), _simple_asl_log(int, const char *, const char *);
void _simple_dprintf(int, const char *, ...);
__END_DECLS
#define ASL_LEVEL_ERR 3
