#pragma once
#include <ptrcheck.h>
#ifdef __cplusplus
#define __BEGIN_DECLS extern "C" {
#define __END_DECLS }
#else
#define __BEGIN_DECLS
#define __END_DECLS
#endif
#define __unused __attribute__((unused))
#define __used __attribute__((used))
#define __dead2 __attribute__((noreturn))
#define __pure2 __attribute__((const))
#define __printflike(a, b) __attribute__((format(printf, a, b)))
#define __deprecated __attribute__((deprecated))
#define __deprecated_msg(m) __attribute__((deprecated(m)))
#define __unavailable __attribute__((unavailable))
#define __dyld_unavailable
#define __const const
#define __restrict_arr
