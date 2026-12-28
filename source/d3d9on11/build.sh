#!/bin/sh
# build.sh linux32|linux64|win32|win64 OUTPUT [DXVK-NATIVE-FOLDER]: the library. Linux: with the headers of DXVK's package for Linux (dxvk-native); Windows: mingw-w64's g++.
set -e; cd "$(dirname "$0")"; F="-std=c++17 -O2 -Wall -Wno-non-virtual-dtor -Wno-unknown-pragmas -Wno-misleading-indentation -Wno-cast-function-type -isystem ../third_party/include/vkd3d d3d9on11.cpp -s -static-libstdc++ -static-libgcc"
case $1 in
linux*) ${CXX:-g++} -m"${1#linux}" -fPIC -shared -fvisibility=hidden -isystem "$3/usr/include/dxvk" $F -Wl,--no-undefined -ldl -o "$2";;
win32) ${CXX:-i686-w64-mingw32-g++} -msse2 -mstackrealign -shared $F -static -Wl,--kill-at -o "$2";;
win64) ${CXX:-x86_64-w64-mingw32-g++} -shared $F -static -o "$2";;
esac
