#!/bin/bash
# usage: boot/test.sh path/to/kernel   (run on Linux)
set -e
[ -f "$1" ] || { echo "kernel file not found"; exit 1; }
mkdir -p out
clang -target x86_64-unknown-windows -ffreestanding -fshort-wchar -mno-red-zone -mno-stack-arg-probe -O2 -Wall -c boot/loader.c -o out/loader.obj
lld-link /subsystem:efi_application /entry:efi_main /nodefaultlib /out:out/BOOTX64.EFI out/loader.obj
rm -f out/disk.img
truncate -s 256M out/disk.img
mformat -i out/disk.img -F ::
mmd -i out/disk.img ::/EFI ::/EFI/BOOT
mcopy -i out/disk.img out/BOOTX64.EFI ::/EFI/BOOT/
mcopy -i out/disk.img "$1" ::/kernel

# our first program: a tiny shell. XNU runs the RAM disk itself as /sbin/launchd (mockfs)
cat > out/shell.c <<'C'
/* DarwinX OS shell: one static program, no libSystem, no dyld */
typedef unsigned long size_t;
static long sys(long n, long a, long b, long c) {
    long r; unsigned char failed;
    register long r10 __asm__("r10") = 0;
    __asm__ volatile("syscall; setc %1" : "=a"(r), "=qm"(failed), "+d"(c)
                     : "a"(0x2000000 | n), "D"(a), "S"(b), "r"(r10) : "rcx", "r11", "r8", "r9", "memory");
    return failed ? -r : r;
}
static long sys4(long n, long a, long b, long c, long d) {
    long r; unsigned char failed;
    register long r10 __asm__("r10") = d;
    __asm__ volatile("syscall; setc %1" : "=a"(r), "=qm"(failed), "+d"(c)
                     : "a"(0x2000000 | n), "D"(a), "S"(b), "r"(r10) : "rcx", "r11", "r8", "r9", "memory");
    return failed ? -r : r;
}
static void say_to(long con, const char *s) { size_t n = 0; while (s[n]) n++; sys(4, con, (long)s, n); }
struct entry { unsigned long ino, seek; unsigned short reclen, namlen; unsigned char type; char name[]; };
static void list(long con, const char *path) {
    char buf[1024]; long base = 0, n, fd = sys(5, (long)path, 0, 0);
    if (fd < 0) { say_to(con, "no such folder\n"); return; }
    register long r10 __asm__("r10") = (long)&base;
    for (;;) {                                             /* getdirentries64 */
        unsigned char failed;
        __asm__ volatile("syscall; setc %1" : "=a"(n), "=qm"(failed) : "a"(0x2000000 | 344), "D"(fd),
                         "S"(buf), "d"((long)sizeof buf), "r"(r10) : "rcx", "r11", "memory");
        if (failed || n <= 0) break;
        for (long i = 0; i < n; ) {
            struct entry *e = (struct entry *)(buf + i);
            if (e->name[0] != '.') { say_to(con, e->name); say_to(con, e->type == 4 ? "/  " : "  "); }
            if (!e->reclen) break;
            i += e->reclen;
        }
    }
    say_to(con, "\n");
    sys(6, fd, 0, 0);
}
static int begins(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static int is(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }

/* fork returns twice: the second value (rdx) is 1 in the child */
static long sys_fork(long *is_child) {
    long r, d; unsigned char failed;
    __asm__ volatile("syscall; setc %1" : "=a"(r), "=qm"(failed), "=d"(d)
                     : "a"(0x2000000 | 2) : "rcx", "rsi", "rdi", "r8", "r9", "r10", "r11", "memory");
    *is_child = d;
    return failed ? -r : r;
}
/* XNU starts with a disk read-only. When the root is the real disk (not the RAM disk), switch it to writable.
 * The kernel calls the root's device only "root_device", so compare device numbers instead */
static void writable_root(long con) {
    int root[36], disk[36];                                /* struct stat: device at 0, a device file's number at 24 */
    volatile unsigned long args[16];
    if (sys(338, (long)"/", (long)root, 0) < 0 || sys(338, (long)"/dev/disk0", (long)disk, 0) < 0) return;
    if (root[0] != disk[6]) return;                        /* the root is something else */
    for (int i = 0; i < 16; i++) args[i] = ~0UL;           /* "keep the current setting" */
    args[0] = (unsigned long)"/dev/disk0";
    long r = sys4(167, (long)"hfs", (long)"/", 0x10000 /* MNT_UPDATE */, (long)args);
    if (r < 0) { char e[] = "cannot make the disk writable, error 00\n"; e[37] += -r / 10 % 10; e[38] += -r % 10; say_to(con, e); }
    else say_to(con, "the startup disk is writable\n");
}
static void run(long con, const char *path) {
    long child, pid = sys_fork(&child);
    if (child) {
        for (long fd = 0; fd < 3; fd++) if (fd != con) sys(90, con, fd, 0);   /* dup2 */
        const char *argv[] = { path, 0 };
        const char *envp[] = { "HOME=/Users/darwinx", "USER=darwinx", "LOGNAME=darwinx", "TMPDIR=/tmp",
                               "PATH=/usr/bin:/bin:/usr/sbin:/sbin", 0 };
        long r = sys(59, (long)path, (long)argv, (long)envp);                  /* execve */
        char e[] = "exec failed, error 00\n"; e[19] += -r / 10 % 10; e[20] += -r % 10;
        say_to(con, e);
        sys(1, 127, 0, 0);                                                     /* exit */
    }
    if (pid < 0) { say_to(con, "fork failed\n"); return; }
    int status = 0;
    if (sys4(7, pid, (long)&status, 0, 0) < 0) { say_to(con, "wait failed\n"); return; }
    char m[] = "[exit 000]\n";
    int code = status & 127 ? status & 127 : (status >> 8) & 255;
    m[6] += code / 100; m[7] += code / 10 % 10; m[8] += code % 10;
    if (status & 127) { say_to(con, "killed by signal "); }
    say_to(con, m);
}

__attribute__((section(".text.start"), force_align_arg_pointer, noreturn)) void _start(void) {
    char line[128];
#define say(s) say_to(con, s)
    long con = sys(5, (long)"/dev/console", 2, 0);              /* open, read+write */
    say("\n*** Hello from DarwinX OS userland! ***\ntype 'help' for commands.\n\n");
    writable_root(con);
    for (;;) {
        say("darwinx> ");
        long n = sys(3, con, (long)line, sizeof line - 1);  /* read one line */
        if (n <= 0) continue;
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) n--;
        line[n] = 0;
        if (!n) continue;
        if (is(line, "help"))        say("commands: help, about, echo <text>, ls [folder], cd <folder>, cat <file>, run <file>, write <file> <text>, mount, umount, mkdir, rmdir, rm, mv, reboot, halt\n");
        else if (begins(line, "run ")) run(con, line + 4);
        else if (is(line, "ls"))     list(con, ".");
        else if (begins(line, "ls ")) list(con, line + 3);
        else if (begins(line, "cd ")) { if (sys(12, (long)(line + 3), 0, 0) < 0) say("no such folder\n"); }
        else if (begins(line, "cat ")) {
            char buf[256]; long got, fd = sys(5, (long)(line + 4), 0, 0);
            if (fd < 0) say("no such file\n");
            else { while ((got = sys(3, fd, (long)buf, sizeof buf)) > 0) sys(4, con, (long)buf, got); sys(6, fd, 0, 0); }
        }
        else if (is(line, "mount")) {                  /* the virtio disk, read-write, on /tmp */
            volatile unsigned long args[16];
            for (int i = 0; i < 16; i++) args[i] = 0;
            args[0] = (unsigned long)"/dev/disk0";
            long r = sys4(167, (long)"hfs", (long)"/tmp", 0, (long)args);
            if (r < 0) { char e[] = "mount failed, error 00\n"; e[20] += -r / 10 % 10; e[21] += -r % 10; say(e); }
            else say("mounted /dev/disk0 on /tmp\n");
        }
        else if (is(line, "umount")) {
            if (sys(159, (long)"/tmp", 0, 0) < 0) say("umount failed (leave /tmp first: cd /)\n");
            else say("unmounted /tmp, safe to close\n");
        }
        else if (begins(line, "write ")) {                 /* write <file> <text> */
            char *path = line + 6, *text = path;
            while (*text && *text != ' ') text++;
            if (!*text) { say("use: write <file> <text>\n"); continue; }
            *text++ = 0;
            long fd = sys(5, (long)path, 0x601, 0644);     /* write, create, truncate */
            if (fd < 0) { say("cannot open file\n"); continue; }
            long len = 0; while (text[len]) len++;
            int ok = sys(4, fd, (long)text, len) == len && sys(4, fd, (long)"\n", 1) == 1;
            sys(6, fd, 0, 0);
            sys(36, 0, 0, 0);                              /* sync */
            say(ok ? "saved\n" : "write failed\n");
        }
        else if (begins(line, "mkdir ")) say(sys(136, (long)(line + 6), 0755, 0) < 0 ? "mkdir failed\n" : "ok\n");
        else if (begins(line, "rmdir ")) say(sys(137, (long)(line + 6), 0, 0) < 0 ? "rmdir failed\n" : "ok\n");
        else if (begins(line, "rm "))    say(sys(10, (long)(line + 3), 0, 0) < 0 ? "rm failed\n" : "ok\n");
        else if (begins(line, "mv ")) {                    /* mv <from> <to> */
            char *from = line + 3, *to = from;
            while (*to && *to != ' ') to++;
            if (!*to) { say("use: mv <from> <to>\n"); continue; }
            *to++ = 0;
            say(sys(128, (long)from, (long)to, 0) < 0 ? "mv failed\n" : "ok\n");
        }
        else if (is(line, "halt")) { sys(55, 8, 0, 0); say("halt failed\n"); }
        else if (is(line, "about"))  say("DarwinX OS: our own boot loader, XNU kernel and shell\n");
        else if (line[0] == 'e' && line[1] == 'c' && line[2] == 'h' && line[3] == 'o' && line[4] == ' ') {
            say(line + 5); say("\n");
        } else if (is(line, "reboot")) { say("rebooting...\n"); sys(55, 0, 0, 0); say("reboot failed\n"); }
        else { say("unknown command: "); say(line); say("\n"); }
    }
}
C
cat > out/hello.c <<'C'
/* first program started by the shell: static, no libSystem, no dyld */
__attribute__((section(".text.start"), force_align_arg_pointer, noreturn)) void _start(void) {
    static const char msg[] = "Hello from a program on DarwinX!\n";
    long r;
    __asm__ volatile("syscall" : "=a"(r) : "a"(0x2000004), "D"(1L), "S"(msg), "d"(sizeof msg - 1)
                     : "rcx", "r11", "memory");                          /* write */
    __asm__ volatile("syscall" : "=a"(r) : "a"(0x2000001), "D"(0L) : "rcx", "r11", "memory"); /* exit */
    __builtin_unreachable();
}
C
cat > out/shell.ld <<'LD'
SECTIONS { . = 0x100000000 + 0x200; .text : { *(.text.start) *(.text*) *(.rodata*) } /DISCARD/ : { *(.note*) *(.comment) *(.eh_frame) } }
LD
for p in shell hello; do
  clang -target x86_64-linux-gnu -ffreestanding -fno-pic -mcmodel=large -fno-stack-protector -fno-asynchronous-unwind-tables -mno-red-zone -O1 -Wall -c out/$p.c -o out/$p.o
  ld -m elf_x86_64 -T out/shell.ld -e _start out/$p.o -o out/$p.elf
  objcopy -O binary out/$p.elf out/$p.bin
