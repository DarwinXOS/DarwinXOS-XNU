#pragma once
#include <sys/types.h>
__BEGIN_DECLS
void abort_with_reason(uint32_t, uint64_t, const char *, uint64_t) __dead2;
#define OS_REASON_OBJC 5
#define OS_REASON_LIBSYSTEM 7
#define OS_REASON_LIBSYSTEM_CODE_FAULT 1
#define OS_REASON_FLAG_ONE_TIME_FAILURE 0x80
#define OS_REASON_FLAG_CONSISTENT_FAILURE 0x40
__END_DECLS
#ifdef __cplusplus
extern "C"
#endif
void os_fault_with_payload(uint32_t, uint64_t, void *, uint32_t, const char *, uint64_t);
