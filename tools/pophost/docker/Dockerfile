# armhf cross toolchain for ArkOS's 32-bit userland (glibc 2.30): Debian buster = glibc 2.28, gcc 8.
FROM debian:buster
RUN printf "deb http://archive.debian.org/debian buster main\ndeb http://archive.debian.org/debian buster-updates main\ndeb http://archive.debian.org/debian-security buster/updates main\n" > /etc/apt/sources.list \
 && dpkg --add-architecture armhf && apt-get -o Acquire::Check-Valid-Until=false update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      gcc-arm-linux-gnueabihf g++-arm-linux-gnueabihf binutils-arm-linux-gnueabihf libc6-dev-armhf-cross \
      libsdl2-dev:armhf zlib1g-dev:armhf libgles1:armhf libegl1-mesa-dev:armhf make file ca-certificates python3 \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /w
