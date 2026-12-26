#!/bin/bash
# In Debian 12, /w = the work folder: the compiler folder of the AppImage, /w/outtc. clang comes from llvm-mingw (/w/llvm-linux, for Ubuntu 22.04),
# GNU ld is built here without other libraries, the 32-bit system files are Debian's. Their sources go to /w/srctc.
set -e
export DEBIAN_FRONTEND=noninteractive
sed -i 's/^Types: deb$/Types: deb deb-src/' /etc/apt/sources.list.d/debian.sources
dpkg --add-architecture i386; apt-get -qq update; apt-get -qq install -y --no-install-recommends build-essential bison xz-utils file dpkg-dev >/dev/null
T=/w/outtc; rm -rf $T /w/srctc /w/ldbuild; mkdir -p $T/bin $T/lib/clang/23 $T/licenses /w/srctc /w/ldbuild /tmp/debs
# system files
cd /tmp/debs; apt-get -qq download libc6:i386 libc6-dev:i386 linux-libc-dev:i386 libgcc-s1:i386 libgcc-12-dev:i386
ls *.deb > /w/srctc/debian-packages.txt
for d in *.deb; do dpkg -x $d /tmp/root; done
S=$T/sysroot; mkdir -p $S/usr/lib/i386-linux-gnu $S/lib/i386-linux-gnu $S/usr/lib/gcc/i686-linux-gnu/12
cp -r /tmp/root/usr/include $S/usr/
cd /tmp/root/usr/lib/i386-linux-gnu; cp -P crt1.o crti.o crtn.o libc.so libc_nonshared.a libm.so libm.a libdl.a libpthread.a $S/usr/lib/i386-linux-gnu/
rm $S/usr/lib/i386-linux-gnu/libm.a $S/usr/lib/i386-linux-gnu/libm.so; cp -L /tmp/root/lib/i386-linux-gnu/libm.so.6 $S/usr/lib/i386-linux-gnu/libm.so   # (was a link to /lib)
cp -L /tmp/root/lib/i386-linux-gnu/{libc.so.6,libm.so.6,ld-linux.so.2} $S/lib/i386-linux-gnu/
mkdir -p $S/lib; cp $S/lib/i386-linux-gnu/ld-linux.so.2 $S/lib/
cd /tmp/root/usr/lib/gcc/i686-linux-gnu/12; cp crtbegin.o crtend.o libgcc.a libgcc_eh.a $S/usr/lib/gcc/i686-linux-gnu/12/
cp /tmp/root/usr/share/doc/libc6-dev/copyright $T/licenses/glibc.txt; cp /tmp/root/usr/share/doc/linux-libc-dev/copyright $T/licenses/linux-headers.txt
cp /tmp/root/usr/share/doc/libgcc-s1/copyright $T/licenses/libgcc.txt 2>/dev/null || cp /tmp/root/usr/share/doc/gcc-12-base/copyright $T/licenses/libgcc.txt 2>/dev/null || cp /usr/share/doc/gcc-12-base/copyright $T/licenses/libgcc.txt
# clang
L=/w/llvm-linux; cp $L/bin/clang-23 $T/bin/clang; cp -r $L/lib/clang/23/include $T/lib/clang/23/
ldd $L/bin/clang-23 | awk '$3 ~ /llvm-linux/ {print $3}' | while read f; do cp -L "$f" $T/lib/; done
cp -L /lib/x86_64-linux-gnu/libz.so.1 /usr/lib/x86_64-linux-gnu/libzstd.so.1 $T/lib/; cp /usr/share/doc/zlib1g/copyright $T/licenses/zlib.txt; cp /usr/share/doc/libzstd1/copyright $T/licenses/zstd.txt
cp $L/LICENSE.TXT $T/licenses/LLVM.txt
# ld
tar xf /w/dl/binutils-2.47.tar.xz -C /w/ldbuild; cd /w/ldbuild/binutils-2.47; cp COPYING3 $T/licenses/binutils-GPL-3.txt
export MAKEINFO=true; ./configure --host=x86_64-linux-gnu --target=i686-linux-gnu --disable-nls --disable-gprofng --disable-gdb --disable-shared --disable-plugins --disable-libctf --without-zstd --disable-werror >/dev/null
{ make -s -j"$(nproc)" configure-host && make -s -j"$(nproc)" all-ld LDFLAGS=-all-static MAKEINFO=true; } >/tmp/ld.log 2>&1 || { tail -30 /tmp/ld.log; exit 1; }
strip -o $T/bin/ld ld/ld-new; file $T/bin/ld; rm -rf /w/ldbuild
# sources of the GPL and LGPL parts
cd /w/srctc; apt-get -qq source --download-only glibc gcc-12 >/dev/null; [ -z "$(find $T -xtype l)" ]; du -sh $T
