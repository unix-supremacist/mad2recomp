/* The player's PC: one line for last-run.log (a slow game cannot be judged without it), and what Windows must be told so that a game gets the whole speed. */
#ifndef MAD2_NATIVE_PC_H
#define MAD2_NATIVE_PC_H
#ifdef _WIN32
/* Laptops with two graphics chips: the drivers of NVIDIA and AMD look for these names in the program file and then give it the strong one. Without them it gets the weak one of the processor. */
__attribute__((used)) __declspec(dllexport) DWORD NvOptimusEnablement = 1;
__attribute__((used)) __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
#endif
static void mad2_pc(void) {
    char cpu[52] = "?";
#if defined(__i386__) || defined(__x86_64__)
    unsigned r[13] = { 0 }; __asm__ volatile("cpuid" : "=a"(r[12]), "=b"(r[0]), "=c"(r[1]), "=d"(r[2]) : "a"(0x80000000u), "c"(0));
    if (r[12] >= 0x80000004u) { for (unsigned k = 0; k < 3; k++) __asm__ volatile("cpuid" : "=a"(r[4 * k]), "=b"(r[4 * k + 1]), "=c"(r[4 * k + 2]), "=d"(r[4 * k + 3]) : "a"(0x80000002u + k), "c"(0)); memcpy(cpu, r, 48); cpu[48] = 0; }
#endif
    char *s = cpu; while (*s == ' ') s++; for (size_t n = strlen(s); n && s[n - 1] == ' '; ) s[--n] = 0;
#ifdef _WIN32
    SYSTEM_INFO si; GetSystemInfo(&si); SYSTEM_POWER_STATUS ps; int bat = GetSystemPowerStatus(&ps) && !(ps.BatteryFlag & 128);           /* 128 = there is none */
#ifndef MAD2_UWP
    /* no saving of power on this program, and the fine clock it asks for (Windows 11 takes it away from programs it thinks unimportant) */
    struct { ULONG version, mask, state; } pt = { 1, 1 | 4, 0 }; union { FARPROC p; BOOL (WINAPI *f)(HANDLE, int, void *, DWORD); } set = { GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetProcessInformation") };
    if (set.p && !set.f(GetCurrentProcess(), 4 /* ProcessPowerThrottling */, &pt, sizeof pt)) { pt.mask = 1; set.f(GetCurrentProcess(), 4, &pt, sizeof pt); }          /* (Windows 10 knows only the first) */
#endif
    fprintf(stderr, "mad2-pc: %s, %u threads%s\n", s, (unsigned)si.dwNumberOfProcessors, !bat ? "" : ps.ACLineStatus == 0 ? ", on BATTERY (slower)" : ", a laptop on mains");
#else
    fprintf(stderr, "mad2-pc: %s, %ld threads\n", s, sysconf(_SC_NPROCESSORS_ONLN));
#endif
}
#endif
