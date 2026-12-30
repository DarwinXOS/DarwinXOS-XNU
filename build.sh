#!/bin/bash
# Build the DarwinX XNU kernel (x86_64) from the sources in sources/. Run on an Intel macOS 26 machine.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")" && pwd)
W="$ROOT/work"; OUT="$ROOT/out-kernel"; B="$W/darwin-xnu-build"
BLACKTOP_REF=${BLACKTOP_REF:-main}

[ "$(uname -s)" = Darwin ] || { echo "error: XNU can only be built on macOS"; exit 1; }
for t in git curl unzip jq cmake python3 xcodebuild; do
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

# unpack a source zip to $2 as its own git repo (the build script runs git inside it)
seed() {
  local tmp="$W/unzip"; rm -rf "$tmp"; mkdir -p "$tmp"
  local zip=("$ROOT/sources/$1"-*.zip)
  unzip -q "${zip[0]}" -d "$tmp"
  local dir=("$tmp"/*)
  local tag; tag=$(basename "${zip[0]}" .zip); tag=${tag#"$1"-}; tag=${tag//_/.}
  mv "${dir[0]}" "$2"
  git -C "$2" init -q
  git -C "$2" add -A -f
  git -C "$2" -c user.name=darwinx -c user.email=darwinx@localhost commit -qm "$tag"
  git -C "$2" tag "$tag"
  echo "using local source: $tag"
}
for p in xnu bootstrap_cmds dtrace AvailabilityVersions libplatform libdispatch; do seed $p "$B/$p"; done
seed hfs "$W/hfs"
git clone -q --depth 1 --branch libpthread-539.100.4 https://github.com/apple-oss-distributions/libpthread.git "$W/libpthread"

# drivers live in their own (public) repo
DRIVERS_REPO=${DRIVERS_REPO:-${GITHUB_REPOSITORY_OWNER:?set DRIVERS_REPO=owner/darwinxos-drivers}/darwinxos-drivers}
git clone -q --depth 1 "https://github.com/$DRIVERS_REPO.git" "$W/drivers"
echo "drivers commit: $(git -C "$W/drivers" rev-parse HEAD)"

# hook the DarwinX patches into the build script
( cd "$W" && python3 inject.py )

cd "$B"
GITHUB_WORKSPACE="$W" MACOS_VERSION=26.5 KERNEL_CONFIG=RELEASE ARCH_CONFIG=X86_64 MACHINE_CONFIG=NONE \
  ./build.sh 2>&1 | tee "$OUT/build.log"

cd "$B/build/xnu.obj"
find . -type f \( -name kernel -o -name 'kernel.*' \) > "$OUT/files.txt"
test -s "$OUT/files.txt"
tar -czf "$OUT/xnu-kernel.tar.gz" -T "$OUT/files.txt"
echo "done: $OUT/xnu-kernel.tar.gz"
