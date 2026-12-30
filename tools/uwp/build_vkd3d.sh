#!/bin/bash
# build_vkd3d.sh WORK [OUT_DLL]    UWP x64 libvkd3d-shader-1.dll from vkd3d 2.0
# (LGPL 2.1 or later).  Source is the upstream vkd3d-2.0 tarball/directory
# (https://dl.winehq.org/vkd3d/source/vkd3d-2.0.tar.xz), plus
# tools/uwp/vkd3d-uwp.patch (through MAD2_UWP) and tools/uwp/vkd3d_uwp_compat.c.
# Needs clang, bison, flex, x86_64-w64-mingw32-ld, the mingw-w64 x86_64
# libraries, Vulkan-Headers (/usr/include/vulkan) and SPIRV-Headers.
# Set VKD3D_SRC to the source directory or tarball, and SPIRV_INC to the
# folder with spirv/unified1/spirv.h and GLSL.std.450.h if it is not in
# /usr/include/spirv/unified1.
set -e
P=$(cd "$(dirname "$0")/../.." && pwd)
O=$(realpath -m "${1:?}"); OUT=${2:-$P/lib/uwp/libvkd3d-shader-1.dll}
SRC=${VKD3D_SRC:?set VKD3D_SRC to the vkd3d-2.0 source tree or tarball}
SPIRV=${SPIRV_INC:-/usr/include/spirv/unified1}
CLANG=${CLANG:-clang}
MINGW=${MINGW_LIB:-/usr/x86_64-w64-mingw32/lib}
GCCLIB=${GCC_LIB:-$(dirname "$(x86_64-w64-mingw32-gcc -print-libgcc-file-name)")}
[ -f "$MINGW/libgcc.a" ] || { [ -f "$GCCLIB/libgcc.a" ] && [ -f "$GCCLIB/libgcc_eh.a" ]; } || {
  echo "build_vkd3d: libgcc.a/libgcc_eh.a not found in $MINGW or $GCCLIB" >&2; exit 1; }
[ -f "$SPIRV/spirv.h" ] && [ -f "$SPIRV/GLSL.std.450.h" ] || {
  echo "build_vkd3d: set SPIRV_INC to the spirv/unified1 folder (spirv.h, GLSL.std.450.h)" >&2; exit 1; }
S="$O/vkd3d-build"
rm -rf "$S"; mkdir -p "$S/src" "$S/include/vulkan" "$S/include/vk_video" "$S/include/spirv/unified1" "$S/obj" "$(dirname "$OUT")"
if [ -d "$SRC" ]; then cp -a "$SRC"/. "$S/src"/
else tar -xf "$SRC" -C "$S" && S=$(find "$S" -mindepth 1 -maxdepth 1 -type d -name 'vkd3d-*' | head -1) && { [ -n "$S" ] && [ -f "$S/configure" ]; } || { echo "build_vkd3d: cannot unpack $SRC" >&2; exit 1; }; fi
SRC=$S/src; [ -f "$SRC/configure" ] || SRC=$S
if ! grep -q MAD2_UWP "$SRC/libs/vkd3d-common/debug.c"; then
  patch -p1 -d "$SRC" < "$P/tools/uwp/vkd3d-uwp.patch"
