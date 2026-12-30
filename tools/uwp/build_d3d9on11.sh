#!/bin/bash
# build_d3d9on11.sh WORK [OUT_DLL]    the UWP x64 Direct3D 9 on 11 renderer
# (source/d3d9on11 with -DMAD2_UWP), linked with the UWP store import
# libraries / UCRT and static libstdc++.  Needs clang, x86_64-w64-mingw32-g++,
# x86_64-w64-mingw32-ld and the mingw-w64 x86_64 libraries.
set -e
P=$(cd "$(dirname "$0")/../.." && pwd); S=$P/source
O=$(realpath -m "${1:?}"); OUT=${2:-$P/lib/uwp/d3d9on11.dll}
mkdir -p "$O" "$(dirname "$OUT")"
CXX=${CXX:-x86_64-w64-mingw32-g++}
CLANG=${CLANG:-clang}
MINGW=${MINGW_LIB:-/usr/x86_64-w64-mingw32/lib}
GCCLIB=${GCC_LIB:-$(dirname "$(x86_64-w64-mingw32-gcc -print-libgcc-file-name)")}
CXXFLAGS=${CXXFLAGS:-"-std=c++17 -O2 -w"}
"$CXX" $CXXFLAGS -DMAD2_UWP -isystem "$S/third_party/include/vkd3d" \
  -c "$S/d3d9on11/d3d9on11.cpp" -o "$O/d3d9on11.o"
"$CLANG" --target=x86_64-w64-mingw32 -O2 -DMAD2_UWP -w \
  -c "$S/uwp/uwp_pthread.c" -o "$O/uwp_pthread.o"
"$CLANG" --target=x86_64-w64-mingw32 -O2 -w \
  -c "$P/tools/uwp/d3d9on11_uwp_compat.c" -o "$O/uwp_d3d_compat.o"
x86_64-w64-mingw32-ld -m i386pep --shared --subsystem windows:6.02 --gc-sections \
  -o "$O/d3d9on11.new.dll" \
  "$MINGW/dllcrt2.o" "$O/d3d9on11.o" "$O/uwp_pthread.o" "$O/uwp_d3d_compat.o" \
  -L"$MINGW" -L"$GCCLIB" --start-group \
  "$MINGW/libstdc++.a" -lmingw32 -lmingwex -lmoldname -lgcc -lgcc_eh \
  -lmsvcrt -ld3d11 -lwindowsapp --end-group
mv -f "$O/d3d9on11.new.dll" "$O/d3d9on11.dll"
x86_64-w64-mingw32-strip --strip-debug "$O/d3d9on11.dll"
python3 "$P/tools/uwp/patch_pe.py" "$O/d3d9on11.dll"
python3 "$P/tools/uwp/check_imports.py" "$O/d3d9on11.dll"
if [ "$OUT" != "$O/d3d9on11.dll" ]; then cp -f "$O/d3d9on11.dll" "$OUT"; python3 "$P/tools/uwp/patch_pe.py" "$OUT"; fi
ls -la "$OUT"
