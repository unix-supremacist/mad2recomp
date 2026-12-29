#!/bin/bash
# build_libs.sh WORK DXVK_SRC VKD3D_SRC SDL_AAR [arm64-v8a|x86_64 ...]    make android/lib/<abi>/*.so and android/classes.dex again (developers; the finished files are in the tree)
#   WORK       a new folder for everything that is built
#   DXVK_SRC   DXVK 2.5.3 with its submodules (git clone --recursive -b v2.5.3 https://github.com/doitsujin/dxvk), unpatched: a patched copy goes to WORK
#   VKD3D_SRC  the unpacked vkd3d-1.18.tar.xz of dl.winehq.org/vkd3d/source
#   SDL_AAR    SDL3-3.4.22.aar, from SDL3-devel-3.4.22-android.zip of SDL's releases
# Needs the Android SDK (ANDROID_HOME, default ~/Android/Sdk) with an NDK (27.2 used), meson, ninja, glslang, bison and flex.
# DXVK_SAREK_SRC (environment): optional DXVK-Sarek v1.15.0 with its submodules (git clone --recursive -b v1.15.0
#   https://github.com/pythonlover02/DXVK-Sarek); it is patched with dxvk-sarek-1.15.0-native.patch and built too
#   into android/lib/<abi>/libdxvk_d3d9_sarek.so (the Vulkan 1.1 Direct3D 9, chosen by the program on such phones).
set -e
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd); W=$(realpath -m "$1"); DX=$(realpath "$2"); VK=$(realpath "$3"); AAR=$(realpath "$4"); shift 4
SAREK_SRC=${DXVK_SAREK_SRC:-}; [ -z "$SAREK_SRC" ] || SAREK_SRC=$(realpath "$SAREK_SRC")
SDK=${ANDROID_HOME:-$HOME/Android/Sdk}; NDK=${ANDROID_NDK_HOME:-$(ls -d "$SDK"/ndk/* | sort -V | tail -1)}; B=$(ls -d "$NDK"/toolchains/llvm/prebuilt/*/bin); BT=$(ls -d "$SDK"/build-tools/* | sort -V | tail -1)
mkdir -p "$W"; [ -d "$W/sdl" ] || { mkdir "$W/sdl"; (cd "$W/sdl" && unzip -q "$AAR"); }
[ -d "$W/dxvk" ] || { cp -r "$DX" "$W/dxvk"; patch -d "$W/dxvk" -p1 < "$HERE/dxvk-2.5.3-android.patch"; }
if [ -n "$SAREK_SRC" ] && [ ! -d "$W/dxvk-sarek" ]; then
    cp -r "$SAREK_SRC" "$W/dxvk-sarek"; patch -d "$W/dxvk-sarek" -p1 < "$HERE/dxvk-sarek-1.15.0-native.patch"
fi
if [ ! -d "$W/vkd3d" ]; then
    cp -r "$VK" "$W/vkd3d"; cp "$HERE/vkd3d_config.h" "$W/vkd3d/include/config.h"; echo '#define VKD3D_VCS_ID ""' > "$W/vkd3d/include/vkd3d_version.h"
    (cd "$W/vkd3d/libs/vkd3d-shader" && for f in hlsl preproc; do [ -f $f.tab.c ] || bison -d -o $f.tab.c $f.y; [ -f $f.yy.c ] || flex -o $f.yy.c $f.l; done)
fi
for ABI in ${@:-arm64-v8a}; do
    case $ABI in arm64-v8a) M=aarch64;; x86_64) M=x86_64;; *) echo "unknown $ABI"; exit 1;; esac
    CC=$B/$M-linux-android29-clang; OUT=$ROOT/android/lib/$ABI; mkdir -p "$OUT" "$W/pc-$ABI" "$W/vk-$ABI"; SL=$W/sdl/prefab/modules/SDL3-shared/libs/android.$ABI
    for n in sdl3 SDL3; do printf 'Name: sdl3\nDescription: SDL3\nVersion: 3.4.22\nCflags: -I%s\nLibs: -L%s -lSDL3\n' "$W/sdl/prefab/modules/SDL3-Headers/include" "$SL" > "$W/pc-$ABI/$n.pc"; done
    cat > "$W/$ABI.txt" <<X
[binaries]
c = '$CC'
cpp = '$CC++'
ar = '$B/llvm-ar'
strip = '$B/llvm-strip'
pkg-config = '$(command -v pkg-config)'
[properties]
pkg_config_libdir = '$W/pc-$ABI'
needs_exe_wrapper = true
[built-in options]
cpp_link_args = ['-static-libstdc++','-Wl,-z,max-page-size=16384']
c_args = ['-ffile-prefix-map=$NDK=ndk','-ffile-prefix-map=$W=.']
cpp_args = ['-ffile-prefix-map=$NDK=ndk','-ffile-prefix-map=$W=.']
[host_machine]
system = 'android'
cpu_family = '$M'
cpu = '$M'
endian = 'little'
X
    [ -f "$W/dx-$ABI/build.ninja" ] || meson setup "$W/dx-$ABI" "$W/dxvk" --cross-file "$W/$ABI.txt" -Dbuildtype=release -Denable_dxgi=false -Denable_d3d8=false -Denable_d3d10=false -Denable_d3d11=false
    ninja -C "$W/dx-$ABI" src/d3d9/libdxvk_d3d9.so
    if [ -n "$SAREK_SRC" ]; then
        [ -f "$W/sarek-$ABI/build.ninja" ] || meson setup "$W/sarek-$ABI" "$W/dxvk-sarek" --cross-file "$W/$ABI.txt" -Dbuildtype=release -Denable_dxgi=false -Denable_d3d8=false -Denable_d3d10=false -Denable_d3d11=false -Denable_ddraw=false -Dlib_suffix=_sarek
        ninja -C "$W/sarek-$ABI" src/d3d9/libdxvk_d3d9_sarek.so
    fi
    cd "$W/vkd3d"; L=libs/vkd3d-shader
    for c in $L/*.c libs/vkd3d-common/*.c; do echo "$CC -ffile-prefix-map=$W=. -O2 -fPIC -w -std=gnu11 -DLIBVKD3D_SHADER_SOURCE -DVKD3D_DEBUG_ENV=VKD3D_SHADER_DEBUG -Iinclude -Iinclude/private -I$L -I$W/dxvk/include/spirv/include -c $c -o $W/vk-$ABI/$(basename $c .c).o"; done | xargs -P 8 -d '\n' -I{} sh -c '{}'
    "$CC" -shared -Wl,-soname,libvkd3d-shader.so -Wl,--version-script=$L/vkd3d_shader.map -Wl,-z,max-page-size=16384 "$W/vk-$ABI"/*.o -lm -o "$W/vk-$ABI/libvkd3d-shader.so"
    FILES=("$W/dx-$ABI/src/d3d9/libdxvk_d3d9.so" "$W/vk-$ABI/libvkd3d-shader.so" "$SL/libSDL3.so")
    [ -z "$SAREK_SRC" ] || FILES+=("$W/sarek-$ABI/src/d3d9/libdxvk_d3d9_sarek.so")
    for f in "${FILES[@]}"; do "$B/llvm-strip" --strip-unneeded "$f" -o "$OUT/$(basename "$f")"; done; ls -la "$OUT"
done
"$BT/d8" --release --lib "$(ls -d "$SDK"/platforms/android-*/android.jar | sort -V | tail -1)" --min-api 29 --output "$ROOT/android" "$W/sdl/classes.jar"
