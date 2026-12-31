import sys, os, re
pt, xnu = sys.argv[1], sys.argv[2]
out = xnu + "/bsd/pthread/"
# new file names are needed: XNU already has a kern_synch.c, and object names must not clash
headers = {
    "kern/kern_internal.h": "hr_pt_internal.h",
    "kern/synch_internal.h": "hr_pt_synch_internal.h",
    "kern/kern_trace.h": "hr_pt_trace.h",
    "include/pthread/qos.h": "hr_pt_qos.h",
    "private/pthread/qos_private.h": "hr_pt_qos_private.h",
    "include/sys/qos.h": "hr_pt_sys_qos.h",
    "private/sys/qos_private.h": "hr_pt_sys_qos_private.h",
}
sources = {
    "kern/kern_init.c": "hr_pt_init.c",
    "kern/kern_support.c": "hr_pt_support.c",
    "kern/kern_synch.c": "hr_pt_synch.c",
}
def fix(text):
    for old, new in headers.items():
        name = old.split("include/")[-1].split("private/")[-1]
        for form in ('"%s"' % name, "<%s>" % name):
            text = text.replace("#include " + form, '#include "%s"' % new)
    text = text.replace("#include <TargetConditionals.h>", '#include "hr_pt_target.h"')
    # XNU already has a function called current_uthread
    text = text.replace("current_uthread", "hr_pt_current_uthread")
    # XNU also has a variable called pthread_kern
    return re.sub(r"\bpthread_kern\b", "hr_pt_kern", text)
top = """/* DARWINX: Apple's libpthread kernel code, built into XNU */
#pragma clang diagnostic ignored "-Weverything"
#define ABSOLUTETIME_SCALAR_TYPE 1
#define NEEDS_SCHED_CALL_T 1
#define __PTHREAD_EXPOSE_INTERNALS__ 1
"""
boot = """
#include <kern/startup.h>
static void
hr_pt_boot(void)
{
	pthread_start(NULL, NULL);
	printf("DARWINX: pthread loaded\\n");
}
STARTUP(EARLY_BOOT, STARTUP_RANK_MIDDLE, hr_pt_boot);
"""
for old, new in headers.items():
    open(out + new, "w").write(fix(open(os.path.join(pt, old)).read()))
open(out + "hr_pt_target.h", "w").write("#pragma once\n#define TARGET_OS_OSX 1\n#define TARGET_OS_IOS 0\n#define TARGET_OS_VISION 0\n#define TARGET_CPU_ARM 0\n")
for old, new in sources.items():
    text = top + fix(open(os.path.join(pt, old)).read())
    if new == "hr_pt_init.c":
        text += boot
    open(out + new, "w").write(text)
files = xnu + "/bsd/conf/files"
lines = open(files).read().split("\n")
i = next(n for n, l in enumerate(lines) if l.startswith("bsd/pthread/pthread_shims.c"))
lines[i + 1:i + 1] = ["bsd/pthread/%s\t\tstandard" % n for n in sources.values()]
open(files, "w").write("\n".join(lines))
