/* Boot-progress reporting for the streamed demo/game load.
 * Part of linux_runtime.c; included there in its original position. */
/* ---- boot progress --------------------------------------------------
 * The demo load streams ~132 MB of level archive and takes 30-120 s; tell
 * the user WHAT is happening and how far along, on stderr and in the window
 * title. MAD2_BOOT_QUIET=1 silences it. */
static int mad2_boot_quiet(void) {
    static int v = -1;
    if (v < 0) {
        const char *e = getenv("MAD2_BOOT_QUIET");
        v = (e && *e && strcmp(e, "0")) ? 1 : 0;
    }
    return v;
}
static double mad2_boot_elapsed(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)(ts.tv_sec - (time_t)start_monotonic) + ts.tv_nsec / 1e9;
}
static void mad2_boot_stage(const char *fmt, ...) {
    char msg[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    if (mad2_boot_quiet()) return;
    fprintf(stderr, "mad2-boot: [%5.1fs] %s\n", mad2_boot_elapsed(), msg);
    fflush(stderr);
    char title[300];
    snprintf(title, sizeof title, "MAD2 demo - %s", msg);
    mad2_native_set_title(title);
}
