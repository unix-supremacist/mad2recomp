#!/bin/bash
# build_parts.sh PARTS XRC_ODIN: make the finished parts of a release that do not come from this tree (needs podman, bwrap, curl, 7z or bsdtar, x86_64-w64-mingw32-gcc).
#   PARTS      a folder outside the tree, new or with only dl/ (finished downloads) in it; gets linux/ windows/ sources/ for tools/ship/make_release.py
#   XRC_ODIN   an Odin checkout (dev-2026-12) with source/XRC/patches/odin-rexcode-i386.patch applied and built
# Linux libraries are made in Debian 12, so that they need no newer glibc than 2.34 (Ubuntu 22.04, Debian 12, SteamOS 3 and later).
set -e
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd); P=$(realpath -m "$1"); ODIN=$(realpath "$2"); [ ! -e "$P/work" ] || { echo "$P was used before: take a new folder (its dl/ can be moved there)"; exit 1; }
mkdir -p "$P"/{dl,linux,windows,sources,work}; cd "$P"
get(){ [ -f "dl/$2" ] || curl -sfL -o "dl/$2" "$3"; echo "$1  dl/$2" | sha256sum -c --quiet; }
get 3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797 llvm-mingw.zip https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-ucrt-x86_64.zip
get 58deaaa79fea67fea6ee87e3af4bd10bf82d185980acb9ec2477d3bb3a81df9e w64devkit.7z https://github.com/skeeto/w64devkit/releases/download/v2.12.1/w64devkit-x86-2.12.1.7z.exe
get 274a51d063f1e66dc4a529af80e52e5f9de382be3f045b84f0560d76b277f417 SDL3-x64.zip https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22-win32-x64.zip
get e6b549abf20568a9c841fe75bc8a44452620ce1d464707de344a9a7de1d9828b SDL3-x86.zip https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22-win32-x86.zip
get 18798917339c189a6b310f7f72a52fb85bbffc3b2c947b7934b5d271e522405c dxvk-3.2.1.tar.gz https://github.com/doitsujin/dxvk/releases/download/v3.2.1/dxvk-3.2.1.tar.gz
get 506fa1ea5bb6ce9a89e11436f7ab5191bc0196e8a577e0cf0b16a45bbc9991b7 dxvk-native.tar.gz https://github.com/doitsujin/dxvk/releases/download/v3.1.1/dxvk-native-3.1.1-steamrt-sniper.tar.gz
get 60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427 SDL3-3.4.22.tar.gz https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
get 9ad29bb236808186a47ec66e853b21e6fca59b9dc62a9474b05d5e3eda2710ef vkd3d-2.0.tar.xz https://dl.winehq.org/vkd3d/source/vkd3d-2.0.tar.xz
get 576284b5e66c1f10ef90e9d0408e8c920c4a84729e463071ed070662dc876b32 vkd3d-1.18.tar.xz https://dl.winehq.org/vkd3d/source/vkd3d-1.18.tar.xz
get 2a962eef6678adc7974fc4bf45dbfb00c2ddfc25fad1f3e3c17584e6d84e0265 dxvk-sarek-1.15.0.tar.gz https://github.com/pythonlover02/DXVK-Sarek/archive/refs/tags/v1.15.0.tar.gz
get 8e2278af2cf0d409b1d78298827b1fb504a25a2c6a2fbd6ce537f423d96b5967 vulkan-headers-sarek.tar.gz https://github.com/KhronosGroup/Vulkan-Headers/archive/afe9eb980aa928a66d1c9c06f38c55dd59868720.tar.gz
get ba20709660370902fe4cd1cc210daff116a5b731bbb22c35cb15d335bc970740 spirv-headers-sarek.tar.gz https://github.com/KhronosGroup/SPIRV-Headers/archive/ce9dfb01496073a02d74581ae909384763b41ff8.tar.gz
get b3eeee8837383b3eefb65e5b95851a2568d1dc54702cb100207dd0082b1a227f wine-11.23.tar.xz https://dl.winehq.org/wine/source/11.x/wine-11.23.tar.xz
get 154ab23b60070e8f27013c22977f1129425d67d1e8acd6e13010e617811e4cff binutils-2.47.tar.xz https://ftp.gnu.org/gnu/binutils/binutils-2.47.tar.xz

get 7f4e94c4c3a22644d55d161c15c3c0cb4aae2373a83af87e460bb8c0af7058be llvm-mingw-linux.tar.xz https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-ucrt-ubuntu-22.04-x86_64.tar.xz
get 2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d runtime-x86_64 https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
get ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0 appimagetool https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
get 4c4f6df4647c9f01f871d7edd3716d8aeeffda9d22ffbebe3fccd95a6ab52c95 type2-runtime-20251108.tar.gz https://github.com/AppImage/type2-runtime/archive/refs/tags/20251108.tar.gz
get 70589cfd5e1cff7ccd6ac91c86c01be340b227285c5e200baa284e401eea2ca0 fuse-3.15.0.tar.xz https://github.com/libfuse/libfuse/releases/download/fuse-3.15.0/fuse-3.15.0.tar.xz
get db0238c5981dabbd80ee09ae15387f390091668ca060a7bc38047912491443d3 squashfuse-0.5.2.tar.gz https://github.com/vasi/squashfuse/archive/0.5.2.tar.gz

