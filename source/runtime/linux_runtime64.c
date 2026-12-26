/* The runtime of the 64-bit builds (Android arm64, x86-64 Linux for trying things out): linux_runtime.c with guest memory in a block of its own (native_host64.h). */
#ifndef MAD2_NATIVE32
#define MAD2_NATIVE32 1
#endif
#if __SIZEOF_POINTER__ != 8
#error "linux_runtime64.c is for 64-bit targets"
#endif
#ifdef __ANDROID__
#define main mad2_runtime_main
#endif
#include "linux_runtime.c"
#ifdef __ANDROID__
#define MAD2_ANDROID_MAIN
#undef MAD2_NATIVE_ANDROID_H
#include "native_android.h"
#endif
