/* UWP build glue for vkd3d-shader 2.0 (libs/vkd3d-shader):
 * the CRT environment helpers vkd3d's debug/error paths reference, and the
 * empty pseudo-relocator that keeps libmingw32's pseudo-reloc.o (which
 * imports VirtualProtect, not a UWP API) out of the link. */
#include <stdlib.h>
#include <errno.h>

static char *empty_env;

char *getenv(const char *k) { (void)k; return 0; }
int setenv(const char *k, const char *v, int overwrite) { (void)k; (void)v; (void)overwrite; return 0; }
errno_t _putenv_s(const char *k, const char *v) { (void)k; (void)v; return 0; }
void *__imp_getenv = (void *)&getenv;
void *__imp__putenv_s = (void *)&_putenv_s;

char ***__cdecl __p__environ(void) { return (char ***)&empty_env; }
void *__imp___p__environ = (void *)&__p__environ;

void _pei386_runtime_relocator(void) { }