# --- libraries (in Debian 12)
tar xf dl/SDL3-3.4.22.tar.gz -C work
tar xf dl/vkd3d-2.0.tar.xz -C work
cp "$HERE"/libs/*.sh work/
podman run --rm --network=host -v "$P/work:/w" docker.io/library/debian:bookworm bash -c 'bash /w/setup.sh 32 && bash /w/sdl.sh 32 && bash /w/vkd3d_linux.sh && bash /w/vkd3d_windows.sh'
podman run --rm --network=host -v "$P/work:/w" docker.io/library/debian:bookworm bash -c 'bash /w/setup.sh 64 && bash /w/sdl.sh 64 && bash /w/vkd3d_windows.sh 64'
cp work/out32/* linux/; mkdir -p linux/launcher; cp work/out64/libSDL3.so.0 linux/launcher/; cp work/outwin/libvkd3d-shader-1.dll windows/; cp work/outwin64/libvkd3d-shader-1.dll windows/vkd3d-shader-x64.dll
mkdir -p work/dxvk; tar xf dl/dxvk-3.2.1.tar.gz -C work/dxvk --strip-components=1; cp work/dxvk/x32/d3d9.dll windows/dxvk-x86.dll; cp work/dxvk/x64/d3d9.dll windows/dxvk-x64.dll
for a in 32:x86 64:x64; do for f in d3d11 dxgi; do cp work/dxvk/x${a%:*}/$f.dll windows/dxvk-$f-${a#*:}.dll; done; done
# our Direct3D 11 backend: Windows here, Linux in Ubuntu 22.04 (the oldest system README names), with the headers of DXVK's own package for Linux, whose Direct3D 11 is lib/libdxvk_{d3d11,dxgi}.so.0
sh "$ROOT/source/d3d9on11/build.sh" win32 "$P/windows/d3d9on11-x86.dll"; sh "$ROOT/source/d3d9on11/build.sh" win64 "$P/windows/d3d9on11-x64.dll"
mkdir -p work/native work/src/third_party/include; tar xf dl/dxvk-native.tar.gz -C work/native; cp -r "$ROOT/source/d3d9on11" work/src/; cp -r "$ROOT/source/third_party/include/vkd3d" work/src/third_party/include/
podman run --rm --network=host -v "$P/work:/w" docker.io/library/ubuntu:22.04 bash -c 'dpkg --add-architecture i386; apt-get update -qq; DEBIAN_FRONTEND=noninteractive apt-get install -y -qq g++-multilib > /dev/null; sh /w/src/d3d9on11/build.sh linux32 /w/libd3d9on11.so /w/native'
cp work/libd3d9on11.so work/native/usr/lib32/libdxvk_d3d11.so.0 work/native/usr/lib32/libdxvk_dxgi.so.0 linux/
# DXVK-Sarek v1.15.0: Direct3D 9 only, for Vulkan 1.1 graphics cards, with our native patch and build script
mkdir -p work/sarek work/sarek-include
tar xf dl/dxvk-sarek-1.15.0.tar.gz -C work/sarek --strip-components=1
mkdir -p work/sarek/include/vulkan work/sarek/include/spirv      # its submodules: the headers of Ubuntu 22.04 are too old
tar xf dl/vulkan-headers-sarek.tar.gz -C work/sarek/include/vulkan --strip-components=1; tar xf dl/spirv-headers-sarek.tar.gz -C work/sarek/include/spirv --strip-components=1
patch -d work/sarek -p1 < "$ROOT/tools/android/dxvk-sarek-1.15.0-native.patch"
cp -r "$ROOT/source/third_party/include/SDL3" work/sarek-include/
cp "$ROOT/tools/dxvk-sarek/build_linux32.sh" work/sarek-build.sh
podman run --rm --network=host -v "$P/work:/w" docker.io/library/ubuntu:22.04 bash -c 'dpkg --add-architecture i386; apt-get update -qq; DEBIAN_FRONTEND=noninteractive apt-get install -y -qq g++-multilib meson ninja-build glslang-tools pkg-config > /dev/null; sh /w/sarek-build.sh /w/sarek /w/libdxvk_d3d9_sarek.so /w/sarek-include /w/sarek-work'
cp work/libdxvk_d3d9_sarek.so linux/
bsdtar -xOf dl/SDL3-x64.zip SDL3.dll > windows/SDL3-x64.dll; bsdtar -xOf dl/SDL3-x86.zip SDL3.dll > windows/SDL3-x86.dll

# --- the compiler for the AppImage (in Debian 12): clang, GNU ld and the 32-bit system files, with the sources of the GPL and LGPL parts
mkdir -p work/llvm-linux work/dl; tar xJf dl/llvm-mingw-linux.tar.xz -C work/llvm-linux --strip-components=1; cp dl/binutils-2.47.tar.xz work/dl/
podman run --rm --network=host -v "$P/work:/w" docker.io/library/debian:bookworm bash /w/toolchain_linux.sh
cp -r work/outtc linux/toolchain; cp work/srctc/* work/toolchain_linux.sh sources/

# --- the translator for Windows. Built under /odin and /xrc, because the compiler writes its paths into the program.
mkdir -p work/xrc; cp -r "$ROOT/source/XRC/src" work/xrc/src
bwrap --ro-bind /usr /usr --symlink usr/lib /lib --symlink usr/lib64 /lib64 --symlink usr/bin /bin --ro-bind /etc /etc --proc /proc --dev /dev --tmpfs /tmp \
  --ro-bind "$ODIN" /odin --bind "$P/work/xrc" /xrc --chdir /xrc --setenv ODIN_ROOT /odin /odin/odin build src -out:xrc-win -o:speed -target:windows_amd64 -build-mode:obj
# Odin starts at wmain and calls __chkstk, which MinGW has under another name; it needs a stack of 16 MB.
x86_64-w64-mingw32-gcc -municode -mconsole -static -s -o windows/xrc.exe work/xrc/xrc-win.obj -Wl,--stack,16777216 -Wl,--defsym=__chkstk=___chkstk_ms \
  -lkernel32 -lntdll -ldbghelp -lwinmm -lbcrypt -ladvapi32 -lsynchronization -lgcc

# --- the compiler for Windows: clang and the system files of llvm-mingw; for the 32-bit program ld.exe of w64devkit (LLVM's linker cannot put sections at fixed addresses), for the 64-bit one LLVM's
mkdir -p work/llvm work/w64; bsdtar -xf dl/llvm-mingw.zip -C work/llvm --strip-components=1; bsdtar -xf dl/w64devkit.7z -C work/w64 --strip-components=1
T=windows/toolchain; L=work/llvm; mkdir -p $T/bin $T/lib/clang/23/lib/windows $T/i686-w64-mingw32 $T/licenses
cp $L/bin/clang-23.exe $T/bin/clang.exe      # the clang.exe of llvm-mingw is a wrapper that looks for clang-23
cp $L/bin/{libLLVM-23,libclang-cpp,libc++,libunwind}.dll work/w64/bin/ld.exe $T/bin/
cp -r $L/lib/clang/23/include $T/lib/clang/23/; cp $L/lib/clang/23/lib/windows/libclang_rt.builtins-i386.a $T/lib/clang/23/lib/windows/
cp $L/bin/ld.lld.exe $T/bin/; cp $L/lib/clang/23/lib/windows/libclang_rt.builtins-x86_64.a $T/lib/clang/23/lib/windows/; mkdir -p $T/x86_64-w64-mingw32; cp -r $L/x86_64-w64-mingw32/lib $T/x86_64-w64-mingw32/
cp -r $L/i686-w64-mingw32/lib $T/i686-w64-mingw32/; tar cf - -C $L --exclude=include/c++ include | tar xf - -C $T
cp $L/LICENSE.TXT $T/licenses/LLVM-and-mingw-w64.txt; cp work/w64/COPYING.MinGW-w64-runtime.txt $T/licenses/mingw-w64-runtime.txt
cp $L/x86_64-w64-mingw32/share/mingw32/COPYING $T/licenses/MinGW-w64-COPYING.txt
bsdtar -xOf dl/binutils-2.47.tar.xz binutils-2.47/COPYING3 > $T/licenses/binutils-GPL-3.txt

# --- for the Android app: lld for the AppImage's clang too, and the part of the Android NDK that clang needs (an installed one: ANDROID_NDK_HOME)
cp work/llvm-linux/bin/lld linux/toolchain/bin/ld.lld
N=$ANDROID_NDK_HOME
if [ -z "$N" ]; then curl -sfL -C - -o dl/ndk-r27c.zip https://dl.google.com/android/repository/android-ndk-r27c-linux.zip; unzip -q -o dl/ndk-r27c.zip -d work; N=$P/work/android-ndk-r27c; fi
bash "$HERE/android_sysroot.sh" "$N" "$P/linux/toolchain" "$P/windows/toolchain"

# --- sources of the LGPL and GPL parts, offered next to the release
cp dl/vkd3d-2.0.tar.xz dl/vkd3d-1.18.tar.xz dl/binutils-2.47.tar.xz dl/wine-11.23.tar.xz dl/type2-runtime-20251108.tar.gz dl/fuse-3.15.0.tar.xz dl/squashfuse-0.5.2.tar.gz dl/dxvk-sarek-1.15.0.tar.gz sources/
cp "$ROOT/tools/android/dxvk-sarek-1.15.0-native.patch" "$ROOT/licenses/DXVK-Sarek.txt" "$ROOT/licenses/hyperwin-dxvk.txt" "$ROOT/licenses/MinGW-w64-headers.txt" sources/
cp work/setup.sh work/vkd3d_linux.sh work/vkd3d_windows.sh sources/
tar cJf sources/w64devkit-2.12.1-binutils-patches.tar.xz -C work/w64 Dockerfile src/binutils
echo "parts are in $P"
