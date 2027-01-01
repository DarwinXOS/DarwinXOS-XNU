#pragma once
#define os_add_overflow(a, b, r) __builtin_add_overflow(a, b, r)
#define os_sub_overflow(a, b, r) __builtin_sub_overflow(a, b, r)
#define os_mul_overflow(a, b, r) __builtin_mul_overflow(a, b, r)
#define os_add_and_mul_overflow(a, b, x, r) ({ __typeof(*(r)) t_; __builtin_add_overflow(a, b, &t_) | __builtin_mul_overflow(t_, x, r); })
