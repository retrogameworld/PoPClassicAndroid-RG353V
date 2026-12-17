#!/bin/bash
# Runs INSIDE popa-build-armhf: builds out/pophost (armhf, glibc <= 2.28 symbols) from src/ + out/rt (build-runtime.sh).
set -e
cd /w; ln -sfn /p /w/pmu
[ -f out/rt/libsoloader.a ] || bash build-runtime.sh
T=arm-linux-gnueabihf-
CF="-O2 -g -Wall -Wno-unused-parameter -march=armv7-a -mfpu=neon -mfloat-abi=hard -funwind-tables -I/w/third -I/p/jni/include -I/p/jni"
O=out/host; mkdir -p $O
OBJS=
for f in pophost popjava poptext popaudio popinput popzip popvideo pophooks compat; do ${T}gcc $CF -c src/$f.c -o $O/$f.o; OBJS="$OBJS $O/$f.o"; done
printf '{\n  __gnu_Unwind_Find_exidx;\n  pthread_create;\n};\n' > $O/exports.list
${T}g++ -o out/pophost $OBJS out/rt/libsoloader.a out/rt/libfakejni.a -Wl,--dynamic-list=$O/exports.list \
  -lSDL2 -lz -ldl -lpthread -lm -lrt
cp out/pophost out/pophost.debug; ${T}strip out/pophost
file out/pophost | sed "s|, BuildID[^,]*||"
echo "max glibc: $(${T}objdump -T out/pophost | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)"
${T}objdump -p out/pophost | grep NEEDED
echo BUILD_OK
