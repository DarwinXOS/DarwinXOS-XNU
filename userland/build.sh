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
for p in libsystem libsystem_more libsystem_cf libsystem_files pthread dyld_api; do
  clang -target x86_64-apple-macos10.15 -ffreestanding -fno-stack-protector -fno-builtin -fblocks -O1 -Wall $EXTRA -c userland/$p.c -o out/$p.o
done
bash userland/objc/build.sh                     # Apple's Objective-C and Blocks runtimes
lld -flavor darwin -arch x86_64 -platform_version macos 10.15 10.15 -dylib -install_name /usr/lib/libSystem.B.dylib \
  -o out/libSystem.B.dylib out/libsystem.o out/libsystem_more.o out/pthread.o out/dyld_api.o out/libsystem_cf.o out/libsystem_files.o out/objc/blocks/*.o
lld -flavor darwin -arch x86_64 -platform_version macos 10.15 10.15 -dylib -install_name /usr/lib/libobjc.A.dylib \
  -o out/libobjc.A.dylib out/objc/obj/*.o out/libSystem.B.dylib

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
# an Objective-C program
$CC -Wno-objc-root-class -fobjc-arc -fblocks -fobjc-runtime=macosx-10.15 -Iout/objc/include -c userland/tests/objc.m -o out/objc-test.o
$LD $OLD -o out/objc-test out/objc-test.o out/libobjc.A.dylib out/libSystem.B.dylib
# CoreFoundation and Foundation, from the Darling project (downloads its sources the first time)
python3 -I userland/darwin/build.py
$CC -fobjc-arc -fobjc-runtime=macosx-10.15 -Iout/objc/include -c userland/tests/foundation.m -o out/foundation-test.o
$LD $OLD -o out/foundation-test out/foundation-test.o out/Foundation out/CoreFoundation out/libobjc.A.dylib out/libSystem.B.dylib
$CC -fobjc-arc -fobjc-runtime=macosx-10.15 -c userland/tests/cf.m -o out/cf-test.o
$LD $OLD -o out/cf-test out/cf-test.o out/Foundation out/CoreFoundation out/libobjc.A.dylib out/libSystem.B.dylib
$CC -fobjc-arc -fobjc-runtime=macosx-10.15 -c userland/tests/files.m -o out/files-test.o
$LD $OLD -o out/files-test out/files-test.o out/Foundation out/CoreFoundation out/libobjc.A.dylib out/libSystem.B.dylib
$CC -fobjc-arc -fobjc-runtime=macosx-10.15 -c userland/tests/home.m -o out/home-test.o
$LD $OLD -o out/home-test out/home-test.o out/Foundation out/CoreFoundation out/libobjc.A.dylib out/libSystem.B.dylib
