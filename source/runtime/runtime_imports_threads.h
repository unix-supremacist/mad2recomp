/* runtime import handlers: Thread creation/priority, events/semaphores/mutexes, waits and handle close.
 * Included by linux_runtime.c from inside the import dispatcher context;
 * returns 1 when the import was handled, 0 to keep looking. */
static int mad2_import_threads(XCtx *c, Stub *s) {
    if (!strcasecmp(s->name, "SetThreadIdealProcessor") || !strcasecmp(s->name, "SetThreadIdealProcessorEx")) {
        c->eax = 1;  /* "processor 1" */
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "CreateThread")) {
        /* (sec, stackSize, startProc, param, flags, *tid): stdcall 6.
         * Spawn a real pthread with a fresh XCtx on a private guest stack. */
        u32 proc = stack_arg(c, 2), param = stack_arg(c, 3),
            ptid = stack_arg(c, 5);
        static volatile u32 thread_n;
        /* Atomic: two guest threads creating threads concurrently used to
         * share an idx (same guest stack AND a clobbered g_thr[] entry -
         * joins then returned WAIT_OBJECT_0 for the wrong thread). */
        u32 idx = __sync_add_and_fetch(&thread_n, 1);
        if (idx > MAD2_MAX_TH) {
            fprintf(stderr, "mad2-runtime: CreateThread slot EXHAUSTED "
                    "(idx=%u > %d); waits on this handle will report failure. "
                    "Raise MAD2_MAX_TH.\n", idx, MAD2_MAX_TH);
        }
        struct guest_thread_arg *a = calloc(1, sizeof *a);
        a->proc = proc;
        a->param = param;
        a->stack_base = STACK_TOP - 0x40000ull * idx - 0x1000;
        pthread_t t;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        /* Translated frames are fat and AWL's XML recursion is deep, but a
         * 32-bit process has only ~3 GB of address space shared with the
         * guest heap and DXVK: 16 MB per worker is the sweet spot. */
        pthread_attr_setstacksize(&attr, (size_t)16 * 1024 * 1024);
        int pr = pthread_create(&t, &attr, guest_thread_main, a);
        pthread_attr_destroy(&attr);
        if (pr != 0) {
            c->eax = 0;
        } else {
            u32 h = 0x70030000u + idx * 4;
            guest_thread_register(idx, t);
            if (ptid) wr32(ptid, idx + 100);
            c->eax = h;
            fprintf(stderr, "mad2-runtime: CreateThread(proc=%08x param=%08x) -> %08x\n",
                    proc, param, h);
        }
        pop_args(c, 24);
        return 1;
    }
    if (!strcasecmp(s->name, "DeleteFileA")) {  /* retail title: never delete host files */
        { u32 pa = stack_arg(c, 0); char nb[300]; u32 k = 0;
          while (k < sizeof nb - 1 && xrc_mem[pa + k]) { nb[k] = xrc_mem[pa + k]; k++; }
          nb[k] = 0;
          for (char *q = nb; *q; q++) if (*q == '\\') *q = '/';
          const char *bn = strrchr(nb, '/'); bn = bn ? bn + 1 : nb;
          if (!getenv("MAD2_NO_SAVE_REDIRECT") && !strncmp(bn, "save_game", 9)) {
              mad2_cv_note_delete(bn);
              mad2_lua_event_push("file_delete", nb);
              /* The title screen's "delete save": the engine's own path is garbage here (see CreateFileA), so act on the
               * save directory, and rename instead of unlinking so a mistaken delete is recoverable. */
              char sd[1024], from[1400], to[1500]; mad2_save_dir(sd, sizeof sd);
              snprintf(from, sizeof from, "%s/%s", sd, bn); snprintf(to, sizeof to, "%s.deleted_by_game", from);
              errno = 0;
              int ok = rename(from, to) == 0;
              int de = ok ? 0 : mad2_winerr(errno ? errno : ENOENT);
              fprintf(stderr, "mad2-save: DeleteFile %s -> %s (kept as .deleted_by_game)\n", bn, ok ? "ok" : "no such file");
              g_tl_last_error = (u32)de; c->eax = ok ? 1 : 0; pop_args(c, 4); return 1; }
          fprintf(stderr, "mad2-runtime: DeleteFileA(\"%s\") stubbed (not deleted)\n", nb); }
        g_tl_last_error = 2; /* ERROR_FILE_NOT_FOUND */
        c->eax = 0;
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "SetPriorityClass")) {  /* title screen path */
        c->eax = 1;
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "GetPriorityClass")) {
        c->eax = 0x20; /* NORMAL_PRIORITY_CLASS */
        pop_args(c, 4);
        return 1;
    }
    if (!strcasecmp(s->name, "SetThreadPriority") || !strcasecmp(s->name, "SetThreadAffinityMask")) {
        c->eax = 1;
        pop_args(c, 8);
        return 1;
    }
