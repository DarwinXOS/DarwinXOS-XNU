import sys, re
path = sys.argv[1]
s = open(path).read()
entry = """    "   {"
    "     'IOClass'         = DarwinXPlatform;"
    "     'IOProviderClass' = IOPlatformExpertDevice;"
    "     'IOProbeScore'    = 1000:32;"
    "   },"
"""
s, n = re.subn(r'(gIOKernelConfigTables =\s*"\("\n)', lambda m: m.group(1) + entry, s)
assert n == 1, "driver table not found"
open(path, "w").write(s)
