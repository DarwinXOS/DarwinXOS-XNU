# DarwinX plan

Goal: run Mac apps on an XNU-based OS. No Mac is available, so GitHub Actions builds and tests.

| Step | Work | Status |
|---|---|---|
| 1 | Run a static program from the shell | Passed on the kernel |
| 2 | dyld starts a dynamic program and loads a library | Passed on the kernel |
| 3 | A Mac-built `hello-c` runs unchanged | Passed on the kernel |
| 4a | Library chains, startup functions, chained fixups, basic C library | Passed on the kernel |
| 4b-1 | Threads, locks, thread-local storage (`/bin/threads`) | To be tested |
| 4b-2 | Build Apple's objc4 runtime; add what it needs | Next |
| 4c | CoreFoundation and Foundation, so a Mac-built `hello-objc` runs | |
| 5 | Screen driver, window server, AppKit (see the darwinxos-cocotron fork) | |

## Notes
- `userland/` holds our own dyld and libSystem. They are not Apple's code.
- Limits: no floating point in `printf`, no condition variables, no errno, no dlopen.
  Locks and `pthread_join` wait in a loop.
- Do not copy binaries out of macOS. Build from open sources.
- Open item: the CI step "Check the disk was read" failed once; not yet investigated.