#ifdef MAD2_NATIVE32
    if (!strcasecmp(s->name, "CreateSemaphoreA") || !strcasecmp(s->name, "CreateSemaphoreW")) {
        c->eax = mad2_semaphore_create(stack_arg(c, 1), stack_arg(c, 2));
        if (getenv("MAD2_TRACE_WAIT")) {
            char nb[80]; nb[0] = 0;
            u32 np = stack_arg(c, 3);
            if (np > 0x10000u && np < 0xf0000000u)
                for (int k = 0; k < 79 && rd8(np + k); k++) nb[k] = (char)rd8(np + k), nb[k + 1] = 0;
            fprintf(stderr, "mad2-sem: create tesp=%08x h=%08x init=%u max=%u name='%s'\n",
                    c->esp, c->eax, stack_arg(c, 1), stack_arg(c, 2), nb);
        }
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "CreateEventA") || !strcasecmp(s->name, "CreateEventW")) {
        c->eax = mad2_event_create(stack_arg(c, 1), stack_arg(c, 2));
        if (getenv("MAD2_TRACE_WAIT")) {
            char nb[80]; nb[0] = 0;
            u32 np = stack_arg(c, 3);
            if (np > 0x10000u && np < 0xf0000000u)
                for (int k = 0; k < 79 && rd8(np + k); k++) nb[k] = (char)rd8(np + k), nb[k + 1] = 0;
            fprintf(stderr, "mad2-sem: create-event tesp=%08x h=%08x manual=%u init=%u name='%s'\n",
                    c->esp, c->eax, stack_arg(c, 1), stack_arg(c, 2), nb);
        }
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "CreateMutexA") || !strcasecmp(s->name, "CreateMutexW")) {
        c->eax = mad2_mutex_create();
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "ReleaseMutex")) {
        u32 h = stack_arg(c, 0);
        c->eax = mad2_event_set(h, 1);
        if (mad2_sync_log_on())
            fprintf(stderr, "mad2-sync: ReleaseMutex h=%08x ok=%u\n", h, c->eax);
        pop_args(c, 4);
        return 1;
    }
