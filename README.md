# DarwinX XNU

Builds the DarwinX kernel: XNU 12377.121.6, x86_64 RELEASE, macOS 26.5 toolchain.

## Build on GitHub (no Mac needed)
Push this folder to a repository (use `git push`, including the hidden `.github` folder),
then open Actions > build-xnu-and-boot. The `kernel` job builds; the `boot` job boots it in QEMU.

## Build on an Intel Mac
Needs Xcode, git, jq and cmake. Run `bash build.sh`.
It downloads and installs Apple's Kernel Debug Kit (asks for sudo).

## Layout
- `sources/`  Apple source zips used for the build
- `darwinx/`  DarwinX patches: test crypto stubs, platform driver, boot fixes, HFS+, pthread
- `drivers/`  drivers compiled into the kernel (IOStorageFamily)
- `boot/`     UEFI loader and QEMU test
- `build.sh`  the build

Still downloaded at build time: blacktop/darwin-xnu-build, Libsystem, libpthread, the KDK.
Set `BLACKTOP_REF` to a commit hash to pin the build script.

**Test only:** the crypto stubs give no security and code-signing checks are skipped.
