#!/bin/bash
# build_pc64.sh WORK [rt]    the 64-bit runtime of the Android app as a PC program (WORK/mad2-64), to find 64-bit mistakes; after "mad2launcher --build". rt: only the runtime again
# Run it with tools/test/run_game.sh and MAD2_BIN=WORK/mad2-64 MAD2_LIB_DIR=folder with 64-bit libSDL3.so.0, libdxvk_d3d9.so.0 (DXVK built the ordinary native way) and libvkd3d-shader.so.1
P=$(cd "$(dirname "$0")/../.." && pwd); S=$P/source; O=$(realpath -m "${1:?}"); mkdir -p $O
F="-m64 -fPIC -fvisibility=hidden -msse2 -fno-strict-aliasing -fwrapv -w -ffunction-sections -fdata-sections"
G="$F -ffp-contract=off -fno-delete-null-pointer-checks -DMAD2_NATIVE32=1 -DXRC_NO_FIXED_BASE -I $S/XRC/include -I $S/XRC/examples/linux-i386/runtime -I $S/runtime -I $S/third_party/include -I $S/third_party/include/vkd3d"
J=()
if [ "$2" != rt ]; then
for d in $P/build/gen/* $S/demo-exe; do
  n=$(basename $d); [ $n = demo-exe ] && n=Mad2_exe; [ -d $d/src ] || continue; mkdir -p $O/$n
  D=""; for s in xrc_fns xrc_nfns xrc_overrides xrc_noverrides xrc_entry xrc_hash_ranges xrc_nhash_ranges xrc_data_hash; do D="$D -D$s=${s}_$n"; done
  for c in $d/src/*.c; do o=$O/$n/$(basename $c .c).o; [ $o -nt $c ] && [ $o -nt $S/XRC/include/xrc.h ] || J+=("clang $G -O1 -c $c -o $o"); done
  o=$O/$n/xrc_table.o; [ $o -nt $d/xrc_table.c ] || J+=("clang $G $D -O1 -c $d/xrc_table.c -o $o")
done
# the functions that run all the time are not in the pages (launcher/hot.go)
H=$P/build/gen/hot/hot.c; [ ! -f $H ] || J+=("clang $G -I $S/runtime -O2 -c $H -o $O/hot.o")
mkdir -p $O/lua; L=$S/runtime/third_party/lua
for c in $L/*.c; do n=$(basename $c .c); case $n in lua|luac|onelua|ltests) continue;; esac; [ $O/lua/$n.o -nt $c ] || J+=("clang $F -O2 -I $L -DLUA_USE_LINUX -c $c -o $O/lua/$n.o"); done
fi
J+=("clang $G -O2 -g1 -Wno-return-mismatch -c $S/runtime/linux_runtime64.c -o $O/runtime.o")
printf '%s\n' "${J[@]}" | nice xargs -P $(nproc) -d '\n' -I{} sh -c '{}' || exit 1
find $O -name '*.o' > $O/link.txt
clang -m64 -pie @$O/link.txt -Wl,--gc-sections -Wl,-z,noexecstack -rdynamic -lm -lpthread -ldl -o $O/mad2-64.new && mv -f $O/mad2-64.new $O/mad2-64 && ls -la $O/mad2-64
