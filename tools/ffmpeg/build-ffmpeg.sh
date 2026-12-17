#!/bin/bash
# Builds the setup's converter (port/popclassicandroid/install/ffmpeg): FFmpeg 7.1, static, 64-bit ARM Linux, LGPL
# only, with just what the setup uses: H.264 + AAC in (the game's .mp4 / .m4a), MPEG-1 video + MP2 audio out
# (MPEG program stream for the port's video player, MP2 for its sound player).
# Needs a Debian/Ubuntu PC with gcc-aarch64-linux-gnu (apt install gcc-aarch64-linux-gnu make curl xz-utils).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; mkdir -p "$HERE/build"; cd "$HERE/build"
[ -f ffmpeg-7.1.tar.xz ] || curl -sSfLO https://ffmpeg.org/releases/ffmpeg-7.1.tar.xz
rm -rf src && mkdir src && tar -xJf ffmpeg-7.1.tar.xz -C src --strip-components=1 && cd src
./configure --enable-cross-compile --arch=aarch64 --target-os=linux --cross-prefix=aarch64-linux-gnu- \
  --enable-static --disable-shared --pkg-config-flags=--static --extra-ldflags=-static \
  --disable-everything --disable-autodetect --disable-network --disable-doc --disable-ffplay --disable-ffprobe \
  --enable-ffmpeg --enable-small \
  --enable-decoder=h264,aac --enable-demuxer=mov --enable-parser=h264,aac \
  --enable-encoder=mpeg1video,mp2 --enable-muxer=mpeg1system,mp2 --enable-protocol=file,pipe \
  --enable-filter=scale,aresample,aformat,format,null,anull,pad,setsar,fps \
  --enable-swscale --enable-swresample
make -j"$(nproc)"
aarch64-linux-gnu-strip -o "$HERE/build/ffmpeg" ffmpeg
ls -la "$HERE/build/ffmpeg"
