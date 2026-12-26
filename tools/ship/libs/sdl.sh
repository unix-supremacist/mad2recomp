# sdl.sh 32|64: SDL3 with every sound, window and controller system it can load at run time
set -e; B=$1; cd /tmp; F=-m$B; [ $B = 32 ] && { export PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig; X="-DCMAKE_LIBRARY_PATH=/usr/lib/i386-linux-gnu -DCMAKE_LIBRARY_ARCHITECTURE=i386-linux-gnu"; }
cmake -G Ninja -S /w/SDL3-3.4.22 -B sdl$B -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS="$F -ffile-prefix-map=/w/=" -DCMAKE_CXX_FLAGS=$F -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF $X > /tmp/sdl.log 2>&1 || { tail -20 /tmp/sdl.log; exit 1; }
ninja -C sdl$B -j5 > /tmp/sdlb.log 2>&1 || { tail -20 /tmp/sdlb.log; exit 1; }
mkdir -p /w/out$B; strip --strip-unneeded -o /w/out$B/libSDL3.so.0 sdl$B/libSDL3.so.0