done
python3 - <<'PY'
import struct
base = 0x100000000
start = 0x200                                # code starts here (same as in shell.ld)
def segment(name, addr, vsize, off, fsize, prot):
    return struct.pack("<II16sQQQQIIII", 0x19, 72, name, addr, vsize, off, fsize, prot, prot, 0, 0)
for source, target in (("shell", "launchd"), ("hello", "hello")):
    code = open(f"out/{source}.bin", "rb").read()
    size = (start + len(code) + 4095) // 4096 * 4096
    regs = [0] * 21
    regs[16] = base + start                  # first instruction
    cmds = (segment(b"__PAGEZERO", 0, base, 0, 0, 0) + segment(b"__TEXT", base, size, 0, size, 5)
            + struct.pack("<IIII21Q", 5, 184, 4, 42, *regs))
    header = struct.pack("<8I", 0xfeedfacf, 0x01000007, 3, 2, 3, len(cmds), 1, 0) + cmds
    image = header.ljust(start, b"\0") + code
    open(f"out/{target}", "wb").write(image.ljust(size, b"\0"))
PY
bash userland/build.sh
# make the root disk: a small HFS+ volume laid out like macOS
sudo modprobe hfsplus 2>/dev/null || { sudo apt-get install -y "linux-modules-extra-$(uname -r)" >/dev/null && sudo modprobe hfsplus; }
rm -f out/ramdisk; truncate -s 15M out/ramdisk          # the loader takes up to 16M
mkfs.hfsplus -v DarwinX out/ramdisk >/dev/null
mkdir -p out/root && sudo mount -t hfsplus -o loop out/ramdisk out/root
sudo mkdir -p out/root/{sbin,bin,dev,etc,tmp,usr/lib}
sudo cp out/launchd out/root/sbin/launchd && sudo chmod 755 out/root/sbin/launchd
# the folders a Mac has, with one user
sudo mkdir -p out/root/Applications out/root/Library out/root/System/Library out/root/private
for f in Desktop Documents Downloads Movies Music Pictures Public Library/Preferences "Library/Application Support" Library/Caches; do
  sudo mkdir -p "out/root/Users/darwinx/$f"
