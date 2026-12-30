#!/bin/bash
# build_runtime.sh WORK [rt]    the x64 runtime with -DMAD2_UWP, linked with the UWP store
# import libraries only (WindowsApp.lib + xinputuap + the mingw-w64 CRT import libs).
# Needs clang, x86_64-w64-mingw32-ld and the mingw-w64 x86_64 libraries.
P=$(cd "$(dirname "$0")/../.." && pwd); S=$P/source; O=$(realpath -m "${1:?}"); mkdir -p "$O"
F="--target=x86_64-w64-mingw32 -msse2 -fno-strict-aliasing -fwrapv -w -ffunction-sections -fdata-sections"
G="$F -DXRC_NATIVE_TLS=1 -fno-emulated-tls -ffp-contract=off -fno-delete-null-pointer-checks -DMAD2_NATIVE32=1 -DXRC_NO_FIXED_BASE -DMAD2_UWP -I $S/XRC/include -I $S/XRC/examples/linux-i386/runtime -I $S/runtime -I $S/third_party/include -I $S/third_party/include/vkd3d"
J=()
if [ "$2" != rt ]; then
for d in $P/build/gen/* $S/demo-exe; do
  n=$(basename $d); [ $n = demo-exe ] && n=Mad2_exe; [ -d $d/src ] || continue; mkdir -p $O/$n
  D=""; for s in xrc_fns xrc_nfns xrc_overrides xrc_noverrides xrc_entry xrc_hash_ranges xrc_nhash_ranges xrc_data_hash; do D="$D -D$s=${s}_$n"; done
  for c in $d/src/*.c; do o=$O/$n/$(basename $c .c).o; [ $o -nt $c ] && [ $o -nt $S/XRC/include/xrc.h ] || J+=("clang $G -O1 -c $c -o $o"); done
  o=$O/$n/xrc_table.o; [ $o -nt $d/xrc_table.c ] || J+=("clang $G $D -O1 -c $d/xrc_table.c -o $o")
done
H=$P/build/gen/hot/hot.c; [ ! -f $H ] || J+=("clang $G -O2 -c $H -o $O/hot.o")
mkdir -p $O/lua; L=$S/runtime/third_party/lua
for c in $L/*.c; do n=$(basename $c .c); case $n in lua|luac|onelua|ltests) continue;; esac; [ $O/lua/$n.o -nt $c ] || J+=("clang $F -O2 -DMAD2_UWP -include $S/uwp/uwp_lua_compat.h -I $L -c $c -o $O/lua/$n.o"); done
fi
J+=("clang $G -O2 -g1 -Wno-return-mismatch -c $S/runtime/linux_runtime64.c -o $O/runtime.o")
J+=("clang --target=x86_64-w64-mingw32 -O2 -DMAD2_UWP -w -c $S/uwp/uwp_crt_stubs.c -o $O/uwp_crt_stubs.o")
J+=("clang --target=x86_64-w64-mingw32 -O2 -DMAD2_UWP -w -c $S/uwp/uwp_pthread.c -o $O/uwp_pthread.o")
J+=("clang --target=x86_64-w64-mingw32 -std=c++17 -O2 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-stack-protector -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections -w -c $S/uwp/uwp_game.cpp -o $O/uwp_game.o")
J+=("clang --target=x86_64-w64-mingw32 -std=c++17 -O2 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-stack-protector -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections -w -I $S/third_party/include -c $S/uwp/uwp_sound.cpp -o $O/uwp_sound.o")
printf '%s\n' "${J[@]}" | nice xargs -P ${JOBS:-$(nproc)} -d '\n' -I{} sh -c '{}' || exit 1
find $O -name '*.o' > $O/link.txt
L=/usr/x86_64-w64-mingw32/lib; G=$(x86_64-w64-mingw32-gcc -print-libgcc-file-name); G=$(dirname "$G")
x86_64-w64-mingw32-ld -m i386pep --subsystem windows:6.02 --gc-sections -o $O/mad2-uwp.new.exe \
  $L/crt2.o @$O/link.txt -L$L -L$G --start-group \
  -lwindowsapp -lxinputuap -lmingw32 -lmingwex -lmoldname -lgcc -lgcc_eh -lmsvcrt -lwindowsapp \
  --end-group && mv -f $O/mad2-uwp.new.exe $O/mad2-uwp.exe && python3 "$P/tools/uwp/patch_pe.py" $O/mad2-uwp.exe && ls -la $O/mad2-uwp.exe
