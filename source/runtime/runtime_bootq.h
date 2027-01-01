/* Deferred engine-hotkey queue drained at safe guest import points.
 * Part of linux_runtime.c; included there in its original position. */
/* Diagnostic engine-hotkey deliveries (MAD2_BOOT_EVENT*). Present enqueues;
 * the import dispatcher drains, so no guest code runs inside Present. */
static u32 g_bootq[8];
static volatile unsigned g_bootq_head, g_bootq_tail;
static void mad2_bootq_push(u32 msg) {
    unsigned h = g_bootq_head;
    if (h - g_bootq_tail >= 8) return;
    g_bootq[h & 7] = msg;
    g_bootq_head = h + 1;
}
static void mad2_bootq_drain(unsigned esp_scratch) {
    static _Thread_local int in_bq; if (in_bq) return; in_bq = 1;
    for (;;) {
        unsigned t = g_bootq_tail;
        if (t == g_bootq_head) break;
        if (!__sync_bool_compare_and_swap(&g_bootq_tail, t, t + 1u)) continue;   /* another thread took it: never let the tail pass the head */
        u32 msg = g_bootq[t & 7];
        fprintf(stderr, "mad2-input: delivery of deferred engine hotkey 0x%X\n", msg);
        call_guest(0x401380u, msg, 0, 0, 0, esp_scratch);
    }
    in_bq = 0;
}
