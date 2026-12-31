"""Wrap flat, position-independent code (starting at file offset 0x200) in a Mach-O header.
usage: mkmacho.py dyld|program code.bin output"""
import struct, sys

kind, source, target = sys.argv[1:]
code = open(source, "rb").read()
START = 0x200
size = (START + len(code) + 4095) // 4096 * 4096

def segment(name, addr, vsize, fsize, prot):
    return struct.pack("<II16sQQQQIIII", 0x19, 72, name, addr, vsize, 0, fsize, prot, prot, 0, 0)

if kind == "dyld":
    filetype, flags = 7, 0x1                       # MH_DYLINKER
    regs = [0] * 21
    regs[16] = START                               # rip
    cmds = [segment(b"__TEXT", 0, size, size, 5),  # address 0: the kernel chooses the place
            struct.pack("<IIII21Q", 5, 184, 4, 42, *regs)]
elif kind == "program":
    filetype, flags = 2, 0x200085                  # MH_EXECUTE, PIE, uses dyld
    base = 0x100000000
    path = b"/usr/lib/dyld\0".ljust(20, b"\0")
    cmds = [segment(b"__PAGEZERO", 0, base, 0, 0),
            segment(b"__TEXT", base, size, size, 5),
            struct.pack("<III", 0xe, 12 + len(path), 12) + path,          # LC_LOAD_DYLINKER
            struct.pack("<IIIIII", 0x32, 24, 1, 0x000a0f00, 0x000a0f00, 0),  # macOS 10.15
            struct.pack("<IIQQ", 0x80000028, 24, START, 0)]               # LC_MAIN
else:
    sys.exit("kind must be dyld or program")

body = b"".join(cmds)
header = struct.pack("<8I", 0xfeedfacf, 0x01000007, 3, filetype, len(cmds), len(body), flags, 0) + body
assert len(header) <= START
open(target, "wb").write((header.ljust(START, b"\0") + code).ljust(size, b"\0"))
