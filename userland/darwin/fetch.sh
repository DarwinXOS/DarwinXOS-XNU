#!/bin/bash
# download the parts of Darling (github.com/darlinghq/darling) that CoreFoundation and Foundation need
# usage: userland/darwin/fetch.sh <folder>
set -e
COMMIT=77b1de6ecea0fe3eecce104ebb0e76c7b169792d      # fixed, so every build uses the same sources
D=$1
[ -f "$D/.complete" ] && exit 0
rm -rf "$D"
git init -q "$D"
cd "$D"
git remote add origin https://github.com/darlinghq/darling.git
git fetch -q --depth 1 origin $COMMIT
GIT_LFS_SKIP_SMUDGE=1 git checkout -q FETCH_HEAD
export GIT_LFS_SKIP_SMUDGE=1
git submodule update -q --init --depth 1 --jobs 4 $(for m in IOKitUser Libinfo cctools cfnetwork cocotron copyfile \
    corefoundation darlingserver dyld foundation icu libc libclosure libdispatch libmalloc libplatform libpthread \
    libtrace libxml2 libxpc objc4 removefile security syslog xnu; do echo src/external/$m; done)
git -C src/external/corefoundation submodule update -q --init --depth 1 submodules/swift-corelibs-foundation
cd src/external/IOKitUser
git submodule update -q --init --depth 1 darling/submodules/IOGraphics darling/submodules/IOHIDFamily
touch ../../../.complete
