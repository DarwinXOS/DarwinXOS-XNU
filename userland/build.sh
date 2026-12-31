#!/bin/bash
# build dyld and the dynamic test program into out/ (run from the repository root)
set -e
mkdir -p out
for p in dyld hello_dyn; do
  clang -target x86_64-linux-gnu -ffreestanding -fpie -fno-stack-protector -fno-asynchronous-unwind-tables -fno-builtin -mno-red-zone -O1 -Wall $EXTRA -c userland/$p.c -o out/$p.o
  ld -m elf_x86_64 -T userland/userland.ld -e 0x200 out/$p.o -o out/$p.elf
  objcopy -O binary out/$p.elf out/$p.bin
done
python3 -I userland/mkmacho.py dyld out/dyld.bin out/dyld
python3 -I userland/mkmacho.py program out/hello_dyn.bin out/hello-dyn
