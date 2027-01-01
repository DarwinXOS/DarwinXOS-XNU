import sys
root = sys.argv[1]
def change(path, old, new, times=1):
    s = open(root + "/" + path).read()
    assert s.count(old) == times, path + ": source line not found"
    open(root + "/" + path, "w").write(s.replace(old, new))
# 1) Real fix: keep the commpage writable. vm_protect left it read-only until a
#    page fault, and the scheduler wrote to it first, where a fault is fatal.
change("osfmk/i386/commpage/commpage.c",
       "kr = vm_protect(kernel_map, kernel_addr, area_used, FALSE, VM_PROT_READ | VM_PROT_WRITE);",
       "/* DARWINX: vm_protect removed, the wired page is already read/write */")
# 2) TEST ONLY: skip the trust cache (code signing list). It needs Apple's image4 kext.
change("bsd/kern/kern_trustcache.c",
       "\ntrust_cache_runtime_init(void)\n{\n",
       "\ntrust_cache_runtime_init(void)\n{\n\tvolatile int hr_test_skip = 1;\n\tif (hr_test_skip) {\n\t\treturn;\n\t}\n", times=3)   # the file has three versions of this function
# 4) there is no IOMedia disk class yet (it lives in a separate kext): do not use it
change("iokit/Kernel/IOService.cpp",
       "iomediaClass = OSMetaClass::getMetaClassWithName(gIOMediaKey);\n\tassert(iomediaClass);",
       "iomediaClass = OSMetaClass::getMetaClassWithName(gIOMediaKey);\n\tif (!iomediaClass) {\n\t\treturn;\n\t}")
# 5) bug in mockfs: mockfs_fsnode_t is a pointer type, so XNU would allocate only 8 bytes
for old in ("kalloc_type(mockfs_fsnode_t,", "kfree_type(mockfs_fsnode_t,"):
    change("bsd/miscfs/mockfs/mockfs_fsnode.c", old, old.replace("mockfs_fsnode_t", "struct mockfs_fsnode"))
# 6) mockfs keeps only 32 bits of the RAM disk address: put the upper half back (Intel)
change("bsd/miscfs/mockfs/mockfs_fsnode.c", "(mockfs_mnt->mockfs_memdev_base << PAGE_SHIFT)",
       "(0xffffff8000000000ULL | (uint32_t)(mockfs_mnt->mockfs_memdev_base << PAGE_SHIFT))")
# 7) TEST ONLY: the security kext (AMFI) is missing, so no program has any entitlement
change("iokit/bsddev/IOKitBSDInit.cpp", "if (proc == NULL) {", "if (proc == NULL || amfi == NULL) {", times=5)
# 8) the console cut every byte to 7 bits, which breaks UTF-8 text such as "café"
change("bsd/dev/i386/km.c", "*cp = *cp & 0x7f;", "/* DARWINX: keep all eight bits */")
