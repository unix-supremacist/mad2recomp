/* UWP build glue for the Direct3D 9 on 11 renderer (source/d3d9on11):
 * the CRT/environment and unwinder references that mingw's static libstdc++
 * would otherwise import from desktop DLLs UWP forbids.  The renderer under
 * MAD2_UWP never calls getenv, and no C++ exception is expected to unwind. */
#include <stdlib.h>

static char *empty_env;

char *getenv(const char *k) { (void)k; return 0; }
void *__imp_getenv = (void *)&getenv;

/* dllcrt2.o calls this; an empty one keeps libmingw32's pseudo-reloc.o
 * (which imports VirtualProtect) out of the link.  The image has no
 * runtime pseudo-relocations. */
void _pei386_runtime_relocator(void) { }

/* libgcc_eh's unwind-seh imports these from the desktop DLL set; UWP allows
 * only the api-ms-win-core-rtlsupport imports that come from WindowsApp.lib.
 * Stubs satisfy the link and are never reached without an exception. */
static void stub_capture(void *context) { (void)context; }
static unsigned long long stub_unwind(void *a, void *b, unsigned long long ip, void *c,
                                      void *d, void *e, void *f, void *g) {
    (void)a; (void)b; (void)ip; (void)c; (void)d; (void)e; (void)f; (void)g;
    return 0;
}
void *__imp_RtlCaptureContext = (void *)&stub_capture;
void *__imp_RtlVirtualUnwind = (void *)&stub_unwind;