done
sudo cp out/home-test out/root/bin/ && sudo chmod 755 out/root/bin/home-test
sudo cp out/hello out/root/bin/hello && sudo chmod 755 out/root/bin/hello
sudo cp out/dyld out/root/usr/lib/dyld && sudo cp out/hello-dyn out/root/bin/hello-dyn
sudo chmod 755 out/root/usr/lib/dyld out/root/bin/hello-dyn
sudo cp out/libSystem.B.dylib out/root/usr/lib/libSystem.B.dylib
sudo cp userland/tests/hello-c out/root/bin/hello-c          # built by clang on a Mac
sudo chmod 755 out/root/usr/lib/libSystem.B.dylib out/root/bin/hello-c
sudo cp out/libgreet.dylib out/root/usr/lib/libgreet.dylib
sudo cp out/demo out/demo-chained out/threads out/root/bin/
sudo chmod 755 out/root/usr/lib/libgreet.dylib out/root/bin/demo out/root/bin/demo-chained out/root/bin/threads
sudo cp out/libobjc.A.dylib out/root/usr/lib/libobjc.A.dylib
sudo cp out/objc-test out/root/bin/objc-test
sudo chmod 755 out/root/usr/lib/libobjc.A.dylib out/root/bin/objc-test
CF=out/root/System/Library/Frameworks/CoreFoundation.framework/Versions/A
FN=out/root/System/Library/Frameworks/Foundation.framework/Versions/C
sudo mkdir -p $CF $FN
sudo cp out/CoreFoundation $CF/ && sudo cp out/Foundation $FN/
sudo cp out/foundation-test out/root/bin/
sudo cp userland/tests/hello-objc out/root/bin/hello-objc      # built by clang on a Mac
sudo cp out/cf-test out/root/bin/ && sudo chmod 755 out/root/bin/cf-test
sudo cp out/files-test out/root/bin/ && sudo chmod 755 out/root/bin/files-test
sudo chmod 755 $CF/CoreFoundation $FN/Foundation out/root/bin/foundation-test out/root/bin/hello-objc
echo "Welcome to DarwinX OS. This file is on an HFS+ disk." | sudo tee out/root/etc/motd >/dev/null
# the same files on a bigger disk, for starting from disk: there is room to save things
rm -f out/rootdisk.img; truncate -s 256M out/rootdisk.img
mkfs.hfsplus -v DarwinX out/rootdisk.img >/dev/null
mkdir -p out/rootdisk && sudo mount -t hfsplus -o loop out/rootdisk.img out/rootdisk
sudo cp -a out/root/. out/rootdisk/
sudo umount out/rootdisk
sudo umount out/root
mcopy -i out/disk.img out/ramdisk ::/ramdisk
# a second setup with no RAM disk: the root file system is on the virtio disk
cp out/disk.img out/bootdisk.img && mdel -i out/bootdisk.img ::/ramdisk
cp /usr/share/OVMF/OVMF_VARS_4M.fd out/vars.fd
cat > out/where.py <<'PY'
# After 45 s, ask the virtual CPU where it is and turn addresses into kernel function names.
import socket, time, re, struct, bisect, sys
VBASE = 0xffffff8000000000
# the serial line: record everything, and type commands when the shell asks
ser = socket.socket(socket.AF_UNIX)
for _ in range(50):
    try: ser.connect("out/ser.sock"); break
    except OSError: time.sleep(0.2)
