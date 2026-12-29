#!/bin/sh
# build_linux32.sh SAREK_DIR OUT [SDL3_HEADERS_ROOT] [WORK]
# Builds the Direct3D 9 library of a DXVK-Sarek v1.15.0 checkout that has tools/android/dxvk-sarek-1.15.0-native.patch applied,
# as a 32-bit Linux shared library (libdxvk_d3d9_sarek.so). Needs meson, ninja, glslangValidator, pkg-config, g++/gcc with -m32,
# and Vulkan/SPIR-V headers (or the checkout's submodules). SDL3_HEADERS_ROOT defaults to the SDL3 headers of this tree.
set -e
SRC=$(realpath "$1"); OUT=$(realpath -m "$2")
SDL3=$(realpath -m "${3:-$(dirname "$0")/../../source/third_party/include}")
W=$(realpath -m "${4:-/dev/shm/dxvk-sarek-build-work}")
mkdir -p "$(dirname "$OUT")" "$W/pc" "$W/build"
printf 'Name: sdl3\nDescription: SDL3\nVersion: 3.4.22\nCflags: -I%s\nLibs: -lSDL3\n' "$SDL3" > "$W/pc/sdl3.pc"
cp "$W/pc/sdl3.pc" "$W/pc/SDL3.pc"
cat > "$W/linux32.ini" <<INI
[binaries]
c = 'gcc'
cpp = 'g++'
ar = 'ar'
strip = 'strip'
pkg-config = 'pkg-config'
pkgconfig = 'pkg-config'
[properties]
pkg_config_libdir = '$W/pc'
[built-in options]
c_args = ['-m32']
cpp_args = ['-m32']
c_link_args = ['-m32']
cpp_link_args = ['-m32', '-static-libgcc', '-static-libstdc++']
[host_machine]
system = 'linux'
cpu_family = 'x86'
cpu = 'i686'
endian = 'little'
INI
[ -f "$W/build/build.ninja" ] || meson setup "$W/build" "$SRC" --cross-file "$W/linux32.ini" -Dbuildtype=release -Denable_dxgi=false -Denable_d3d8=false -Denable_d3d10=false -Denable_d3d11=false -Denable_ddraw=false -Dlib_suffix=_sarek
ninja -C "$W/build" src/d3d9/libdxvk_d3d9_sarek.so
strip --strip-unneeded "$W/build/src/d3d9/libdxvk_d3d9_sarek.so" -o "$OUT"
