set -e; mkdir -p /tmp/vk && cd /tmp/vk
ac_cv_lib_soname_vulkan=libvulkan.so.1 /w/vkd3d-2.0/configure --host=i686-linux-gnu CC="gcc -m32" CFLAGS="-O2 -msse2 -mfpmath=sse -ffile-prefix-map=/w/=" --disable-tests --disable-demos --without-ncurses --without-opencl > /tmp/vkc.log 2>&1 || { tail -15 /tmp/vkc.log; exit 1; }
make include/private/vkd3d_version.h > /dev/null 2>&1 || { mkdir -p include/private; printf "#define VKD3D_VCS_ID \"\"\n" > include/private/vkd3d_version.h; }
make -j5 libvkd3d-shader.la > /tmp/vkb.log 2>&1 || { tail -15 /tmp/vkb.log; exit 1; }
mkdir -p /w/out32; strip --strip-unneeded -o /w/out32/libvkd3d-shader.so.1 .libs/libvkd3d-shader.so.1
