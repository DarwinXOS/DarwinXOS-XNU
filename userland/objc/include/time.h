#pragma once
#include <sys/types.h>
struct timespec { time_t tv_sec; long tv_nsec; };
struct timeval { time_t tv_sec; int tv_usec; };
#define CLOCK_MONOTONIC_RAW 4
__BEGIN_DECLS
uint64_t clock_gettime_nsec_np(int);
int clock_gettime(int, struct timespec *), nanosleep(const struct timespec *, struct timespec *);
__END_DECLS