ser.settimeout(1)
commands = ["help", "ls /", "cat /etc/motd", "run /bin/hello", "run /bin/hello-dyn", "run /bin/hello-c", "run /bin/demo", "run /bin/demo-chained", "run /bin/threads", "run /bin/objc-test", "run /bin/foundation-test", "run /bin/hello-objc", "run /bin/cf-test", "run /bin/home-test", "cd /etc", "ls", "cd /", "mount", "cat /tmp/hello.txt", "run /bin/files-test", "write /tmp/note.txt saved by DarwinX", "cat /tmp/note.txt", "mkdir /tmp/dir", "write /tmp/a.txt moved", "mv /tmp/a.txt /tmp/dir/b.txt", "write /tmp/gone.txt x", "rm /tmp/gone.txt", "ls /tmp", "umount", "reboot"]
seen = b""; asked = 0; end = time.time() + 360
with open("out/serial.log", "wb") as log:
    while time.time() < end:
        try: chunk = ser.recv(4096)
        except socket.timeout: continue
        if not chunk: break
        log.write(chunk); log.flush(); seen += chunk
        if seen.count(b"darwinx> ") > asked and commands:
            asked += 1; time.sleep(1)
            for ch in commands.pop(0) + "\n":
                ser.sendall(ch.encode()); time.sleep(0.05)
        if b"rebooting..." in seen: end = min(end, time.time() + 8)
