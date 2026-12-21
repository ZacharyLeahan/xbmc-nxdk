#!/usr/bin/env bash
# Brings the XODK 0.1.15-BETA SDK's libxodk.a up to the fixes in sdk-patches/: each patched XODK source file is
# compiled with the SDK's own flags (XODK's make/toolchain.mk and make/sdk.mk) and replaces its object in the
# archive. The first run keeps the release's archive as libxodk.a.stock; later runs start from it, and do nothing
# while the stamp matches. XODK_SOURCE itself is not changed.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
: "${XODK_SDK:?Set XODK_SDK}" "${XODK_SOURCE:?Set XODK_SOURCE}"
lib="$XODK_SDK/lib/libxodk.a"
stamp="$lib.patched"
want=$(cat "$here"/sdk-patches/*.patch | sha256sum | cut -d' ' -f1)
if [[ -f "$stamp" && "$(sed -n 1p "$stamp")" == "$want" && "$(sed -n 2p "$stamp")" == "$(sha256sum < "$lib" | cut -d' ' -f1)" ]]; then
  exit 0
fi
[[ -f "$lib.stock" ]] || cp "$lib" "$lib.stock"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/src"
cp -r "$XODK_SOURCE/src/audio" "$work/src/"
cp "$lib.stock" "$work/libxodk.a"
for patch in "$here"/sdk-patches/*.patch; do
  git -C "$work" apply "$patch"
done
source_root=$(cd "$XODK_SOURCE" && pwd)
compile() { # source file under src, object name in the archive
  clang++ --target=i686-pc-windows-gnu -march=pentium3 -femulated-tls -fno-auto-import -U__MINGW32__ -U__MINGW64__ \
    -nostdinc++ -isystem "$XODK_SDK/include/stdlib/c++/v1" -nostdlibinc -isystem "$XODK_SDK/include" \
    -I"$work/src" -I"$source_root/src" -isystem "$source_root/src/runtime/win32/include" \
    -isystem "$XODK_SDK/include/stdlib" -isystem "$XODK_SDK/include/stdlib/c" \
    -DXODK=1 -D_XBOX=1 -D_LIBCXXABI_DISABLE_VISIBILITY_ANNOTATIONS -D_LIBUNWIND_DISABLE_VISIBILITY_ANNOTATIONS \
    -O2 -g -gdwarf-4 -ffile-prefix-map="$work=." -ffunction-sections -fdata-sections -std=gnu++23 \
    --embed-dir="$work/src/audio/dsp" -Wno-c23-extensions -c -o "$work/$2" "$work/src/$1"
  llvm-ar r "$work/libxodk.a" "$work/$2"
}
compile audio/apu/engine.cpp engine.cpp.o
llvm-ranlib "$work/libxodk.a"
cp "$work/libxodk.a" "$lib"
printf '%s\n%s\n' "$want" "$(sha256sum < "$lib" | cut -d' ' -f1)" > "$stamp"
echo "patched $lib"
