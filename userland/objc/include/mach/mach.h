#pragma once
#include <sys/types.h>
#include <mach/vm_param.h>
__BEGIN_DECLS
typedef int kern_return_t;
typedef unsigned int mach_port_t, task_t, thread_t, thread_act_t, vm_map_t, natural_t, mach_msg_type_number_t;
typedef thread_act_t *thread_act_array_t, *thread_act_port_array_t;
typedef unsigned long vm_address_t, vm_size_t, mach_vm_address_t, mach_vm_size_t;
typedef int vm_prot_t, vm_inherit_t, boolean_t;
typedef natural_t *thread_state_t;
#define KERN_SUCCESS 0
#define MACH_PORT_NULL 0
#define VM_FLAGS_ANYWHERE 1
#define VM_FLAGS_FIXED 0
#define VM_MEMORY_FOUNDATION 41
#define VM_FLAGS_OVERWRITE 0x4000
#define VM_MAKE_TAG(t) ((t) << 24)
#define VM_PROT_READ 1
#define VM_PROT_WRITE 2
#define VM_PROT_EXECUTE 4
#define VM_INHERIT_SHARE 0
extern mach_port_t mach_task_self_;
#define mach_task_self() mach_task_self_
mach_port_t mach_thread_self(void), pthread_mach_thread_np(void *);
kern_return_t mach_port_deallocate(task_t, mach_port_t);
kern_return_t vm_allocate(vm_map_t, vm_address_t *, vm_size_t, int);
kern_return_t vm_deallocate(vm_map_t, vm_address_t, vm_size_t);
kern_return_t vm_protect(vm_map_t, vm_address_t, vm_size_t, boolean_t, vm_prot_t);
kern_return_t vm_remap(vm_map_t, vm_address_t *, vm_size_t, vm_address_t, int, vm_map_t, vm_address_t, boolean_t, vm_prot_t *, vm_prot_t *, vm_inherit_t);
kern_return_t task_threads(task_t, thread_act_array_t *, mach_msg_type_number_t *);
kern_return_t thread_get_state(thread_act_t, int, thread_state_t, mach_msg_type_number_t *);
char *mach_error_string(kern_return_t);
__END_DECLS
typedef struct { unsigned long __rax, __rbx, __rcx, __rdx, __rdi, __rsi, __rbp, __rsp, __r8, __r9, __r10, __r11, __r12, __r13, __r14, __r15, __rip, __rflags, __cs, __fs, __gs; } x86_thread_state64_t;
#define x86_THREAD_STATE64 4
#define x86_THREAD_STATE64_COUNT (sizeof(x86_thread_state64_t) / 4)