#endif
    if (!strcasecmp(s->name, "CreateSemaphoreA") || !strcasecmp(s->name, "CreateSemaphoreW") ||
        !strcasecmp(s->name, "CreateEventA") || !strcasecmp(s->name, "CreateEventW") ||
        !strcasecmp(s->name, "CreateMutexA") || !strcasecmp(s->name, "CreateMutexW")) {
        c->eax = 0x00020000u + (tls_next++ & 0xfff);
        pop_args(c, 16);
        return 1;
    }
    if (!strcasecmp(s->name, "WaitForSingleObject")) {
        u32 h = stack_arg(c, 0), ms = stack_arg(c, 1);
        if (getenv("MAD2_TRACE_WAIT"))
            fprintf(stderr, "mad2-wait: tesp=%08x h=%08x ms=%08x eip=%08x\n",
                    c->esp, h, ms, g_cur_guest_eip);
        int ti = guest_thread_of(h);
        if (ti) {
            /* a guest thread handle: block until it exits (bring-up: the
             * engine's loader/audio threads must complete their startup) */
            void *rv;
            if (getenv("MAD2_TRACE_WAIT"))
                fprintf(stderr, "mad2-wait: tesp=%08x joining guest thread idx=%d\n", c->esp, ti);
            if (!g_thr[ti]) {
                fprintf(stderr, "mad2-runtime: WaitForSingleObject on unregistered "
                        "thread handle %08x (idx=%d) -> WAIT_FAILED\n", h, ti);
                c->eax = 0xffffffffu;   /* WAIT_FAILED: never claim completion */
            } else {
                /* Joining BLOCKS: the guest GIL must drop here or the joined
                 * thread can never run to completion (the hang samples named
                 * this exact deadlock: main in pthread_join holding the GIL
                 * while every worker waits on the GIL). */
                mad2_gil_release();
                int jrc = pthread_join(g_thr[ti], &rv);
                mad2_gil_acquire();
                if (jrc != 0) {
                    /* The old code returned WAIT_OBJECT_0 unconditionally, so
                     * a failed join (bad slot, already joined) told the engine
                     * a still-running thread had finished - a silent handshake
                     * race. Report failure honestly. */
                    fprintf(stderr, "mad2-runtime: pthread_join(idx=%d h=%08x) FAILED rc=%d "
                            "-> WAIT_FAILED (thread may still be running)\n", ti, h, jrc);
                    c->eax = 0xffffffffu;
                } else {
                    c->eax = 0;  /* WAIT_OBJECT_0 */
                }
            }
        } else {
#ifdef MAD2_NATIVE32
            c->eax = mad2_sync_wait(h, ms);
            if (c->eax == 258u && getenv("MAD2_WAIT_RA")) {
                static u32 wh[8]; static unsigned wn[8], nwh;
                unsigned k = 0; for (; k < nwh; k++) if (wh[k] == h) break;
                if (k == nwh && nwh < 8) wh[nwh++] = h;
                if (k < 8 && wn[k]++ < 3) {
                    fprintf(stderr, "mad2-waitra: h=%08x ms=%u ra=%08x esp=%08x\n", h, ms, rd32(c->esp), c->esp);
                    if (wn[k] == 1) {
                        fprintf(stderr, "mad2-waitstack h=%08x:", h);
                        for (u32 q = 0; q < 96; q++) fprintf(stderr, " %08x", rd32(c->esp + 4 * q));
                        fprintf(stderr, "\n");
                    }
                }
            }
#else
            c->eax = 0;  /* already signaled / no real sync objects yet */
#endif
            if (getenv("MAD2_TRACE_WAIT_RET")) {
                static unsigned long long wait_logged;
                static time_t gate_after = -1;
                if (gate_after < 0) {
                    const char *g = getenv("MAD2_WAIT_GATE");
                    gate_after = g ? (time_t)atol(g) : 0;
                }
                struct timespec _ts; clock_gettime(CLOCK_MONOTONIC, &_ts);
                int gated = gate_after && _ts.tv_sec < (time_t)start_monotonic + gate_after;
                if ((wait_logged++ < 200 || (c->eax == 258u)) && !gated)
                    fprintf(stderr, "mad2-waitret: t=%ld.%03ld th=%lu h=%08x ms=%08x -> %u eip=%08x\n",
                            _ts.tv_sec, _ts.tv_nsec / 1000000,
                            (unsigned long)pthread_self(), h, ms, c->eax,
                            g_cur_guest_eip);
            }
        }
        pop_args(c, 8);
        return 1;
    }
    if (!strcasecmp(s->name, "ReleaseSemaphore")) {
        /* (hSemaphore, lReleaseCount, lpPreviousCount): stdcall 3 args */
#ifdef MAD2_NATIVE32
        u32 previous = 0;
        c->eax = mad2_semaphore_release(stack_arg(c, 0), stack_arg(c, 1), &previous);
        if (getenv("MAD2_TRACE_WAIT"))
            fprintf(stderr, "mad2-sem: release tesp=%08x h=%08x count=%u ok=%u\n",
                    c->esp, stack_arg(c, 0), stack_arg(c, 1), c->eax);
        if (c->eax && stack_arg(c, 2)) wr32(stack_arg(c, 2), previous);
#else
        c->eax = 1;
#endif
        pop_args(c, 12);
        return 1;
    }
