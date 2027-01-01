#!/bin/bash
# build dyld, libSystem and the dynamic test program into out/ (run from the repository root)
set -e
mkdir -p out
for p in dyld hello_dyn; do
  clang -target x86_64-linux-gnu -ffreestanding -fpie -fno-stack-protector -fno-asynchronous-unwind-tables -fno-builtin -mno-red-zone -O1 -Wall $EXTRA -c userland/$p.c -o out/$p.o
  ld -m elf_x86_64 -T userland/userland.ld -e 0x200 out/$p.o -o out/$p.elf
  objcopy -O binary out/$p.elf out/$p.bin
done
python3 -I userland/mkmacho.py dyld out/dyld.bin out/dyld
python3 -I userland/mkmacho.py program out/hello_dyn.bin out/hello-dyn
# libSystem and the test programs are real Mach-O files, linked by lld
clang -target x86_64-apple-macos10.15 -ffreestanding -fno-stack-protector -fno-builtin -O1 -Wall -c userland/libsystem.c -o out/libsystem.o
clang -target x86_64-apple-macos10.15 -ffreestanding -fno-stack-protector -fno-builtin -O1 -Wall -c userland/pthread.c -o out/pthread.o
lld -flavor darwin -arch x86_64 -platform_version macos 10.15 10.15 -dylib -install_name /usr/lib/libSystem.B.dylib -o out/libSystem.B.dylib out/libsystem.o out/pthread.o

CC="clang -target x86_64-apple-macos10.15 -ffreestanding -fno-stack-protector -fno-builtin -O1 -Wall"
LD="lld -flavor darwin -arch x86_64"
OLD="-platform_version macos 10.15 10.15"
$CC -c userland/tests/libgreet.c -o out/libgreet.o
$CC -c userland/tests/demo.c -o out/demo.o
$LD $OLD -dylib -install_name /usr/lib/libgreet.dylib -o out/libgreet.dylib out/libgreet.o out/libSystem.B.dylib
# the same program twice: classic fixups (old Macs) and chained fixups (newer Macs)
$LD $OLD -o out/demo out/demo.o out/libgreet.dylib out/libSystem.B.dylib
$LD -platform_version macos 12.0 12.0 -fixup_chains -o out/demo-chained out/demo.o out/libgreet.dylib out/libSystem.B.dylib
$CC -c userland/tests/threads.c -o out/threads.o
$LD $OLD -o out/threads out/threads.o out/libSystem.B.dylib
