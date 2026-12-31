import sys,re
d=sys.argv[1]+'/'
def sub(f,a,b,must=True):
    s=open(d+f).read()
    assert a in s or not must, f+': not found: '+a
    open(d+f,'w').write(s.replace(a,b))
# 1. XNU uses the same header guard name, so this whole header was skipped
sub('hr_pt_internal.h','_SYS_PTHREAD_INTERNAL_H_','_HR_PT_INTERNAL_H_')
sub('hr_pt_internal.h','extern thread_t port_name_to_thread(mach_port_name_t port_name);','')
# 2. userspace headers that do not exist inside the kernel
sub('hr_pt_qos.h','#include <sys/_pthread/_pthread_attr_t.h>','/* no userspace pthread types in the kernel */')
sub('hr_pt_qos.h','#include <sys/_pthread/_pthread_t.h>','')
# 3. include order; and XNU has its own opaque struct with this name (both 48 bytes), so rename ours
early = """#include <sys/types.h>
#include <sys/kernel_types.h>
#include <kern/kern_types.h>
"""
for f in ['hr_pt_init.c','hr_pt_support.c','hr_pt_synch.c']:
    sub(f,'#define __PTHREAD_EXPOSE_INTERNALS__ 1\n','#define __PTHREAD_EXPOSE_INTERNALS__ 1\n'+early)
for f in ['hr_pt_init.c','hr_pt_support.c','hr_pt_synch.c','hr_pt_internal.h','hr_pt_synch_internal.h']:
    s = open(d+f).read()
    open(d+f,'w').write(re.sub(r'\bksyn_waitq_element\b', 'hr_ksyn_kwe', s))
# 4. XNU changed since this kext code was written
sub('hr_pt_support.c','panic(__func__ ": ','panic("pthread: ')
sub('hr_pt_support.c','VM_PROT_READ | VM_PROT_WRITE, FALSE, THREAD_UNINT','VM_PROT_READ | VM_PROT_WRITE, FALSE, VM_KERN_MEMORY_NONE, THREAD_UNINT')
sub('hr_pt_synch.c','port_name_to_thread((mach_port_name_t)threadport)','port_name_to_thread((mach_port_name_t)threadport, PORT_INTRANS_THREAD_IN_CURRENT_TASK)')
sub('hr_pt_support.c','extern void panic(const char *string, ...) __printflike(1,2) __dead2;','',False)
sub('hr_pt_synch.c','#define __PTHREAD_EXPOSE_INTERNALS__ 1\n','#define __PTHREAD_EXPOSE_INTERNALS__ 1\n#include <kern/kalloc.h>\n')
# 5. inside XNU, SYSCTL_INT registers itself; registering it again would panic at boot
sub('hr_pt_support.c','sysctl_register_oid(&sysctl__kern_pthread_mutex_default_policy);','/* registered automatically inside XNU */')
sub('hr_pt_support.c','#define __PTHREAD_EXPOSE_INTERNALS__ 1\n','#define __PTHREAD_EXPOSE_INTERNALS__ 1\n#include <mach/vm_statistics.h>\n')
# 6. VM_MAKE_TAG is not visible to this file inside XNU: write its value (tag << 24) directly
sub('hr_pt_support.c','VM_MAKE_TAG(VM_MEMORY_STACK)','((VM_MEMORY_STACK) << 24)')
