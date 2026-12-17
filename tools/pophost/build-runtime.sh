#!/bin/bash
# Runs INSIDE popa-build-armhf (/p = pmu-armhf runtime, /w = project): builds libsoloader.a and libfakejni.a
# from portmaster-unity's last-armhf tree for glibc 2.28+ (ArkOS 2.30) into /w/out/rt/.
set -e
T=arm-linux-gnueabihf-
CF="-O2 -g -Wall -march=armv7-a -mfpu=vfpv3-d16 -mfloat-abi=hard -fPIC -funwind-tables"
O=/w/out/rt; mkdir -p $O; cd /p/loader
for f in so_loader.c relayout.c softfp.c fastclock.c bionic_setjmp.S; do ${T}gcc $CF -c $f -o $O/$(basename $f .${f##*.}).o; done
H=../thirdparty/libhybris/hybris
HF="$CF -D_GNU_SOURCE -D_LARGEFILE64_SOURCE -w -Ihybris -I$H/include -I$H/common"
${T}gcc $HF -c hybris_compat.c -o $O/hybris_compat.o
for f in sysconf hooks_shm logging strlcpy strlcat legacy_properties/properties legacy_properties/cache legacy_properties/runtime_cache; do
  ${T}gcc $HF -c $H/common/$f.c -o $O/hybris_$(basename $f).o; done
${T}gcc $HF -c $H/properties/hybris_properties.c -o $O/hybris_hybris_properties.o
${T}g++ $HF -c $H/common/dso_handle_counters.cpp -o $O/hybris_dso.o
rm -f $O/libsoloader.a; ${T}ar rcs $O/libsoloader.a $O/so_loader.o $O/relayout.o $O/softfp.o $O/fastclock.o $O/bionic_setjmp.o $O/hybris_*.o
cd /p/jni
${T}gcc $CF -I/p/jni/include -I/p/jni -c fakejni.c -o $O/fakejni.o
rm -f $O/libfakejni.a; ${T}ar rcs $O/libfakejni.a $O/fakejni.o
echo RUNTIME_OK
