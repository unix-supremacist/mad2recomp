#!/bin/bash
# android_sysroot.sh NDK TOOLCHAIN...: what clang needs to make the Android app, taken from an Android NDK (r27c) into each toolchain folder.
# android-headers.txt lists the headers our code reads (all of Android's C library or the Linux interface). After an #include of a new one the build
# with toolchain/ says "file not found": add it there.
set -e; HERE=$(cd "$(dirname "$0")" && pwd); N=$1/toolchains/llvm/prebuilt/linux-x86_64; NDK=$1; shift
V=usr/lib/aarch64-linux-android/29; C=$(ls -d "$N"/lib/clang/*/lib/linux | tail -1)
for T; do
	mkdir -p "$T/android/$V" "$T/licenses" "$T/lib/clang/23/lib/linux"
	while read -r h; do mkdir -p "$T/android/usr/include/$(dirname "$h")"; cp "$N/sysroot/usr/include/$h" "$T/android/usr/include/$h"; done < "$HERE/android-headers.txt"
	for l in crtbegin_so.o crtend_so.o libc.so libm.so libdl.so liblog.so; do cp "$N/sysroot/$V/$l" "$T/android/$V/"; done
	cp "$C/aarch64/libunwind.a" "$T/android/$V/"; cp "$C/libclang_rt.builtins-aarch64-android.a" "$T/lib/clang/23/lib/linux/"
	cp "$NDK/NOTICE" "$T/licenses/Android-NDK.txt"
done
