#pragma once
/* x86_64 has no pointer signing */
#define ptrauth_strip(p, k) (p)
#define ptrauth_sign_unauthenticated(p, k, d) (p)
#define ptrauth_auth_data(p, k, d) (p)
#define ptrauth_auth_function(p, k, d) (p)
#define ptrauth_auth_and_resign(p, ok, od, nk, nd) (p)
#define ptrauth_blend_discriminator(p, d) ((void)(p), (d))
#define ptrauth_string_discriminator(s) 0
#define ptrauth_nop_cast(t, p) ((t)(p))
#define ptrauth_cxx_vtable_pointer(...)
#define __ptrauth(...)
typedef int ptrauth_key;
#define ptrauth_key_process_independent_data 0
#define ptrauth_key_process_dependent_data 0
#define ptrauth_key_process_independent_code 0
#define ptrauth_key_asia 0
#define ptrauth_key_asib 0
#define ptrauth_key_asda 0
#define ptrauth_key_asdb 0
#define ptrauth_key_function_pointer 0
typedef unsigned long ptrauth_extra_data_t;
#define __ptrauth_objc_method_list_imp
#define __ptrauth_objc_isa_pointer
#define __ptrauth_objc_isa_uintptr
#define __ptrauth_objc_super_pointer
#define __ptrauth_objc_class_ro
#define __ptrauth_objc_sel
#define __ptrauth_swift_class_rw
#define __ptrauth_cache_imp
#define __ptrauth_objc_method_list_pointer
#define __ptrauth_cxx_vtable_pointer
