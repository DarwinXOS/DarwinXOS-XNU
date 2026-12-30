/* DARWINX: registers Apple's HFS+ code with XNU.
 * Replaces hfs_iokit.cpp, which is about disk hardware and key stores we do not have. */
#include <sys/param.h>
#include <sys/mount.h>
#include <sys/vnode.h>
#include <sys/errno.h>
#include <libkern/libkern.h>
#include "hfs.h"
#include "hfs_iokit.h"

extern struct vnodeopv_desc hfs_vnodeop_opv_desc, hfs_specop_opv_desc, hfs_fifoop_opv_desc;
extern struct vfsops hfs_vfsops;
void hr_hfs_register(void);
bool panic_on_assert;

void
hr_hfs_register(void)
{
	static vfstable_t handle;
	struct vnodeopv_desc *descs[] = { &hfs_vnodeop_opv_desc, &hfs_specop_opv_desc, &hfs_fifoop_opv_desc };
	struct vfs_fsentry vfe = {
		.vfe_vfsops = &hfs_vfsops,
		.vfe_vopcnt = 3,
		.vfe_opvdescs = descs,
		.vfe_fsname = "hfs",
		.vfe_flags = VFS_TBLNOTYPENUM | VFS_TBLLOCALVOL | VFS_TBL64BITREADY |
	    VFS_TBLVNOP_PAGEOUTV2 | VFS_TBLVNOP_PAGEINV2 | VFS_TBLTHREADSAFE |
	    VFS_TBLCANMOUNTROOT | VFS_TBLNATIVEXATTR | VFS_TBLREADDIR_EXTENDED,
	};

	hfs_init_zones();
	int ret = vfs_fsadd(&vfe, &handle);
	printf("DARWINX: HFS+ %s (%d)\n", ret ? "failed" : "registered", ret);
}

/* no removable disks, no serial number, no disk encryption */
int hfs_is_ejectable(__unused const char *n) { return 0; }
void hfs_iterate_media_with_content(__unused const char *u,
    __unused int (*func)(const char *, const char *, void *), __unused void *arg) { }
kern_return_t hfs_get_platform_serial_number(char *s, uint32_t len) { if (len) s[0] = 0; return KERN_FAILURE; }
int hfs_unwrap_key(__unused aks_cred_t a, __unused const aks_wrapped_key_t i, __unused aks_raw_key_t o) { return ENOTSUP; }
int hfs_rewrap_key(__unused aks_cred_t a, __unused cp_key_class_t c, __unused const aks_wrapped_key_t i, __unused aks_wrapped_key_t o) { return ENOTSUP; }
int hfs_new_key(__unused aks_cred_t a, __unused cp_key_class_t c, __unused aks_raw_key_t k, __unused aks_wrapped_key_t o) { return ENOTSUP; }
int hfs_backup_key(__unused aks_cred_t a, __unused const aks_wrapped_key_t i, __unused aks_wrapped_key_t o) { return ENOTSUP; }