s = socket.socket(socket.AF_UNIX); s.connect("out/mon.sock"); s.settimeout(3)
def ask(cmd):
    s.sendall((cmd + "\n").encode()); time.sleep(1); got = b""
    try:
        while not got.rstrip().endswith(b"(qemu)"): got += s.recv(65536)
    except OSError: pass
    text = re.sub(r"\x1b\[[0-9;]*[A-Za-z]", "", got.decode(errors="replace")).replace("\r", "")
    return "\n".join(l for l in text.split("\n")[1:] if l.strip() != "(qemu)")
def symbols(path):
    d = open(path, "rb").read(); off = 32; out = []
    for _ in range(struct.unpack_from("<I", d, 16)[0]):
        cmd, size = struct.unpack_from("<II", d, off)
        if cmd == 2:
            so, n, st, _ = struct.unpack_from("<IIII", d, off + 8)
            for i in range(n):
                x, typ, _, _, val = struct.unpack_from("<IBBHQ", d, so + 16 * i)
                if typ & 0xe0 == 0 and typ & 0x0e == 0x0e and val >= VBASE:
                    out.append((val, d[st + x:d.index(b"\0", st + x)].decode(errors="replace")))
        off += size
    return sorted(out)
syms = symbols(sys.argv[1]); keys = [v for v, _ in syms]
def name(a):
    if a < 0x2000000: a += VBASE      # still running at the physical address
    i = bisect.bisect_right(keys, a) - 1
    return f"{syms[i][1]}+{a - keys[i]:#x}" if i >= 0 and a - keys[i] < 0x10000 else None
