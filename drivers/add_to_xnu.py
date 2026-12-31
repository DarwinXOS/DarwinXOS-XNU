#!/usr/bin/env python3
# Builds IOStorageFamily into an XNU source tree. usage: add_to_xnu.py path/to/xnu
import sys, os, glob, re, plistlib

here = os.path.dirname(os.path.abspath(__file__))
xnu = sys.argv[1]
src = here + "/IOStorageFamily"

code, heads = xnu + "/iokit/Storage", xnu + "/iokit/IOKit/storage"
os.makedirs(code, exist_ok=True)
os.makedirs(heads, exist_ok=True)

def fix(text):
    return text.replace("#include <TargetConditionals.h>",
        "#ifndef TARGET_OS_OSX\n#define TARGET_OS_OSX 1\n#define TARGET_OS_IPHONE 0\n#define TARGET_OS_DRIVERKIT 0\n#endif")

def read(p):
    return open(p, encoding="latin-1").read()

def write(p, s):
    open(p, "w", encoding="latin-1").write(s)

for h in glob.glob(src + "/*.h"):
    name = os.path.basename(h)
    write(heads + "/" + name, fix(read(h)))
    write(code + "/" + name, fix(read(h)))

# the DriverKit bridge is left out
names = sorted(os.path.basename(p) for p in glob.glob(src + "/*.cpp")
               if "IOUserBlockStorage" not in p)
top = ('#pragma clang diagnostic ignored "-Weverything"\n'
       '#define TARGET_OS_OSX 1\n#define TARGET_OS_IPHONE 0\n#define TARGET_OS_DRIVERKIT 0\n')
for n in names:
    write(code + "/" + n, top + fix(read(src + "/" + n)))
# our own QEMU disk driver
write(code + "/DarwinXVirtioBlk.cpp", read(here + "/virtio/DarwinXVirtioBlk.cpp"))
names.append("DarwinXVirtioBlk.cpp")
with open(xnu + "/iokit/conf/files", "a") as f:
    f.write("".join("\niokit/Storage/%s\t\toptional iokitcpp" % n for n in names) + "\n")

# a kext lists its drivers in Info.plist; built into the kernel they go in XNU's table
plist = "\n".join(l for l in read(src + "/Info.plist").split("\n") if not l.startswith("#"))
drivers = plistlib.loads(plist.encode("latin-1"))["IOKitPersonalities"]

def old_style(v):
    if isinstance(v, bool):
        return ".true." if v else ".false."
    if isinstance(v, int):
        return "%d:32" % v
    if isinstance(v, str):
        assert not set(v) & set("'\"\\"), v
        return "'%s'" % v
    if isinstance(v, list):
        return "(" + ", ".join(old_style(x) for x in v) + ")"
    return "{ " + " ".join("'%s' = %s;" % (k, old_style(x)) for k, x in v.items()) + " }"

entries = "".join('    "   %s,"\n' % old_style(d) for d in drivers.values())
entries += "    \"   %s,\"\n" % old_style({"IOClass": "DarwinXVirtioBlk",
    "IOProviderClass": "IOResources", "IOMatchCategory": "DarwinXVirtioBlk", "IOResourceMatch": "IOKit"})
table = xnu + "/iokit/KernelConfigTables.cpp"
s, n = re.subn(r'(gIOKernelConfigTables =\s*"\("\n)', lambda m: m.group(1) + entries, read(table))
assert n == 1, "driver table not found"
write(table, s)
print("DARWINX storage added: %d files, %d drivers" % (len(names), len(drivers) + 1))
