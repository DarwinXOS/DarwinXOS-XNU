#pragma once
#define SANDBOX_FILTER_PATH 1
#define SANDBOX_CHECK_NO_REPORT 0x40000000
#define SANDBOX_FILTER_RIGHT_NAME 2
#define SANDBOX_FILTER_NONE 0
static inline int sandbox_check(int p, const char *o, int t, ...) { (void)p; (void)o; (void)t; return 0; }