#ifdef MAD2_NATIVE32
    if (!strcasecmp(s->name, "SetEvent") || !strcasecmp(s->name, "ResetEvent")) {
        c->eax = mad2_event_set(stack_arg(c, 0), !strcasecmp(s->name, "SetEvent"));
        if (getenv("MAD2_EVENT_RA")) {
            static unsigned evn;
            if (evn++ < 60)
                fprintf(stderr, "mad2-evra: %s h=%08x ra=%08x tid=%lu\n", s->name, stack_arg(c, 0), rd32(c->esp), (unsigned long)pthread_self());
        }
        if (getenv("MAD2_TRACE_WAIT")) {
            struct timespec _ts; clock_gettime(CLOCK_MONOTONIC, &_ts);
            fprintf(stderr, "mad2-sem: t=%ld.%03ld %s h=%08x ok=%u\n",
                    _ts.tv_sec, _ts.tv_nsec / 1000000, s->name, stack_arg(c, 0), c->eax);
        }
        if (0)
            fprintf(stderr, "mad2-sem: %s tesp=%08x h=%08x ok=%u\n",
                    s->name, c->esp, stack_arg(c, 0), c->eax);
        pop_args(c, 4);
        return 1;
    }
#endif
    if (!strcasecmp(s->name, "CloseHandle") && !getenv("MAD2_FH_NOCLOSE")) {
        /* Release the file slot. The table was 64 entries and CloseHandle was a
         * no-op, so bigger levels (which open the .arc once per resource) ran out,
         * CreateFile failed, and igFileContext::open dereferenced null. */
        u32 h = stack_arg(c, 0);
        if (h >= 0x70020000u && (h - 0x70020000u) / 4 < MAD2_MAX_FH && ((h - 0x70020000u) & 3u) == 0) {
            u32 idx = (h - 0x70020000u) / 4;
            if (g_fh[idx]) {
                FILE *cf = g_fh[idx];
                int atomic = g_fh_atomic_tmp[idx][0] != 0, ok = 1, aerr = 0;
                if (atomic) {
                    errno = 0; if (fflush(cf) != 0) { ok = 0; aerr = errno; }
                    if (ok) { int fd = fileno(cf); errno = 0; if (fd >= 0 && fsync(fd) != 0) { ok = 0; aerr = errno; } }
                    errno = 0; if (fclose(cf) != 0) { ok = 0; if (!aerr) aerr = errno; }
                    g_fh[idx] = NULL;
                    if (ok) {
#ifdef _WIN32
                        if (!mad2_win_move_replace_u8(g_fh_atomic_tmp[idx], g_fh_atomic_final[idx])) {
                            ok = 0; g_tl_last_error = (u32)GetLastError();
                        }
#else
                        errno = 0;
                        if (rename(g_fh_atomic_tmp[idx], g_fh_atomic_final[idx]) != 0) {
                            ok = 0; g_tl_last_error = mad2_winerr(errno ? errno : EIO);
                        }
#endif
                    } else g_tl_last_error = mad2_winerr(aerr ? aerr : EIO);
                    if (!ok) {
                        remove(g_fh_atomic_tmp[idx]);
                        fprintf(stderr, "mad2-save: atomic save %s FAILED (error %u); old file kept\n",
                                g_fh_atomic_final[idx], g_tl_last_error);
                    } else {
                        mad2_savefix_init();
                        if (mad2_sv.trace) fprintf(stderr, "mad2-save: atomic %s -> %s\n", g_fh_atomic_tmp[idx], g_fh_atomic_final[idx]);
                    }
                    g_fh_atomic_tmp[idx][0] = 0;
                } else fclose(cf);
                if (mad2_save_open == (int)idx + 1) mad2_save_open = 0;
                mad2_pk_close(g_pk[idx]); g_pk[idx] = NULL;
                g_fh_name[idx][0] = 0;
                fh_stream_flag[idx] = 0; fh_stream_done[idx] = 0; fh_stream_size[idx] = 0; fh_stream_pct[idx] = 0;
                __atomic_store_n(&g_fh[idx], NULL, __ATOMIC_RELEASE);   /* last: another thread may claim the slot now */
                c->eax = ok ? 1 : 0;
                pop_args(c, 4);
                return 1;
            }
        }
    }
    if (!strcasecmp(s->name, "SetEvent") || !strcasecmp(s->name, "ResetEvent") ||
        !strcasecmp(s->name, "CloseHandle")) {
        if (!strcasecmp(s->name, "CloseHandle") && getenv("MAD2_TRACE_FDS"))
            fprintf(stderr, "mad2-fds: CloseHandle h=%08x (no-op; host FILE* kept) ra=%08x\n",
                    stack_arg(c, 0), rd32(c->esp));
        c->eax = 1;
        pop_args(c, 4);
        return 1;
    }
    return 0;
}