regs = ask("info registers"); code = ask("x/6i $pc"); stack = ask("x/48gx $sp")
print("\n--- Where the CPU is ---"); print("Kernel symbols:", len(syms))
print("\n".join(l for l in regs.split("\n") if re.match(r"(RIP|EIP|RSP|ESP|CR[0234]|EFER)", l) or "EFER=" in l))
m = re.search(r"[RE]IP=([0-9a-f]+)", regs)
if m: print("Function:", name(int(m.group(1), 16)))
print(code); print("Names found on the stack:")
for w in re.findall(r"0x([0-9a-f]{16})", stack):
    v = int(w, 16)
    if v >= VBASE and name(v): print("  ", w, name(v))
# 1) the first CPU errors (exceptions) that happened inside the kernel
print("\n--- First errors inside the kernel ---")
seen = 0
log = open("out/qemu.log", errors="replace").read().split("\n")
for i, line in enumerate(log):
    m = re.search(r"v=([0-9a-f]{2}) e=([0-9a-f]+) i=(\d) cpl=\d IP=[0-9a-f]+:([0-9a-f]+)", line)
    if not m or int(m.group(1), 16) > 31 or m.group(3) != "0": continue
    ip = int(m.group(4), 16)
    if not (ip >= VBASE or 0x100000 <= ip < 0x2000000): continue
    cr2 = re.search(r"CR2=([0-9a-f]+)", " ".join(log[i:i + 25]))
    print("error", int(m.group(1), 16), "code", m.group(2), "at", hex(ip), name(ip), "address touched:", cr2.group(1) if cr2 else "?")
    print("\n".join(l for l in log[i + 1:i + 12] if re.match(r"(RAX|RSI|R8 |R12)", l)))
    seen += 1
    if seen == 4: break
if not seen: print("none")
# 2) text messages that the stopped kernel still holds on its stack
print("\n--- Messages found on the stack ---")
data = open(sys.argv[1], "rb").read(); segs = []; off = 32
for _ in range(struct.unpack_from("<I", data, 16)[0]):
    cmd, size = struct.unpack_from("<II", data, off)
    if cmd == 0x19:
        va, vs, fo, fs = struct.unpack_from("<QQQQ", data, off + 24)
        segs.append((va, fs, fo))
    off += size
shown = set()
for w in re.findall(r"0x([0-9a-f]{16})", ask("x/600gx $sp")):
    v = int(w, 16)
    for va, fs, fo in segs:
        if va <= v < va + fs and v not in shown:
            shown.add(v)
            x = re.match(rb"[\x20-\x7e\n\t]{6,200}\x00", data[fo + v - va:fo + v - va + 201])
            if x: print("  ", repr(x.group(0)[:-1].decode()))
s.sendall(b"quit\n")
PY
rm -f out/mon.sock out/ser.sock out/serial.log
# second disk for the virtio driver: HFS+ with one file on it
rm -f out/data.img; truncate -s 16M out/data.img
mkfs.hfsplus -v Data out/data.img >/dev/null
mkdir -p out/data && sudo mount -t hfsplus -o loop out/data.img out/data
echo "Hello! This text was read from the virtio disk." | sudo tee out/data/hello.txt >/dev/null
sudo umount out/data
qemu-system-x86_64 -machine q35 -m 2G -cpu Penryn,vendor=GenuineIntel -display none \
  -no-reboot -no-shutdown -d int,cpu_reset -D out/qemu.log -serial unix:out/ser.sock,server=on,wait=on -monitor unix:out/mon.sock,server,nowait -net none \
  -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd \
  -drive if=pflash,format=raw,file=out/vars.fd \
  -drive format=raw,file=out/disk.img \
  -drive format=raw,file=out/data.img,if=none,id=data \
  -device virtio-blk-pci,drive=data,disable-legacy=off &
qpid=$!
python3 out/where.py "$1" > out/where.log 2>&1 || true
kill $qpid 2>/dev/null || true
cat out/where.log >> out/serial.log
cat out/serial.log
grep -aq "darwinx> " out/serial.log
