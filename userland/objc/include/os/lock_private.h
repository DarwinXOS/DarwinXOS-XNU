#pragma once
#include <os/lock.h>
__BEGIN_DECLS
typedef enum { OS_UNFAIR_LOCK_DATA_SYNCHRONIZATION = 0x10000, OS_UNFAIR_LOCK_ADAPTIVE_SPIN = 0x40000 } os_unfair_lock_options_t;
static inline void os_unfair_lock_lock_with_options_inline(os_unfair_lock_t l, os_unfair_lock_options_t o) { (void)o; os_unfair_lock_lock(l); }
static inline void os_unfair_lock_unlock_inline(os_unfair_lock_t l) { os_unfair_lock_unlock(l); }
static inline void os_unfair_lock_lock_with_options(os_unfair_lock_t l, os_unfair_lock_options_t o) { (void)o; os_unfair_lock_lock(l); }
typedef struct { os_unfair_lock lock; uint32_t count; uint64_t owner; } os_unfair_recursive_lock, *os_unfair_recursive_lock_t;
#define OS_UNFAIR_RECURSIVE_LOCK_INIT ((os_unfair_recursive_lock){{0}, 0, 0})
void os_unfair_recursive_lock_lock(os_unfair_recursive_lock_t);
bool os_unfair_recursive_lock_trylock(os_unfair_recursive_lock_t);
void os_unfair_recursive_lock_unlock(os_unfair_recursive_lock_t);
bool os_unfair_recursive_lock_tryunlock4objc(os_unfair_recursive_lock_t);
void os_unfair_recursive_lock_unlock_forked_child(os_unfair_recursive_lock_t);
void os_unfair_recursive_lock_assert_owner(const os_unfair_recursive_lock *);
void os_unfair_recursive_lock_assert_not_owner(const os_unfair_recursive_lock *);
__END_DECLS
