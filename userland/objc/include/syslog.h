#pragma once
#include <sys/types.h>
__BEGIN_DECLS
void syslog(int, const char *, ...);
#define LOG_ERR 3
#define LOG_USER 8
__END_DECLS
