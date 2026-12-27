#!/bin/bash
# Compile tools/gfx/post.hlsl into source/runtime/native_gfx_shaders.h and fx.hlsl into native_fx_shaders.h with the bundled 32-bit vkd3d-shader; then rebuild the runtime.
set -e
R=$(cd "$(dirname "$0")/../.." && pwd); T=$(mktemp -d); CC=${CLANG:-clang}
"$CC" -m32 -O1 -w -I"$R/source/third_party/include/vkd3d" "$R/tools/gfx/compile.c" -o "$T/compile" -ldl
LD_LIBRARY_PATH=$R/lib "$T/compile" "$R/tools/gfx/post.hlsl" "$R/lib/libvkd3d-shader.so.1" > "$T/out.h"
LD_LIBRARY_PATH=$R/lib "$T/compile" "$R/tools/gfx/fx.hlsl" "$R/lib/libvkd3d-shader.so.1" fx > "$T/fx.h"
mv "$T/out.h" "$R/source/runtime/native_gfx_shaders.h"; mv "$T/fx.h" "$R/source/runtime/native_fx_shaders.h"; rm "$T/compile"; rmdir "$T"
