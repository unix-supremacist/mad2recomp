# vkd3d_windows.sh 32|64: libvkd3d-shader-1.dll for Windows (/w/outwin, /w/outwin64)
set -e; [ "${1:-32}" = 64 ] && { H=x86_64-w64-mingw32; O=/w/outwin64; K=; A=; F=; } || { H=i686-w64-mingw32; O=/w/outwin; K=-k; A=@8; F="-msse2 -mfpmath=sse "; }
mkdir -p /tmp/hdr; for d in vulkan vk_video spirv; do ln -sfn /usr/include/$d /tmp/hdr/$d; done; printf "LIBRARY vulkan-1.dll\nEXPORTS\nvkGetInstanceProcAddr$A\n" > /tmp/hdr/v.def; $H-dlltool $K -d /tmp/hdr/v.def -l /tmp/hdr/libvulkan-1.a -D vulkan-1.dll; mkdir -p /tmp/vkw && cd /tmp/vkw
ac_cv_lib_soname_vulkan=vulkan-1.dll /w/vkd3d-2.0/configure --host=$H CC=$H-gcc LDFLAGS=-L/tmp/hdr CPPFLAGS="-I/tmp/hdr" CFLAGS="-O2 ${F}-static-libgcc -ffile-prefix-map=/w/=" --enable-shared --disable-static --disable-tests --disable-demos --without-ncurses --without-opencl > /tmp/vkwc.log 2>&1 || { tail -15 /tmp/vkwc.log; exit 1; }
make include/private/vkd3d_version.h > /dev/null 2>&1 || { mkdir -p include/private; printf "#define VKD3D_VCS_ID \"\"\n" > include/private/vkd3d_version.h; }
make -j4 libvkd3d-shader.la > /tmp/vkwb.log 2>&1 || { tail -25 /tmp/vkwb.log; exit 1; }
mkdir -p $O; $H-strip --strip-unneeded -o $O/libvkd3d-shader-1.dll .libs/libvkd3d-shader-1.dll
