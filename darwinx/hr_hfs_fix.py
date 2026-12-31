import sys, re, glob
d = sys.argv[1] + "/"
def sub(f, a, b, must=True):
    s = open(d + f, encoding='latin-1').read()
    assert a in s or not must, f + ": not found: " + a
    open(d + f, "w", encoding='latin-1').write(s.replace(a, b))
for f in glob.glob(d + "*.[ch]*"):
    s = open(f, encoding='latin-1').read()
    n = s.replace('"../core/', '"').replace('"../hfs_encodings/', '"')
    n = n.replace('#include <AppleKeyStore/AppleKeyStoreFSServices.h>', '#include "hr_keystore.h"')
    if n != s: open(f, "w", encoding='latin-1').write(n)
# Apple's key store (disk encryption) is closed: only the type names are needed
open(d + "hr_keystore.h", "w").write("""#pragma once
#include <sys/cprotect.h>
typedef void *aks_cred_t;
typedef uint8_t *aks_wrapped_key_t;
typedef uint8_t *aks_raw_key_t;
""")
sub("hfs_quota.c", "proc_ucred(kernproc)", "current_cached_proc_cred(kernproc)")
s = open(d + "hfs_readwrite.c", encoding='latin-1').read()
s, n = re.subn(r"ubc_create_upl\s*\(((?:[^;])*?)\);", r"ubc_create_upl_kernel(\1, VM_KERN_MEMORY_FILE);", s)
assert n == 3, n
open(d + "hfs_readwrite.c", "w", encoding='latin-1').write(s)
sub('hfs_journal.c','#include <sys/param.h>','#include <sys/param.h>\n#include <sys/sysctl.h>')
sub('hfs_journal.c','#include <sys/sysctl.h>','#include <sys/sysctl.h>\nint sysctlbyname(const char *, void *, size_t *, void *, size_t);')
s = open(d + "hfs_vfsops.c", encoding='latin-1').read()
assert "OSKextGetCurrentLoadTag()" in s
open(d + "hfs_vfsops.c", "w", encoding='latin-1').write(s.replace("OSKextGetCurrentLoadTag()", "0 /* built into the kernel */"))
sub('hfs_encodings.c','uint64_t hfs_allocated __attribute__((aligned(8)));','')
# the real kernel build turns on disk encryption: keep it off inside HFS+ only (no key store exists)
for f in glob.glob(d + "*.[ch]"):
    s = open(f, encoding='latin-1').read()
    n = re.sub(r'\bCONFIG_PROTECT\b', 'HR_HFS_PROTECT', s)
    if n != s: open(f, "w", encoding='latin-1').write(n)
# struct vnode is private to XNU: ask with the public function
sub('hfs_search.c', 'if (vp->v_type == VDIR) {', 'if (vnode_isdir(vp)) {')

# Finder info is 32 bytes over two 16-byte fields (userInfo + finderInfo). Apple's bcopy names only
# the first, which the kernel's overflow check traps when HFS+ creates or reads an entry
f = d + "hfs_catalog.c"
s = open(f, encoding='latin-1').read()
s, n = re.subn(r"bcopy\((&?(?:attrp->ca_finderinfo(?:\[0\])?|crp->userInfo)), (&?[\w>\.\-]+), 32\);",
               r"__builtin_memcpy(\2, \1, 32);", s)
assert n == 5, n
open(f, "w", encoding='latin-1').write(s)