fi
D="$SRC/libs/vkd3d-shader"
bison -d -o "$D/hlsl.tab.c" "$D/hlsl.y"
flex -o "$D/hlsl.yy.c" "$D/hlsl.l"
bison -d -o "$D/preproc.tab.c" "$D/preproc.y"
flex -o "$D/preproc.yy.c" "$D/preproc.l"
cp /usr/include/vulkan/vulkan.h /usr/include/vulkan/vulkan_core.h /usr/include/vulkan/vk_platform.h "$O/vkd3d-build/include/vulkan/"
cp /usr/include/vk_video/*.h "$O/vkd3d-build/include/vk_video/"
cp "$SPIRV/spirv.h" "$SPIRV/GLSL.std.450.h" "$O/vkd3d-build/include/spirv/unified1/"
cat > "$O/vkd3d-build/include/config.h" <<'EOF'
#define HAVE_BUILTIN_CLZ 1
#define HAVE_BUILTIN_CTZ 1
#define HAVE_BUILTIN_POPCOUNT 1
#define HAVE_BUILTIN_ADD_OVERFLOW 1
#define HAVE__STRTOD_L 1
#define HAVE__STRTOF_L 1
#define HAVE_SYNC_ADD_AND_FETCH 1
#define HAVE_SYNC_BOOL_COMPARE_AND_SWAP 1
#define HAVE_ATOMIC_EXCHANGE_N 1
#define HAVE_VULKAN_VULKAN_H 1
#define HAVE_SPIRV_UNIFIED1_SPIRV_H 1
#define HAVE_SPIRV_UNIFIED1_GLSL_STD_450_H 1
#define PACKAGE_VERSION "2.0"
#define PACKAGE_NAME "vkd3d"
#define PACKAGE_STRING "vkd3d 2.0"
EOF
printf '#define VKD3D_VCS_ID "v2.0-uwp"\n' > "$O/vkd3d-build/include/vkd3d_version.h"
F="--target=x86_64-w64-mingw32 -O2 -fno-strict-aliasing -fwrapv -w -ffunction-sections -fdata-sections -DMAD2_UWP -DLIBVKD3D_SHADER_SOURCE -DVKD3D_DEBUG_ENV=VKD3D_SHADER_DEBUG -D_USE_MATH_DEFINES -I$SRC/include -I$SRC/include/private -I$O/vkd3d-build/include -I$D"
cmds=()
for f in "$SRC/libs/vkd3d-common/blob.c" "$SRC/libs/vkd3d-common/debug.c" "$SRC/libs/vkd3d-common/error.c" \
  "$SRC/libs/vkd3d-common/memory.c" "$SRC/libs/vkd3d-common/utf8.c" \
  "$D/checksum.c" "$D/d3d_asm.c" "$D/d3dbc.c" "$D/dxbc.c" "$D/dxil.c" "$D/fx.c" "$D/glsl.c" \
  "$D/hlsl.c" "$D/hlsl_codegen.c" "$D/hlsl_constant_ops.c" "$D/ir.c" "$D/msl.c" "$D/spirv.c" \
  "$D/tpf.c" "$D/vkd3d_shader_main.c" "$D/hlsl.tab.c" "$D/hlsl.yy.c" "$D/preproc.tab.c" "$D/preproc.yy.c"; do
  n=$(basename "$f" .c); cmds+=("$CLANG $F -c $f -o $O/vkd3d-build/obj/$n.o")
done
printf '%s\n' "${cmds[@]}" | xargs -P ${JOBS:-$(nproc)} -d '\n' -I{} sh -c '{}'
$CLANG --target=x86_64-w64-mingw32 -O2 -w -c "$P/tools/uwp/vkd3d_uwp_compat.c" -o "$O/vkd3d-build/obj/uwp_compat.o"
objs=$(ls "$O/vkd3d-build/obj"/*.o | grep -v '/uwp_compat.o$' | tr '\n' ' ')
x86_64-w64-mingw32-ld -m i386pep --shared --subsystem windows:6.02 --gc-sections \
  -o "$O/vkd3d-build/libvkd3d-shader-1.dll" \
  "$MINGW/dllcrt2.o" "$O/vkd3d-build/obj/uwp_compat.o" $objs \
  -L"$MINGW" -L"$GCCLIB" --start-group -lwindowsapp -lmingw32 -lmingwex -lmoldname -lgcc -lgcc_eh -lmsvcrt -lwindowsapp --end-group
x86_64-w64-mingw32-strip --strip-debug "$O/vkd3d-build/libvkd3d-shader-1.dll"
python3 "$P/tools/uwp/patch_pe.py" "$O/vkd3d-build/libvkd3d-shader-1.dll"
python3 "$P/tools/uwp/check_imports.py" "$O/vkd3d-build/libvkd3d-shader-1.dll"
if [ "$OUT" != "$O/vkd3d-build/libvkd3d-shader-1.dll" ]; then cp -f "$O/vkd3d-build/libvkd3d-shader-1.dll" "$OUT"; fi
ls -la "$OUT"
