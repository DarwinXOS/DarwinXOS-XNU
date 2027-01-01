#pragma once
#include <pthread.h>
#define _PTHREAD_TSD_SLOT_PTHREAD_SELF 0
#define __PTK_FRAMEWORK_OBJC_KEY0 40
#define __PTK_FRAMEWORK_OBJC_KEY1 41
#define __PTK_FRAMEWORK_OBJC_KEY2 42
#define __PTK_FRAMEWORK_OBJC_KEY3 43
#define __PTK_FRAMEWORK_OBJC_KEY4 44
#define __PTK_FRAMEWORK_OBJC_KEY5 45
static inline int _pthread_has_direct_tsd(void) { return 1; }
static inline void *_pthread_getspecific_direct(unsigned long slot) {
    void *v;
    __asm__ volatile("movq %%gs:(,%1,8), %0" : "=r"(v) : "r"(slot));
    return v;
}
static inline int _pthread_setspecific_direct(unsigned long slot, const void *v) {
    __asm__ volatile("movq %1, %%gs:(,%0,8)" :: "r"(slot), "r"(v) : "memory");
    return 0;
}
