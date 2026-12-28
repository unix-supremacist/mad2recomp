#!/bin/sh
# build.sh OUTPUT DXVK-NATIVE-FOLDER [32|64]: the library for Linux (headers of DXVK's package for Linux)
set -e; cd "$(dirname "$0")"; ${CXX:-g++} -m"${3:-32}" -std=c++17 -O2 -fPIC -shared -fvisibility=hidden -Wall -Wno-non-virtual-dtor -Wno-unknown-pragmas -Wno-misleading-indentation -isystem "$2/usr/include/dxvk" -isystem ../third_party/include/vkd3d d3d9on11.cpp -static-libstdc++ -static-libgcc -Wl,--no-undefined -ldl -o "$1"
