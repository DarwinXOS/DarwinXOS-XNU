# DarwinX plan

Goal: run Mac apps on an XNU-based OS. No Mac is available, so GitHub Actions builds and tests.

| Step | Work | Status |
|---|---|---|
| 1 | Run a static program from the shell | Passed on the kernel |
| 2 | dyld starts a dynamic program and loads a library | Passed on the kernel |
| 3 | A Mac-built `hello-c` runs unchanged | Passed on the kernel |
| 4a | Library chains, startup functions, chained fixups, basic C library | Passed on the kernel |
| 4b-1 | Threads, locks, thread-local storage (`/bin/threads`) | Passed on the kernel |
| 4b-2 | Apple's objc4 runtime (`/bin/objc-test`) | Passed on the kernel |
| 4c-1 | A Mac-built `hello-objc` runs, with small CoreFoundation and Foundation of our own | Passed on the kernel |
| 4c-2 | Real CoreFoundation and Foundation, from the Darling project (`userland/darwin`) | Passed on the kernel |
| 4c-3a | Real files and folders (`/bin/files-test`) | Passed on the kernel |
| 4c-3b | User folders, and a startup disk that can be written (`/bin/home-test`) | Test on the kernel |
| 4c-3 | Replace the `missing:` placeholders with real functions as apps need them | |
| 5 | Screen driver, window server, AppKit (see the darwinxos-cocotron fork) | |

## Notes
- `userland/` holds our own dyld and libSystem. They are not Apple's code.
- `libobjc.A.dylib` is built from Apple's objc4-951.7, and the Blocks runtime from libclosure-96
  (APSL licence). `userland/objc/build.sh` downloads them; `userland/objc/include/` stands in for the macOS SDK.
- Objective-C limits: `@throw` stops the program, `imp_implementationWithBlock` does not work,
  old method caches are never freed, and Foundation has only `NSLog` and constant strings.
- Limits: no floating point in `printf`, no condition variables, a single shared errno, no dlopen.
  Locks and `pthread_join` wait in a loop.
- Do not copy binaries out of macOS. Build from open sources.
- Open item: the CI step "Check the disk was read" failed once; not yet investigated.
