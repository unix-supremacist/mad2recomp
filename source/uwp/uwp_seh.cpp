/* Exception-handler probe, in a tiny file of its own: MSVC-style __try/__except
 * in the main file confused the clang parser once the DirectX/WinRT headers
 * were included (it treated __try as an identifier).  Here only windows.h is
 * present.  Returns (veh_called << 1) | seh_caught. */
#include <windows.h>

static volatile LONG g_veh_hits;
static LONG CALLBACK probe_veh(PEXCEPTION_POINTERS ep) {
    if (ep && ep->ExceptionRecord && ep->ExceptionRecord->ExceptionCode == 0xE0001234u)
        InterlockedIncrement(&g_veh_hits);
    return EXCEPTION_CONTINUE_SEARCH;
}

extern "C" int mad2_probe_exception_once(void) {
    g_veh_hits = 0;
    void *h = AddVectoredExceptionHandler(1, probe_veh);
    int caught = 0;
    __try {
        RaiseException(0xE0001234u, 0, 0, nullptr);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        caught = 1;
    }
    if (h) RemoveVectoredExceptionHandler(h);
    return (int)((g_veh_hits ? 1 : 0) << 1) | caught;
}
