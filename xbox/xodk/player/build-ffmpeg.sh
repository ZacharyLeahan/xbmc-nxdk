#!/usr/bin/env bash
set -eu
# Run from the repository root with a clean FFmpeg n9.1 source directory.
export sdk=$(cd "${XODK_SDK:?Set XODK_SDK to the extracted SDK}" && pwd)
export XODK_PLAYER_CC=${XODK_PLAYER_CC:-clang}
prefix=${FFMPEG_PREFIX:-"$PWD/xbox/build/xodk-ffmpeg"}
wrapper="$PWD/xbox/xodk/player/ffmpeg-cc"
assembler="$PWD/xbox/xodk/player/ffmpeg-nasm"
patch_dir="$PWD/xbox/xodk/player"
cd "${1:?Supply the path to the extracted FFmpeg source}"
# Support both clean and previously patched FFmpeg n9.1 source trees.
patches=("$patch_dir/pentium3-idct.patch" "$patch_dir/pentium3-motion.patch")
# The video change builds on the original compact audio index. Recognize a
# completed tree before checking its intermediate audio-only state.
if ! patch -p1 --force --reverse --dry-run --silent < "$patch_dir/avi-video-index.patch"; then
    patches+=("$patch_dir/avi-compact-index.patch" "$patch_dir/avi-video-index.patch")
fi
for xbox_patch in "${patches[@]}"; do
    if patch -p1 --force --forward --dry-run --silent < "$xbox_patch"; then
        patch -p1 --forward --silent < "$xbox_patch"
    elif ! patch -p1 --force --reverse --dry-run --silent < "$xbox_patch"; then
        echo "Cannot apply $xbox_patch to this FFmpeg source tree." >&2
        exit 1
    fi
done
./configure --prefix="$prefix" --arch=x86 --cpu=pentium3 --target-os=none --enable-cross-compile --cc="$wrapper" --ar=llvm-ar --nm=llvm-nm --ranlib=llvm-ranlib --disable-everything --disable-autodetect --disable-network --disable-programs --disable-doc --disable-debug --disable-pthreads --disable-w32threads --disable-os2threads --enable-x86asm --x86asmexe="$assembler" --disable-amd3dnow --disable-amd3dnowext --disable-runtime-cpudetect --disable-inline-asm --disable-sse2 --disable-avdevice --disable-avfilter --enable-swscale --disable-swresample --enable-decoder=mpeg4,mp3float,mp2float,aac,adpcm_ima_xbox,adpcm_ima_wav,pcm_s16le,pcm_u8,flac,wmav1,wmav2,wmv2,wmv1,h264,mpeg1video,mpeg2video --enable-parser=mpeg4video,mpegaudio,flac,h264,mpegvideo --enable-demuxer=avi,asf,xmv,mov,mpegps,mp3,flac --disable-symver
sed -i 's/^#define HAVE_ALIGNED_MALLOC 1$/#define HAVE_ALIGNED_MALLOC 0/' config.h
make -j"${JOBS:-4}" install
