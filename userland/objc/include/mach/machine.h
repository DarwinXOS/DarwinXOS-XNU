#pragma once
typedef int cpu_type_t, cpu_subtype_t, cpu_threadtype_t;
#define CPU_ARCH_ABI64 0x01000000
#define CPU_TYPE_X86 7
#define OSSwapBigToHostInt32(x) __builtin_bswap32(x)
#define CPU_TYPE_X86_64 (CPU_TYPE_X86 | CPU_ARCH_ABI64)
#define CPU_TYPE_ARM 12
#define CPU_TYPE_ARM64 (CPU_TYPE_ARM | CPU_ARCH_ABI64)
#define CPU_SUBTYPE_MASK 0xff000000
#define CPU_SUBTYPE_ARM64E 2
