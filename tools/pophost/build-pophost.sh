#!/bin/bash
# Builds pophost (32-bit ARM, for ArkOS's armhf userland, glibc 2.28+) on a Linux PC with Docker:
#   bash tools/pophost/build-pophost.sh      -> tools/pophost/out/pophost (copy it to port/popclassicandroid/)
# 1. portmaster-unity (the loader and JNI stand-in) at its last-armhf tag, with its libhybris submodule
# 2. the cross-compiler image (docker/Dockerfile: Debian 10, gcc 8, armhf SDL2 and zlib headers)
# 3. build-runtime.sh (the loader as libsoloader.a / libfakejni.a) and build.sh (pophost) inside it
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; cd "$HERE"
[ -d portmaster-unity ] || { git clone https://github.com/wild1walker/portmaster-unity
  (cd portmaster-unity && git checkout -q last-armhf && git submodule update --init runtime/thirdparty/libhybris); }
docker build -t popa-build-armhf docker
docker run --rm -v "$HERE":/w -v "$HERE/portmaster-unity/runtime":/p -w /w popa-build-armhf bash build.sh
ls -la out/pophost
