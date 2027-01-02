# Start from disk twice. The second start must find what the first one saved in Documents.
import os, socket, subprocess, sys, time

def start(log_path):
    if os.path.exists("out/disk.sock"): os.remove("out/disk.sock")
    qemu = subprocess.Popen(["qemu-system-x86_64", "-machine", "q35", "-m", "2G", "-cpu", "Penryn,vendor=GenuineIntel",
        "-display", "none", "-monitor", "none", "-net", "none", "-no-reboot",
        "-serial", "unix:out/disk.sock,server=on,wait=on",
        "-drive", "if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd",
        "-drive", "if=pflash,format=raw,file=out/vars2.fd",
        "-drive", "format=raw,file=out/bootdisk.img",
        "-drive", "format=raw,file=out/rootdisk.img,if=none,id=root",
        "-device", "virtio-blk-pci,drive=root,disable-legacy=off"])
    serial = socket.socket(socket.AF_UNIX)
    for _ in range(50):
        try: serial.connect("out/disk.sock"); break
        except OSError: time.sleep(0.2)
    serial.settimeout(1)
    commands = ["run /bin/home-test", "reboot"]
    seen = b""; asked = 0; end = time.time() + 240; restarting = False
    while time.time() < end:
        try: chunk = serial.recv(4096)
        except socket.timeout: continue
        if not chunk: break
        seen += chunk
        with open(log_path, "ab") as log: log.write(chunk)
        # "reboot" saves to disk first. This machine cannot restart itself, so stop it a little later
        if not restarting and b"MACH Reboot" in seen: restarting = True; end = time.time() + 5
        if seen.count(b"darwinx> ") > asked and commands:
            asked += 1; time.sleep(1)
            for c in commands.pop(0) + "\n":
                serial.sendall(c.encode()); time.sleep(0.05)
    qemu.kill(); qemu.wait()
    return seen

if os.path.exists("out/diskboot.log"): os.remove("out/diskboot.log")
first = start("out/diskboot.log")
second = start("out/diskboot.log")
print(open("out/diskboot.log", errors="replace").read()[-6000:])
checks = {
    "the root is the disk": b"BSD root: disk0" in first,
    "the disk became writable": b"the startup disk is writable" in first,
    "the first start saved a file": b"run number 1" in first,
    "the second start found it": b"run number 2" in second,
}
for name, ok in checks.items(): print("ok  " if ok else "FAIL", name)
sys.exit(0 if all(checks.values()) else 1)
