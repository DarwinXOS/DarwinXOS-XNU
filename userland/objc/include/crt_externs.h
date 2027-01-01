#pragma once
#include <sys/types.h>
__BEGIN_DECLS
char ***_NSGetEnviron(void); char ***_NSGetArgv(void); int *_NSGetArgc(void); char **_NSGetProgname(void);
__END_DECLS
