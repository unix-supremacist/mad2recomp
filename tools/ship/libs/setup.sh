# setup.sh 32|64: what the library builds need, in a debian:bookworm container
set -e; B=${1:-32}
dpkg --add-architecture i386; apt-get update -qq
P="libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev libdecor-0-dev libegl-dev libgles-dev libgl-dev libdrm-dev libgbm-dev libudev-dev libdbus-1-dev libasound2-dev libpulse-dev libpipewire-0.3-dev libsndio-dev libusb-1.0-0-dev libthai-dev libfribidi-dev liburing-dev"
[ $B = 32 ] && { A=:i386; M="gcc-multilib g++-multilib gcc-mingw-w64-i686"; }
[ $B = 64 ] && M=gcc-mingw-w64-x86-64
DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends gcc g++ $M cmake ninja-build pkg-config bison flex xz-utils make libwayland-bin wayland-protocols spirv-headers libvulkan-dev perl libjson-perl $(for p in $P; do echo $p$A; done) > /tmp/apt.log 2>&1 || { tail -5 /tmp/apt.log; exit 1; }
echo ok
