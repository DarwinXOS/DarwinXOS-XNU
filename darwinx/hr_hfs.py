import sys, os, glob, shutil
src, xnu = sys.argv[1], sys.argv[2]
d = xnu + "/bsd/hfs/"
os.makedirs(d)
for p in glob.glob(src + "/core/*.[ch]") + glob.glob(src + "/hfs_encodings/hfs_encodings*.[ch]") + [src + "/hfs_encodings/hfs_encodinghint.c"]:
    shutil.copy(p, d)
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "hr_hfs_fix.py")).read().replace("sys.argv[1]", "d.rstrip('/')"))
shutil.copy("hr_hfs_start.c", d)

def edit(path, old, new):
    s = open(path, encoding="latin-1").read()
    assert old in s, path + ": not found: " + old
    open(path, "w", encoding="latin-1").write(s.replace(old, new, 1))

edit(d + "kext-config.h", "#include <TargetConditionals.h>",
     "#define TARGET_OS_OSX 1\n#define TARGET_OS_IPHONE 0\n#define TARGET_OS_SIMULATOR 0")
names = sorted(os.path.basename(p) for p in glob.glob(d + "*.c"))
for n in names:
    s = open(d + n, encoding="latin-1").read()
    open(d + n, "w", encoding="latin-1").write('#pragma clang diagnostic ignored "-Weverything"\n#include "kext-config.h"\n' + s)
files = xnu + "/bsd/conf/files"
open(files, "a").write("".join("\nbsd/hfs/%s\t\tstandard" % n for n in names) + "\n")
init = xnu + "/bsd/kern/bsd_init.c"
edit(init, "\t/* Mount the root file system. */",
     "\t{\n\t\textern void hr_hfs_register(void);\n\t\thr_hfs_register();\n\t}\n\n\t/* Mount the root file system. */")
print("HFS+: %d files added" % len(names))
