#!/bin/bash
# boot with the root file system on the virtio disk (run after test.sh)
cp /usr/share/OVMF/OVMF_VARS_4M.fd out/vars2.fd
python3 boot/disktest.py
