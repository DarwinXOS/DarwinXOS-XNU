#!/bin/bash
# boot with the root file system on the virtio disk (run after test.sh)
cp /usr/share/OVMF/OVMF_VARS_4M.fd out/vars2.fd
qemu-system-x86_64 -machine q35 -m 2G -cpu Penryn,vendor=GenuineIntel -display none -monitor none -net none -no-reboot \
  -serial file:out/diskboot.log \
  -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd \
  -drive if=pflash,format=raw,file=out/vars2.fd \
  -drive format=raw,file=out/bootdisk.img \
  -drive format=raw,file=out/rootdisk.img,if=none,id=root \
  -device virtio-blk-pci,drive=root,disable-legacy=off &
pid=$!
for i in $(seq 180); do grep -a -q "darwinx> " out/diskboot.log 2>/dev/null && break; sleep 1; done
kill $pid 2>/dev/null || true
tail -n 30 out/diskboot.log
grep -a -q "BSD root: disk0" out/diskboot.log && grep -a -q "darwinx> " out/diskboot.log
