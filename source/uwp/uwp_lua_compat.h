/* Force-included when Lua is compiled for the MAD2_UWP build: Lua's Windows
 * loadlib.c calls LoadLibraryExA, which UWP forbids; packaged DLLs use
 * LoadPackagedLibrary instead.  The ordinary builds do not see this file. */
#include <windows.h>
HMODULE mad2_uwp_load_a(const char *name);
#define LoadLibraryExA(path, hfile, flags) ((HMODULE)mad2_uwp_load_a(path))
