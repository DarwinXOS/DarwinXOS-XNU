#!/bin/bash
# build libobjc from Apple's objc4, and the Blocks runtime that libSystem carries.
# run from the repository root: userland/objc/build.sh
set -e
D=$PWD/out/deps
W=$PWD/out/objc
mkdir -p "$D" "$W/obj" "$W/blocks"

# sources, each at a fixed version
fetch() {   # folder repository tag [folders to check out]
    local dir=$1 url=$2 tag=$3; shift 3
    [ -f "$D/$dir/.done" ] && return
    if [ $# = 0 ]; then git clone -q --depth 1 -c advice.detachedHead=false --branch "$tag" "$url" "$D/$dir"
    else
        git clone -q --depth 1 -c advice.detachedHead=false --filter=blob:none --sparse --branch "$tag" "$url" "$D/$dir"
        git -C "$D/$dir" sparse-checkout set "$@"
    fi
    touch "$D/$dir/.done"
}
A=https://github.com/apple-oss-distributions
fetch objc4 $A/objc4.git objc4-951.7
fetch dyld $A/dyld.git dyld-1378
fetch libclosure $A/libclosure.git libclosure-96
fetch xnu $A/xnu.git xnu-12377.121.6 EXTERNAL_HEADERS
fetch llvm https://github.com/llvm/llvm-project.git llvmorg-18.1.8 libcxx/include libunwind/include

# a private copy of the runtime, with two settings changed: no restartable ranges, no Rosetta
rm -rf "$W/src"; cp -r "$D/objc4/runtime" "$W/src"
sed -i 's/define HAVE_TASK_RESTARTABLE_RANGES 1/define HAVE_TASK_RESTARTABLE_RANGES 0/
        s/define OBJC_USE_ROSETTA 1/define OBJC_USE_ROSETTA 0/' "$W/src/objc-config.h"

# headers: our small stand-ins for the macOS SDK, plus the ones Apple publishes
rm -rf "$W/include"; cp -r userland/objc/include "$W/include"
I=$W/include
mkdir -p "$I/objc"
for f in "$W"/src/*.h; do ln -sf "$f" "$I/objc/"; done
ln -sf "$D/libclosure/Block.h" "$D/libclosure/Block_private.h" "$I/"
ln -sf "$D/dyld/include/objc-shared-cache.h" "$I/"
ln -sf "$D/dyld/include/mach-o/dyld.h" "$I/mach-o/"
for f in loader.h nlist.h fat.h fixup-chains.h reloc.h stab.h; do ln -sf "$D/xnu/EXTERNAL_HEADERS/mach-o/$f" "$I/mach-o/"; done
cp "$D/llvm/libunwind/include/libunwind.h" "$D/llvm/libunwind/include/__libunwind_config.h" "$I/"

FLAGS="-target x86_64-apple-macos10.15 -ffreestanding -nostdinc -isystem $I -isystem $(clang -print-resource-dir)/include \
  -idirafter $D/dyld/include -fblocks -fno-stack-protector -fno-builtin -O2 -DNDEBUG=1 -w"
CXX="clang -x objective-c++ -std=gnu++2a -nostdinc++ -isystem $D/llvm/libcxx/include $FLAGS -I$W/src -I$W/src/Threading \
  -fno-sized-deallocation -fno-rtti -fexceptions -fobjc-runtime=macosx -fdollars-in-identifiers -DOS_OBJECT_USE_OBJC=0"

for f in "$W"/src/*.mm; do n=$(basename "${f%.*}"); $CXX -c "$f" -o "$W/obj/$n.o"; done
clang -x objective-c $FLAGS -fobjc-runtime=macosx -I"$W/src" -c "$W/src/objc-magicsel.m" -o "$W/obj/objc-magicsel.o"
for f in "$W"/src/Messengers.subproj/objc-msg-x86_64.s "$W"/src/objc-sel-table.s "$W"/src/objc-blocktramps-x86_64.s; do
    n=$(basename "${f%.*}"); clang $FLAGS -I"$W/src" -c "$f" -o "$W/obj/$n.o"
done
clang $FLAGS -c userland/objc/stubs.c -o "$W/obj/stubs.o"
clang $FLAGS -I"$I" -c userland/objc/blocks.c -o "$W/obj/blocks.o"

# the Blocks runtime goes into libSystem
$CXX -c "$D/libclosure/runtime.cpp" -o "$W/blocks/runtime.o"
clang $FLAGS -c "$D/libclosure/data.c" -o "$W/blocks/data.o"
