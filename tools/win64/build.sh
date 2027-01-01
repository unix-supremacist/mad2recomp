#!/bin/bash
# build.sh WORK [rt]    the Windows x64 program (WORK/mad2-retail.exe), after "mad2launcher --build" has translated the game. rt: only the runtime again
# Needs clang and x86_64-w64-mingw32-gcc. Beside it go 64-bit SDL3.dll and libvkd3d-shader-1.dll.
P=$(cd "$(dirname "$0")/../.." && pwd); S=$P/source; O=$(realpath -m "${1:?}"); mkdir -p "$O"
F="--target=x86_64-w64-mingw32 -msse2 -fno-strict-aliasing -fwrapv -w -ffunction-sections -fdata-sections"
G="$F -DXRC_NATIVE_TLS=1 -fno-emulated-tls -ffp-contract=off -fno-delete-null-pointer-checks -DMAD2_NATIVE32=1 -DXRC_NO_FIXED_BASE -I $S/XRC/include -I $S/XRC/examples/linux-i386/runtime -I $S/runtime -I $S/third_party/include -I $S/third_party/include/vkd3d"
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
for c in $L/*.c; do n=$(basename $c .c); case $n in lua|luac|onelua|ltests) continue;; esac; [ $O/lua/$n.o -nt $c ] || J+=("clang $F -O2 -I $L -c $c -o $O/lua/$n.o"); done
fi
J+=("clang $G -O2 -g1 -Wno-return-mismatch -c $S/runtime/linux_runtime64.c -o $O/runtime.o")
printf '%s\n' "${J[@]}" | nice xargs -P ${JOBS:-$(nproc)} -d '\n' -I{} sh -c '{}' || exit 1
find $O -name '*.o' > $O/link.txt
x86_64-w64-mingw32-gcc @$O/link.txt -static -Wl,--gc-sections -Wl,--stack,16777216 -lws2_32 -lwinhttp -lwinmm -luser32 -lpthread -lkernel32 -ladvapi32 -o $O/mad2-64.new.exe && mv -f $O/mad2-64.new.exe $O/mad2-retail.exe && ls -la $O/mad2-retail.exe
