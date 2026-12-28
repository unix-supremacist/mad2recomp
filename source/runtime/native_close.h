/* Closing from outside: the window's close button, the desktop's or the system's request to end (SIGTERM, Ctrl+C, a closed terminal), the launcher's Stop. All of them were read and thrown away, or killed the
 * program in the middle of a save. Now a save that has been asked for is finished first (3 seconds at most), then the program ends with 0. A second signal ends it at once. */
#ifndef NATIVE_CLOSE_H
#define NATIVE_CLOSE_H
static volatile sig_atomic_t mad2_close_sig; static volatile int mad2_close_on;
static void *mad2_close_leave(void *x) {
    u32 s = 0, o = mad2_cv_find("Savegame Request", 1, &s); int n = 0;
    for (; n < 60 && ((o && rd32(o + 8) == s && rd32(o + 0x24)) || mad2_save_open > 0); n++) usleep(50 * 1000);
    fprintf(stderr, "mad2-close: %s%s\n", (const char *)x, n ? ", after the save" : ""); fflush(NULL);
#ifdef MAD2_NATIVE32
    if (mad2_window_mode() == 2 && mad2_native_sdl) mad2_native_leave_fullscreen();
#endif
    _exit(0); return NULL;
}
static void mad2_close_ask(const char *why) {
    if (__sync_lock_test_and_set(&mad2_close_on, 1)) return;
    pthread_t t; if (pthread_create(&t, NULL, mad2_close_leave, (void *)why)) _exit(0); pthread_detach(t);
}
static void mad2_close_event(const unsigned char *ev) {      /* SDL_EVENT_QUIT, SDL_EVENT_WINDOW_CLOSE_REQUESTED */
    unsigned t; memcpy(&t, ev, 4); if (t == 0x100 || t == 0x210) mad2_close_ask("the window was closed");
}
#ifndef _WIN32
static void mad2_close_signal(int sig) { if (mad2_close_sig) _exit(128 + sig); mad2_close_sig = sig; }
static void *mad2_close_wait(void *x) { (void)x; for (;;) { usleep(50 * 1000); if (mad2_close_sig) { mad2_close_ask(mad2_close_sig == SIGINT ? "Ctrl+C" : "asked to end"); return NULL; } } }
static void mad2_close_init(void) {
    pthread_t t; if (pthread_create(&t, NULL, mad2_close_wait, NULL)) return; pthread_detach(t);
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = mad2_close_signal; sa.sa_flags = SA_RESTART; sigemptyset(&sa.sa_mask);
    static const int S[] = { SIGTERM, SIGINT, SIGHUP }; for (int i = 0; i < 3; i++) { struct sigaction was; if (!sigaction(S[i], NULL, &was) && was.sa_handler != SIG_IGN) sigaction(S[i], &sa, NULL); }
}
#else
static void mad2_close_init(void) { }
#endif
#endif
