# DarwinX XNU

Builds the DarwinX kernel: XNU 12377.121.6, x86_64 RELEASE, macOS 26.5 toolchain.

## Build on GitHub (no Mac needed)
Push this folder to a repository (use `git push`, including the hidden `.github` folder),
then open Actions > build-xnu-and-boot. The `kernel` job builds; the `boot` job boots it in QEMU.

## Build on an Intel Mac
Needs Xcode, git, jq and cmake. Run `bash build.sh`.
It downloads and installs Apple's Kernel Debug Kit (asks for sudo).

## Layout
- `darwinx/`  DarwinX patches: test crypto stubs, platform driver, boot fixes, HFS+, pthread
- `drivers/`  IOStorageFamily and our virtio-blk disk driver, compiled into the kernel
- `boot/`     UEFI loader and QEMU test
- `build.sh`  the build

Downloaded at build time: Apple sources (versions listed in `build.sh`), blacktop/darwin-xnu-build and the KDK.
Set `BLACKTOP_REF` to a commit hash to pin the build script.

**Test only:** the crypto stubs give no security and code-signing checks are skipped.

If a build fails, read `errors.txt` in the run artifacts.


The boot test mounts a second (virtio) disk and reads a file from it. At the shell: `mount`, then `cat /tmp/hello.txt` or `write /tmp/note.txt some text`. Type `umount` before closing QEMU. `run-disk.bat` boots with the root file system on the disk.
