#!/bin/bash
# Build the DarwinX XNU kernel (x86_64) from Apple's open sources. Run on an Intel macOS 26 machine.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")" && pwd)
W="$ROOT/work"; OUT="$ROOT/out-kernel"; B="$W/darwin-xnu-build"
BLACKTOP_REF=${BLACKTOP_REF:-main}

[ "$(uname -s)" = Darwin ] || { echo "error: XNU can only be built on macOS"; exit 1; }
for t in git curl jq cmake python3 xcodebuild; do
  command -v $t >/dev/null || { echo "error: missing tool: $t"; exit 1; }
done

rm -rf "$W" "$OUT"; mkdir -p "$W/stubs" "$OUT"
cp "$ROOT"/darwinx/* "$W/"

# the build script insists on gum, xcodes and ninja being present; gum and xcodes are not used here
for t in gum xcodes ninja; do
  command -v $t >/dev/null || { printf '#!/bin/sh\nexit 0\n' > "$W/stubs/$t"; chmod +x "$W/stubs/$t"; }
done
export PATH="$PATH:$W/stubs"

git clone -q https://github.com/blacktop/darwin-xnu-build.git "$B"
git -C "$B" checkout -q "$BLACKTOP_REF"
echo "darwin-xnu-build commit: $(git -C "$B" rev-parse HEAD)"

# Apple sources, downloaded at fixed versions (the build script skips folders that already exist)
apple() {
  git clone -q --depth 1 --branch "$1" "https://github.com/apple-oss-distributions/${1%-*}.git" "$2"
  echo "Apple source: $1"
}
for t in xnu-12377.121.6 bootstrap_cmds-138 dtrace-413 AvailabilityVersions-157.2 \
         libplatform-375.120.2 libdispatch-1542.100.32; do
  apple $t "$B/${t%-*}"
done
apple hfs-715.120.4 "$W/hfs"
git clone -q --depth 1 --branch libpthread-539.100.4 https://github.com/apple-oss-distributions/libpthread.git "$W/libpthread"

# hook the DarwinX patches into the build script
( cd "$W" && python3 inject.py )

cd "$B"
# when testing drivers, keep compiling after an error so one run shows all of them
if [ "${STORAGE:-0}" = 1 ]; then export MAKEFLAGS=-k; fi
echo "Building (full output goes to out-kernel/build.log, about 30 minutes)"
if ! GITHUB_WORKSPACE="$W" MACOS_VERSION=26.5 KERNEL_CONFIG=RELEASE ARCH_CONFIG=X86_64 MACHINE_CONFIG=NONE \
    ./build.sh > "$OUT/build.log" 2>&1; then
  # warnings are left out so the errors stay visible
  grep -E -A4 'fatal error|: error:|Undefined symbols|duplicate symbol' "$OUT/build.log" | head -n 300 > "$OUT/errors.txt" || true
  echo "===== BUILD FAILED: errors ====="; cat "$OUT/errors.txt"
  echo "===== last lines ====="; grep -v 'warning:' "$OUT/build.log" | tail -n 30 | cut -c1-400
  exit 1
fi
grep DARWINX "$OUT/build.log" || true

cd "$B/build/xnu.obj"
find . -type f \( -name kernel -o -name 'kernel.*' \) > "$OUT/files.txt"
test -s "$OUT/files.txt"
tar -czf "$OUT/xnu-kernel.tar.gz" -T "$OUT/files.txt"
echo "done: $OUT/xnu-kernel.tar.gz"
