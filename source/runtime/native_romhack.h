/* Romhack extra collectibles (monkeys and coins) and their placement packs.
 *
 * Packs live in <mods>/data/romhack/*.pack (strict line format, documented in
 * docs/MODS.md).  The runtime validates them, clones the game's own collectible
 * actors at level start with AbstractPlacement::AddClone, and tracks each cloned
 * actor by its stable placement ID.  Extra actors carry an AbstractPlacement.ID
 * >= RH_ID_BASE; the collectible scripts are patched once by
 * tools/content/build_romhack.py to skip the vanilla save-array and counter
 * writes for those IDs while keeping the normal pickup presentation, magnet /
 * repulser behavior and removal.  Collected state belongs solely to the
 * per-save sidecar save_gameN.romhack; the game's own save file/format is never
 * changed.
 *
 * The Lua table `romhack` is the only interface mods use (mods/lib/romhack.lua
 * wraps it).  Lua callbacks and the game's guest thread can both call into this
 * module, so shared state lives behind rh_mu; the game thread works on its own
 * snapshot (rh_use) and reconciles it at the start of mad2_rh_service().
 */
#ifndef MAD2_NATIVE_ROMHACK_H
#define MAD2_NATIVE_ROMHACK_H

#define RH_ID_BASE 1000000u
#define RH_MAX_PACKS 16
#define RH_MAX_ENTRIES 4096
#define RH_MAX_LEVEL_ENTRIES 256
#define RH_MAX_COLLECTED 4096
#define RH_MAX_LIVE 512
#define RH_MAX_SEQS 192
#define RH_MAX_RETIRED 1024
#define RH_PACK_ID 48
#define RH_LEVEL_LEN 48
#define RH_ID_LEN 160
#define RH_NAME_LEN 80

struct rh_entry {
    char id[RH_ID_LEN], level[RH_LEVEL_LEN];
    unsigned char kind;          /* 0 monkey, 1 coin */
    int seq, value, pack;
    float x, y, z, yaw;
};
struct rh_pack {
    char id[RH_PACK_ID], name[RH_NAME_LEN];
    int version, enabled;
};
struct rh_defs {
    int npacks, nentries;
    struct rh_pack packs[RH_MAX_PACKS];
    struct rh_entry entries[RH_MAX_ENTRIES];
};
struct rh_live {
    u32 a;
    unsigned char kind;
    char id[RH_ID_LEN];
};
struct rh_seq {
    char level[RH_LEVEL_LEN];
    int kind, n;
};

/*
 * Canonical level names are the .bld archive basenames the launcher and the
 * level tracker use (case preserved, no extension).  The game's "loaded level"
 * text (the level_start event's argument) is compared case-insensitively and
 * with spaces/underscores ignored, so WATERHOLE, Morts_Adventure and the
 * minigame aliases all map to the same pack-facing name.
 */
static const char *const rh_levels[] = {
    "title", "DutyFree", "animal_chess", "VolcanoRave", "ConvoyChase", "FixThePlane", "Waterhole",
    "RoP_MusicalChairs", "RitesOfPassage", "IslandFever", "MartyRace", "BraveNewWild", "DrMelman",
    "map", "Watercaves", "Wooing_Gloria", "DivingLocation_IslandFever", "DivingLocation_PrepareToLaunch",
    "DivingLocation_RitesOfPassage", "DivingLocation_Waterhole", "Morts_Adventure", "Prepare2Launch",
    "Prepare2Launch_Plane", "Dam_Busters", "Golf_minigame", "golf_3holes", "golf_baggagecheck",
    "golf_cake", "golf_cratercrossing", "golf_crossedpaths", "golf_foosaBall", "golf_junkyard",
    "golf_lovelylumps", "golf_maze", "golf_ravenousRhinos", "golf_targetTree", "penguins", "penguins2",
    "Card_Match_Game", "Minigame_HotDurian", "Minigame_Diving_Location_Menu", "HungryHippo", "Soccer",
    "Credits", "MultiplayerTourneyFinish", "Waterhole_Demo", "ConvoyChase_Demo", "Morts_Adventure_Demo",
    NULL
};

static struct rh_defs rh_want, rh_use;      /* rh_want behind rh_mu, rh_use game thread only */
static pthread_mutex_t rh_mu = PTHREAD_MUTEX_INITIALIZER;
static int rh_want_enabled = 1, rh_use_enabled;
static volatile int rh_sync, rh_respawn, rh_forget_live, rh_pending_spawn;
static volatile int rh_vals_dirty = 1, rh_reapply_values;
static int rh_wait_try; static u32 rh_spawn_next;
static u32 rh_start_tick;
static char rh_level[RH_LEVEL_LEN];         /* canonical; behind rh_mu */
static char rh_error[256];                  /* behind rh_mu */
static char rh_io_error[200];               /* sidecar error; behind rh_mu */
static int rh_active_slot = -1, rh_dirty;   /* behind rh_mu */
static char rh_collected[RH_MAX_COLLECTED][RH_ID_LEN]; static int rh_ncollected;      /* behind rh_mu */
static struct rh_live rh_live[RH_MAX_LIVE]; static int rh_nlive;      /* behind rh_mu */
static u32 rh_player_a; static float rh_player_pos[3]; static int rh_player_ok;      /* behind rh_mu */
static u32 rh_f_clone, rh_facing, rh_var; static int rh_clone_init;      /* game thread */
static struct rh_live rh_snap[RH_MAX_LIVE]; static int rh_nsnap;      /* game thread scratch */
static char rh_got_ids[RH_MAX_LIVE][RH_ID_LEN]; static int rh_ngot;      /* game thread scratch */
static struct rh_entry rh_pend[RH_MAX_LEVEL_ENTRIES]; static int rh_npend;      /* game thread scratch */
static u32 rh_made[RH_MAX_LEVEL_ENTRIES]; static int rh_nmade;      /* game thread scratch */
static char rh_pnot[RH_MAX_SEQS][RH_LEVEL_LEN]; static int rh_pnot_k[RH_MAX_SEQS], rh_pnot_next[RH_MAX_SEQS], rh_pnnot;
static char rh_pret[RH_MAX_RETIRED][RH_LEVEL_LEN]; static int rh_pret_k[RH_MAX_RETIRED], rh_pret_n[RH_MAX_RETIRED], rh_pnret;

static void rh_say(const char *f, ...) {
    va_list v; va_start(v, f); char msg[256]; vsnprintf(msg, sizeof msg, f, v); va_end(v);
    fprintf(stderr, "mad2-romhack: %s\n", msg);
}
static int rh_streq_ci(const char *a, const char *b) {
    if (!a || !b) return 0;
    while (*a && *b) { int x = (unsigned char)*a, y = (unsigned char)*b; if (x >= 'A' && x <= 'Z') x += 32; if (y >= 'A' && y <= 'Z') y += 32; if (x != y) return 0; a++; b++; }
    return !*a && !*b;
}
static int rh_norm_char(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
static int rh_norm_eq(const char *a, const char *b) {
    if (!a || !b) return 0;
    for (;;) {
        while (*a == ' ' || *a == '\t' || *a == '_' || *a == '-') a++;
        while (*b == ' ' || *b == '\t' || *b == '_' || *b == '-') b++;
        if (!*a || !*b) return !*a && !*b;
        if (rh_norm_char((unsigned char)*a) != rh_norm_char((unsigned char)*b)) return 0;
        a++; b++;
    }
}
static const char *rh_level_canon(const char *s) {
    if (!s || !*s) return NULL;
    for (int i = 0; rh_levels[i]; i++) if (!strcasecmp(s, rh_levels[i])) return rh_levels[i];
    if (!strncasecmp(s, "title", 5)) return "title";
    for (int i = 0; rh_levels[i]; i++) if (rh_norm_eq(s, rh_levels[i])) return rh_levels[i];
    return NULL;
}
static int rh_pack_id_ok(const char *s) {
    if (!s || !*s || strlen(s) >= RH_PACK_ID) return 0;
    for (const char *p = s; *p; p++) { char c = *p; if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return 0; }
    return 1;
}
static int rh_id_ok(const char *s) {
    if (!s || !*s || strlen(s) >= RH_ID_LEN) return 0;
    for (const char *p = s; *p; p++) { char c = *p; if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')) return 0; }
    return 1;
}
static int rh_kind_of(const char *s) { return !strcmp(s, "monkey") ? 0 : !strcmp(s, "coin") ? 1 : -1; }
static const char *rh_kind_name(int k) { return k ? "coin" : "monkey"; }
static int rh_seq_find(int kind, const char *level, int *out) {
    for (int i = 0; i < rh_pnnot; i++) if (rh_pnot_k[i] == kind && !strcmp(rh_pnot[i], level)) { if (out) *out = rh_pnot_next[i]; return 1; }
    return 0;
}
static int rh_retired_find(int kind, const char *level, int seq) {
    for (int i = 0; i < rh_pnret; i++) if (rh_pret_k[i] == kind && rh_pret_n[i] == seq && !strcmp(rh_pret[i], level)) return 1;
    return 0;
}

/* ---- sidecar (per save slot) --------------------------------------------- */
static void rh_sidecar_path(int slot, char *out, size_t n) {
    char sd[1024]; mad2_save_dir(sd, sizeof sd);
    snprintf(out, n, "%s/save_game%d.romhack", sd, slot);
}
static int rh_file_exists(const char *p) { FILE *f = fopen(p, "rb"); if (!f) return 0; fclose(f); return 1; }
static int rh_backup_file(const char *path, const char *suffix) {
    char dst[1400]; snprintf(dst, sizeof dst, "%s.%s", path, suffix);
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    FILE *o = fopen(dst, "wb"); if (!o) { fclose(f); return 0; }
    char buf[4096]; size_t n; int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) if (fwrite(buf, 1, n, o) != n) { ok = 0; break; }
    if (ferror(f)) ok = 0;
    if (fclose(o) != 0) ok = 0;
    fclose(f);
    return ok;
}
static int rh_replace_file(const char *tmp, const char *path) {
#ifdef _WIN32
    return mad2_win_move_replace_u8(tmp, path) != 0;
#else
    return rename(tmp, path) == 0;
#endif
}
static int rh_is_collected_locked(const char *id) {
    for (int i = 0; i < rh_ncollected; i++) if (!strcmp(rh_collected[i], id)) return 1;
    return 0;
}
static int rh_add_collected_locked(const char *id) {
    if (rh_is_collected_locked(id)) return 0;
    if (rh_ncollected >= RH_MAX_COLLECTED) { rh_say("collected set full, ignoring %s", id); return 0; }
    snprintf(rh_collected[rh_ncollected++], RH_ID_LEN, "%s", id);
    return 1;
}
static int rh_id_cmp(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }
static void rh_load_sidecar_locked(int slot) {
    rh_ncollected = 0; rh_dirty = 0; rh_io_error[0] = 0;
    if (slot < 0) return;
    char path[1200], line[512]; rh_sidecar_path(slot, path, sizeof path);
    FILE *f = fopen(path, "r"); if (!f) return;
    int ok = 1, first = 1, n = 0;
    while (fgets(line, sizeof line, f)) {
        size_t l = strlen(line);
        if (l == sizeof line - 1 && line[l - 1] != '\n' && !feof(f)) { ok = 0; break; }      /* line too long */
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
        if (!line[0]) continue;
        if (first) { first = 0; if (strcmp(line, "romhack-sidecar 1")) { ok = 0; break; } continue; }
        if (strncmp(line, "collected ", 10) || !rh_id_ok(line + 10)) { ok = 0; break; }
        if (n >= RH_MAX_COLLECTED) { ok = 0; break; }
        n++;
        rh_add_collected_locked(line + 10);
    }
    if (ferror(f)) ok = 0;
    fclose(f);
    if (first) ok = 0;      /* empty file */
    if (!ok) {
        char msg[256]; snprintf(msg, sizeof msg, "corrupt sidecar %s; preserving as .corrupt and ignoring it", path);
        fprintf(stderr, "mad2-romhack: %s\n", msg);
        if (!rh_backup_file(path, "corrupt")) fprintf(stderr, "mad2-romhack: could not copy %s to .corrupt\n", path);
        rh_ncollected = 0; rh_dirty = 0;
        snprintf(rh_io_error, sizeof rh_io_error, "corrupt sidecar preserved as .corrupt");
    } else {
        fprintf(stderr, "mad2-romhack: loaded %d collected record(s) from save_game%d.romhack\n", rh_ncollected, slot);
    }
}
static int rh_write_sidecar_locked(int slot) {
    if (slot < 0) return 0;
    char path[1200], tmp[1240]; rh_sidecar_path(slot, path, sizeof path); snprintf(tmp, sizeof tmp, "%s.tmp", path);
    qsort(rh_collected, (size_t)rh_ncollected, RH_ID_LEN, rh_id_cmp);
    FILE *f = fopen(tmp, "w");
    if (!f) {
        snprintf(rh_io_error, sizeof rh_io_error, "cannot write %s (old sidecar left intact)", path);
        fprintf(stderr, "mad2-romhack: %s\n", rh_io_error); return 0;
    }
    fputs("romhack-sidecar 1\n", f);
    for (int i = 0; i < rh_ncollected; i++) fprintf(f, "collected %s\n", rh_collected[i]);
    int fail = ferror(f) || fflush(f) != 0;
    if (fclose(f) != 0) fail = 1;
    if (fail) {
        remove(tmp); snprintf(rh_io_error, sizeof rh_io_error, "write failed for %s (old sidecar left intact)", path);
        fprintf(stderr, "mad2-romhack: %s\n", rh_io_error); return 0;
    }
    if (!rh_replace_file(tmp, path)) {
        remove(tmp); snprintf(rh_io_error, sizeof rh_io_error, "cannot replace %s (old sidecar left intact)", path);
        fprintf(stderr, "mad2-romhack: %s\n", rh_io_error); return 0;
    }
    rh_dirty = 0; rh_io_error[0] = 0;
    return 1;
}

/* ---- save lifecycle hooks ------------------------------------------------ */
static void mad2_rh_note_open(int slot) {
    pthread_mutex_lock(&rh_mu);
    if (slot != rh_active_slot) {
        if (rh_active_slot >= 0 && rh_dirty) rh_write_sidecar_locked(rh_active_slot);
        rh_active_slot = slot;
        rh_load_sidecar_locked(slot);
        rh_respawn = 1; rh_vals_dirty = 1;
    }
    pthread_mutex_unlock(&rh_mu);
}
static void mad2_rh_note_write(int slot, int fresh) {
    pthread_mutex_lock(&rh_mu);
    if (slot != rh_active_slot) {
        if (rh_active_slot >= 0 && rh_dirty) rh_write_sidecar_locked(rh_active_slot);
        rh_active_slot = slot;
        rh_load_sidecar_locked(slot);
        rh_respawn = 1; rh_vals_dirty = 1;
    }
    if (fresh) {
        rh_vals_dirty = 1;
        char path[1200], old[1400]; rh_sidecar_path(slot, path, sizeof path);
        snprintf(old, sizeof old, "%s.replaced", path);
        if (rh_file_exists(path)) {
            remove(old);
            if (rename(path, old) != 0) { snprintf(rh_io_error, sizeof rh_io_error, "cannot back up %s as .replaced", path); fprintf(stderr, "mad2-romhack: %s\n", rh_io_error); }
            else fprintf(stderr, "mad2-romhack: new game in save_game%d; previous sidecar moved to .replaced\n", slot);
        } else fprintf(stderr, "mad2-romhack: new game in save_game%d (no previous sidecar)\n", slot);
        rh_ncollected = 0; rh_dirty = 0; rh_respawn = 1;
    } else {
        char path[1200]; rh_sidecar_path(slot, path, sizeof path);
        if (rh_dirty || rh_ncollected || rh_file_exists(path)) rh_write_sidecar_locked(slot);
    }
    pthread_mutex_unlock(&rh_mu);
}
static void mad2_rh_note_delete(int slot) {
    pthread_mutex_lock(&rh_mu);
    char path[1200], dst[1400]; rh_sidecar_path(slot, path, sizeof path); snprintf(dst, sizeof dst, "%s.deleted_by_game", path);
    if (rh_file_exists(path)) {
        remove(dst);
        if (rename(path, dst) != 0) { snprintf(rh_io_error, sizeof rh_io_error, "cannot retire %s", path); fprintf(stderr, "mad2-romhack: %s\n", rh_io_error); }
        else fprintf(stderr, "mad2-romhack: retired sidecar for deleted save_game%d\n", slot);
    }
    if (rh_active_slot == slot) { rh_ncollected = 0; rh_dirty = 0; rh_active_slot = -1; rh_respawn = 1; }
    rh_vals_dirty = 1;
    pthread_mutex_unlock(&rh_mu);
}

/* ---- strict placement pack parser ---------------------------------------- */
static void rh_errf(char *err, size_t en, const char *file, int line, const char *fmt, ...) {
    if (err && en) {
        int n = line > 0 ? snprintf(err, en, "%s:%d: ", file, line) : snprintf(err, en, "%s: ", file);
        if (n < 0) n = 0; if ((size_t)n < en) { va_list v; va_start(v, fmt); vsnprintf(err + n, en - (size_t)n, fmt, v); va_end(v); }
    }
}
static int rh_pint(const char *s, long lo, long hi, long *out) {
    if (!s || !*s) return 0;
    char *e; errno = 0; long v = strtol(s, &e, 10);
    if (errno || *e || v < lo || v > hi) return 0;
    *out = v; return 1;
}
static int rh_pfloat(const char *s, float *out) {
    if (!s || !*s) return 0;
    char *e; errno = 0; float v = strtof(s, &e);
    if (errno || *e || !isfinite(v) || fabsf(v) > 1e7f) return 0;
    *out = v; return 1;
}
static int rh_tokenize(char *s, char **tok, int max, int *more) {
    int n = 0; *more = 0;
    while (*s) {
        while (*s == ' ' || *s == '\t') s++;
        if (!*s) break;
        if (n >= max) { *more = 1; break; }
        tok[n++] = s;
        while (*s && *s != ' ' && *s != '\t') s++;
        if (*s) *s++ = 0;
    }
    return n;
}
static int rh_parse_pack(const char *path, char *err, size_t en) {
    FILE *f = fopen(path, "rb");
    if (!f) { rh_errf(err, en, path, 0, "cannot open"); return 0; }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > (4 << 20)) { fclose(f); rh_errf(err, en, path, 0, "bad size"); return 0; }
    char line[1024], pid[RH_PACK_ID] = "", pname[RH_NAME_LEN] = "";
    int ln = 0, hdr = 0, have_id = 0, have_name = 0, have_ver = 0, pver = 0;
    int pack_index = rh_want.npacks, start_e = rh_want.nentries, ok = 1;
    rh_pnnot = rh_pnret = 0;
    if (pack_index >= RH_MAX_PACKS) { fclose(f); rh_errf(err, en, path, 0, "too many packs (cap %d)", RH_MAX_PACKS); return 0; }
    while (ok && fgets(line, sizeof line, f)) {
        ln++;
        size_t l = strlen(line);
        if (l == sizeof line - 1 && line[l - 1] != '\n' && !feof(f)) { rh_errf(err, en, path, ln, "line too long"); ok = 0; break; }
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r' || line[l - 1] == ' ' || line[l - 1] == '\t')) line[--l] = 0;
        char *p = line; while (*p == ' ' || *p == '\t') p++;
        if (!*p || *p == '#') continue;
        char *tok[12]; int more = 0, nt = rh_tokenize(p, tok, 12, &more);
        if (more) { rh_errf(err, en, path, ln, "too many fields"); ok = 0; break; }
        if (!hdr) {
            if (nt != 2 || strcmp(tok[0], "romhack-pack") || strcmp(tok[1], "1")) { rh_errf(err, en, path, ln, "expected 'romhack-pack 1'"); ok = 0; break; }
            hdr = 1; continue;
        }
        if (!strcmp(tok[0], "id")) {
            if (nt != 2 || have_id || !rh_pack_id_ok(tok[1])) { rh_errf(err, en, path, ln, "bad or duplicate id"); ok = 0; break; }
            for (int i = 0; i < rh_want.npacks; i++) if (!strcmp(rh_want.packs[i].id, tok[1])) { rh_errf(err, en, path, ln, "duplicate pack id %s", tok[1]); ok = 0; break; }
            if (!ok) break;
            snprintf(pid, sizeof pid, "%s", tok[1]); have_id = 1;
        } else if (!strcmp(tok[0], "name")) {
            if (nt < 2 || have_name) { rh_errf(err, en, path, ln, "bad or duplicate name"); ok = 0; break; }
            char nm[RH_NAME_LEN] = ""; size_t used = 0;
            for (int i = 1; i < nt; i++) {
                size_t k = strlen(tok[i]); if (used + k + 2 >= sizeof nm) { ok = 0; break; }
                for (size_t q = 0; q < k; q++) if ((unsigned char)tok[i][q] < 0x20 || (unsigned char)tok[i][q] > 0x7e) { ok = 0; break; }
                if (!ok) break;
                if (i > 1) nm[used++] = ' '; memcpy(nm + used, tok[i], k); used += k; nm[used] = 0;
            }
            if (!ok) { rh_errf(err, en, path, ln, "bad or too long name"); break; }
            snprintf(pname, sizeof pname, "%s", nm); have_name = 1;
        } else if (!strcmp(tok[0], "version")) {
            long v;
            if (nt != 2 || have_ver || !rh_pint(tok[1], 1, 1000000, &v)) { rh_errf(err, en, path, ln, "bad or duplicate version"); ok = 0; break; }
            pver = (int)v; have_ver = 1;
        } else if (!strcmp(tok[0], "seq")) {
            long nx;
            if (!have_id) { rh_errf(err, en, path, ln, "id must come before seq"); ok = 0; break; }
            const char *lv = nt == 4 ? rh_level_canon(tok[1]) : NULL; int kd = nt == 4 ? rh_kind_of(tok[2]) : -1;
            if (nt != 4 || !lv || kd < 0 || !rh_pint(tok[3], 1, 100000000, &nx)) { rh_errf(err, en, path, ln, "bad seq line"); ok = 0; break; }
            if (rh_seq_find(kd, lv, NULL)) { rh_errf(err, en, path, ln, "duplicate seq for %s %s", lv, rh_kind_name(kd)); ok = 0; break; }
            if (rh_pnnot >= RH_MAX_SEQS) { rh_errf(err, en, path, ln, "too many seq lines (cap %d)", RH_MAX_SEQS); ok = 0; break; }
            snprintf(rh_pnot[rh_pnnot], RH_LEVEL_LEN, "%s", lv); rh_pnot_k[rh_pnnot] = kd; rh_pnot_next[rh_pnnot] = (int)nx; rh_pnnot++;
        } else if (!strcmp(tok[0], "retired")) {
            long sq;
            const char *lv = nt == 4 ? rh_level_canon(tok[1]) : NULL; int kd = nt == 4 ? rh_kind_of(tok[2]) : -1;
            if (!have_id) { rh_errf(err, en, path, ln, "id must come before retired"); ok = 0; break; }
            if (nt != 4 || !lv || kd < 0 || !rh_pint(tok[3], 1, 100000000, &sq)) { rh_errf(err, en, path, ln, "bad retired line"); ok = 0; break; }
            if (rh_retired_find(kd, lv, (int)sq)) { rh_errf(err, en, path, ln, "duplicate retired entry"); ok = 0; break; }
            if (rh_pnret >= RH_MAX_RETIRED) { rh_errf(err, en, path, ln, "too many retired entries (cap %d)", RH_MAX_RETIRED); ok = 0; break; }
            snprintf(rh_pret[rh_pnret], RH_LEVEL_LEN, "%s", lv); rh_pret_k[rh_pnret] = kd; rh_pret_n[rh_pnret] = (int)sq; rh_pnret++;
        } else if (!strcmp(tok[0], "entry")) {
            if (!have_id) { rh_errf(err, en, path, ln, "id must come before entry"); ok = 0; break; }
            if (nt != 8 && nt != 9) { rh_errf(err, en, path, ln, "bad entry field count"); ok = 0; break; }
            const char *lv = rh_level_canon(tok[1]); int kd = rh_kind_of(tok[2]); long sq;
            if (!lv || kd < 0 || !rh_pint(tok[3], 1, 100000000, &sq)) { rh_errf(err, en, path, ln, "bad entry level/kind/seq"); ok = 0; break; }
            float v[4] = { 0, 0, 0, 0 };
            if (!rh_pfloat(tok[4], &v[0]) || !rh_pfloat(tok[5], &v[1]) || !rh_pfloat(tok[6], &v[2]) || !rh_pfloat(tok[7], &v[3])) { rh_errf(err, en, path, ln, "bad or non-finite coordinates"); ok = 0; break; }
            long val = 1;
            if (nt == 9) {
                if (!rh_pint(tok[8], 1, 1000, &val) || (kd == 0 && val != 1)) { rh_errf(err, en, path, ln, "bad entry value"); ok = 0; break; }
            }
            if (kd == 0) val = 1;
            if (rh_want.nentries >= RH_MAX_ENTRIES) { rh_errf(err, en, path, ln, "total placement cap (%d) exceeded", RH_MAX_ENTRIES); ok = 0; break; }
            int per = 0; for (int i = 0; i < rh_want.nentries; i++) if (!strcmp(rh_want.entries[i].level, lv)) per++;
            if (per >= RH_MAX_LEVEL_ENTRIES) { rh_errf(err, en, path, ln, "per-level placement cap (%d) exceeded for %s", RH_MAX_LEVEL_ENTRIES, lv); ok = 0; break; }
            char id[RH_ID_LEN]; snprintf(id, sizeof id, "%s.%s.%s.%ld", pid, lv, rh_kind_name(kd), sq);
            for (int i = start_e; i < rh_want.nentries; i++) if (!strcmp(rh_want.entries[i].id, id)) { rh_errf(err, en, path, ln, "duplicate entry id %s", id); ok = 0; break; }
            if (!ok) break;
            if (rh_retired_find(kd, lv, (int)sq)) { rh_errf(err, en, path, ln, "entry reuses retired id %s", id); ok = 0; break; }
            /* duplicate or near-duplicate positions are probably a mistake: keep the entry, warn clearly */
            for (int i = start_e; i < rh_want.nentries; i++) {
                struct rh_entry *o = &rh_want.entries[i];
                if (o->kind != kd || strcmp(o->level, lv)) continue;
                float dx = o->x - v[0], dy = o->y - v[1], dz = o->z - v[2];
                if (dx * dx + dy * dy + dz * dz <= 0.01f) {
                    fprintf(stderr, "mad2-romhack: warning: %s:%d: entry %s is within 0.1 m of %s\n", path, ln, id, o->id);
                    break;
                }
            }
            struct rh_entry *e = &rh_want.entries[rh_want.nentries++];
            memset(e, 0, sizeof *e);
            e->kind = (unsigned char)kd; e->seq = (int)sq; e->value = (int)val; e->pack = pack_index;
            e->x = v[0]; e->y = v[1]; e->z = v[2]; e->yaw = v[3];
            snprintf(e->id, sizeof e->id, "%s", id);
            snprintf(e->level, sizeof e->level, "%s", lv);
        } else { rh_errf(err, en, path, ln, "unknown directive %s", tok[0]); ok = 0; break; }
    }
    if (ferror(f) && ok) { rh_errf(err, en, path, ln, "read error"); ok = 0; }
    fclose(f);
    if (ok && !hdr) { rh_errf(err, en, path, 0, "missing 'romhack-pack 1' header"); ok = 0; }
    if (ok && (!have_id || !have_name || !have_ver)) { rh_errf(err, en, path, 0, "missing id, name or version"); ok = 0; }
    if (ok) {
        for (int i = start_e; i < rh_want.nentries && ok; i++) {
            struct rh_entry *e = &rh_want.entries[i]; int nx = 0;
            if (!rh_seq_find(e->kind, e->level, &nx)) { rh_errf(err, en, path, 0, "entry %s has no seq counter", e->id); ok = 0; break; }
            if (e->seq >= nx) { rh_errf(err, en, path, 0, "seq counter for %s %s must be greater than entry seq %d (is %d)", e->level, rh_kind_name(e->kind), e->seq, nx); ok = 0; break; }
            if (rh_retired_find(e->kind, e->level, e->seq)) { rh_errf(err, en, path, 0, "entry %s reuses a retired id", e->id); ok = 0; break; }
        }
        for (int i = 0; i < rh_pnret && ok; i++) {
            int nx = 0;
            if (!rh_seq_find(rh_pret_k[i], rh_pret[i], &nx)) { rh_errf(err, en, path, 0, "retired %s %s %d has no seq counter", rh_pret[i], rh_kind_name(rh_pret_k[i]), rh_pret_n[i]); ok = 0; break; }
            if (rh_pret_n[i] >= nx) { rh_errf(err, en, path, 0, "retired %s %s %d is not below seq counter %d", rh_pret[i], rh_kind_name(rh_pret_k[i]), rh_pret_n[i], nx); ok = 0; break; }
        }
    }
    if (!ok) { rh_want.nentries = start_e; return 0; }
    struct rh_pack *p = &rh_want.packs[pack_index];
    memset(p, 0, sizeof *p); snprintf(p->id, sizeof p->id, "%s", pid); snprintf(p->name, sizeof p->name, "%s", pname); p->version = pver; p->enabled = 1;
    rh_want.npacks++;
    return 1;
}

static int rh_name_cmp(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }
static int rh_reload_locked(void) {
    char dir[1200]; snprintf(dir, sizeof dir, "%s/romhack", g_lua.data_dir);
    mkdir(dir, 0755);
    char dis[RH_MAX_PACKS][RH_PACK_ID]; int ndis = 0;
    for (int i = 0; i < rh_want.npacks; i++) if (!rh_want.packs[i].enabled) { snprintf(dis[ndis], RH_PACK_ID, "%s", rh_want.packs[i].id); ndis++; }
    rh_want.npacks = 0; rh_want.nentries = 0; rh_error[0] = 0;
    DIR *d = opendir(dir);
    if (!d) {
        if (errno == ENOENT) { rh_sync = 1; fprintf(stderr, "mad2-romhack: no pack directory %s (0 packs)\n", dir); return 1; }
        snprintf(rh_error, sizeof rh_error, "cannot open %s", dir); fprintf(stderr, "mad2-romhack: %s\n", rh_error); rh_sync = 1; return 0;
    }
    char names[128][128]; int nn = 0;
    for (struct dirent *e; (e = readdir(d)); ) {
        const char *n = e->d_name; size_t l = strlen(n);
        if (n[0] == '.' || l < 6 || strcasecmp(n + l - 5, ".pack")) continue;
        if (nn < 128) snprintf(names[nn++], sizeof names[0], "%s", n);
    }
    closedir(d);
    qsort(names, (size_t)nn, sizeof names[0], rh_name_cmp);
    int okn = 0, bad = 0;
    for (int i = 0; i < nn; i++) {
        char path[1400], err[256] = ""; snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        if (rh_parse_pack(path, err, sizeof err)) {
            struct rh_pack *p = &rh_want.packs[rh_want.npacks - 1];
            for (int k = 0; k < ndis; k++) if (!strcmp(dis[k], p->id)) p->enabled = 0;
            okn++;
        } else {
            bad++;
            fprintf(stderr, "mad2-romhack: pack %s rejected: %s\n", names[i], err);
            if (!rh_error[0]) snprintf(rh_error, sizeof rh_error, "%s: %s", names[i], err);
        }
    }
    rh_sync = 1; rh_vals_dirty = 1;
    fprintf(stderr, "mad2-romhack: loaded %d pack(s), %d placement(s)%s%s\n", rh_want.npacks, rh_want.nentries,
            bad ? ", rejected: " : "", bad ? rh_error : "");
    return bad == 0;
}
static int rh_reload(void) { pthread_mutex_lock(&rh_mu); int ok = rh_reload_locked(); pthread_mutex_unlock(&rh_mu); return ok; }

/* ---- extra counters, shared prices and monkey gates ----------------------- */
/* Names of the global ValueInfos added by tools/content/build_global.py.  Values are written
 * lazily (one pending write per tick) so a heap search never stalls a frame. */
static const char *const rh_gvar_names[] = {
    "RH_Price_5", "RH_Price_10", "RH_Price_25", "RH_Price_50",
    "RH_Gate_FixThePlane_30", "RH_Gate_FixThePlane_40", "RH_Gate_FixThePlane_60", "RH_Extra_Monkeys_Collected",
    "RH_Extra_Monkeys_Total", "RH_Extra_CoinValue_Collected", "RH_Extra_CoinValue_Total", "RH_Level_Extra_CoinValue",
    "RH_BraveNewWild_Monkeys_Collected", "RH_BraveNewWild_Monkeys_Total", "RH_BraveNewWild_CoinValue_Collected", "RH_BraveNewWild_CoinValue_Total",
    "RH_DamBusters_Monkeys_Collected", "RH_DamBusters_Monkeys_Total", "RH_DamBusters_CoinValue_Collected", "RH_DamBusters_CoinValue_Total",
    "RH_FixThePlane_Monkeys_Collected", "RH_FixThePlane_Monkeys_Total", "RH_FixThePlane_CoinValue_Collected", "RH_FixThePlane_CoinValue_Total",
    "RH_IslandFever_Monkeys_Collected", "RH_IslandFever_Monkeys_Total", "RH_IslandFever_CoinValue_Collected", "RH_IslandFever_CoinValue_Total",
    "RH_JeepChase_Monkeys_Collected", "RH_JeepChase_Monkeys_Total", "RH_JeepChase_CoinValue_Collected", "RH_JeepChase_CoinValue_Total",
    "RH_MortsAdventures_Monkeys_Collected", "RH_MortsAdventures_Monkeys_Total", "RH_MortsAdventures_CoinValue_Collected", "RH_MortsAdventures_CoinValue_Total",
    "RH_PenguinSafari_Monkeys_Collected", "RH_PenguinSafari_Monkeys_Total", "RH_PenguinSafari_CoinValue_Collected", "RH_PenguinSafari_CoinValue_Total",
    "RH_PrepareToLaunch_Monkeys_Collected", "RH_PrepareToLaunch_Monkeys_Total", "RH_PrepareToLaunch_CoinValue_Collected", "RH_PrepareToLaunch_CoinValue_Total",
    "RH_RitesOfPassage_Monkeys_Collected", "RH_RitesOfPassage_Monkeys_Total", "RH_RitesOfPassage_CoinValue_Collected", "RH_RitesOfPassage_CoinValue_Total",
    "RH_VolcanoRave_Monkeys_Collected", "RH_VolcanoRave_Monkeys_Total", "RH_VolcanoRave_CoinValue_Collected", "RH_VolcanoRave_CoinValue_Total",
    "RH_WaterCaves_Monkeys_Collected", "RH_WaterCaves_Monkeys_Total", "RH_WaterCaves_CoinValue_Collected", "RH_WaterCaves_CoinValue_Total",
    "RH_Waterhole_Monkeys_Collected", "RH_Waterhole_Monkeys_Total", "RH_Waterhole_CoinValue_Collected", "RH_Waterhole_CoinValue_Total",
    "RH_WooingGloria_Monkeys_Collected", "RH_WooingGloria_Monkeys_Total", "RH_WooingGloria_CoinValue_Collected", "RH_WooingGloria_CoinValue_Total",
    "RH_Gate_Waterhole_10", "RH_Gate_FixThePlane_20", "RH_Gate_FixThePlane_100"
};
#define RHV_N ((int)(sizeof rh_gvar_names / sizeof rh_gvar_names[0]))
#define RHV_GBASE 12
#define RH_GN 13
static const char *const rh_group_names[RH_GN] = { "BraveNewWild", "DamBusters", "FixThePlane", "IslandFever", "JeepChase", "MortsAdventures", "PenguinSafari", "PrepareToLaunch", "RitesOfPassage", "VolcanoRave", "WaterCaves", "Waterhole", "WooingGloria" };
struct rh_gvar { u32 obj, strp, next_try; int last, want; };
static struct rh_gvar rh_gvars[RHV_N];
static int rh_gvars_ready;
static volatile float rh_price_mult = 1.0f, rh_gate_mult = 1.0f;
static volatile int rh_price_on, rh_price_cap = 9999, rh_gate_on;

#define RH_GATE_N 6
#define RHV_GATE_WATERHOLE_10 (RHV_N - 3)
#define RHV_GATE_FTP_20 (RHV_N - 2)
#define RHV_GATE_FTP_100 (RHV_N - 1)
static const int rh_gate_bases[RH_GATE_N] = { 10, 20, 30, 40, 60, 100 };
static const int rh_gate_vars[RH_GATE_N] = { RHV_GATE_WATERHOLE_10, RHV_GATE_FTP_20, 4, 5, 6, RHV_GATE_FTP_100 };

struct rh_policy_cache {
    int price[4];                       /* effective 5 / 10 / 25 / 50 tiers */
    int gate_eff[RH_GATE_N];            /* effective 10 / 20 / 30 / 40 / 60 / 100 thresholds */
    int gate_remaining[RH_GATE_N];      /* what the level scripts compare against (vanilla count) */
    int extra_m_total, extra_m_collected;
    int extra_coin_total, extra_coin_collected;
    int level_extra_coin;
    int g_monkey_total[RH_GN], g_monkey_collected[RH_GN];
    int g_coin_total[RH_GN], g_coin_collected[RH_GN];
};
static struct rh_policy_cache rh_pcache;
static int rh_pcache_ready;
static u32 rh_pietro_obj, rh_pietro_strp, rh_pietro_next_try;
static int rh_pietro_seen = -1;

static int rh_pietro_read(void) {
    if (rh_pietro_obj && (!t60_ok(rh_pietro_obj, 0x30) || rd32(rh_pietro_obj + 8) != rh_pietro_strp)) {
        rh_pietro_obj = 0; rh_pietro_strp = 0;
    }
    if (!rh_pietro_obj) {
        if (t60_ticks < rh_pietro_next_try) return rh_pietro_seen < 0 ? 0 : rh_pietro_seen;
        u32 sp = 0, o = mad2_cv_find("Monkey_Pietro", 0x7fffffff, &sp);
        if (!o) { rh_pietro_next_try = t60_ticks + 120; return rh_pietro_seen < 0 ? 0 : rh_pietro_seen; }
        rh_pietro_obj = o; rh_pietro_strp = sp; rh_pietro_next_try = 0;
    }
    int v = (int)rd32(rh_pietro_obj + 0x24);
    return v > 0 ? 1 : 0;
}

static int rh_gvar_default(int i) {
    static const int d[7] = { 5, 10, 25, 50, 30, 40, 60 };
    if (i < 7) return d[i];
    if (i == RHV_GATE_WATERHOLE_10) return 10;
    if (i == RHV_GATE_FTP_20) return 20;
    if (i == RHV_GATE_FTP_100) return 100;
    return 0;
}
static int rh_group_of_level(const char *lv) {
    if (!lv) return -1;
    if (!strcmp(lv, "BraveNewWild")) return 0;
    if (!strcmp(lv, "Dam_Busters")) return 1;
    if (!strcmp(lv, "FixThePlane")) return 2;
    if (!strcmp(lv, "IslandFever") || !strcmp(lv, "DivingLocation_IslandFever")) return 3;
    if (!strcmp(lv, "ConvoyChase")) return 4;
    if (!strcmp(lv, "Morts_Adventure")) return 5;
    if (!strcmp(lv, "penguins") || !strcmp(lv, "penguins2")) return 6;
    if (!strcmp(lv, "Prepare2Launch") || !strcmp(lv, "Prepare2Launch_Plane") || !strcmp(lv, "DivingLocation_PrepareToLaunch")) return 7;
    if (!strcmp(lv, "RitesOfPassage") || !strcmp(lv, "DivingLocation_RitesOfPassage")) return 8;
    if (!strcmp(lv, "VolcanoRave")) return 9;
    if (!strcmp(lv, "Watercaves")) return 10;
    if (!strcmp(lv, "Waterhole") || !strcmp(lv, "DrMelman") || !strcmp(lv, "MartyRace") || !strcmp(lv, "DivingLocation_Waterhole")) return 11;
    if (!strcmp(lv, "Wooing_Gloria")) return 12;
    return -1;
}

/* Recompute the effective policy and the values of the global ValueInfos. All reads and
 * writes of the shared state happen under rh_mu; the game thread then writes the changed
 * globals to guest memory over following ticks (rh_gvar_write).
 *
 * Gate prerequisites: every vanilla monkey (100 in MonkeyIDs + Pietro = 101) and every
 * extra monkey authored outside FixThePlane and Dam_Busters is obtainable before the
 * Waterhole repair gate and every FixThePlane monkey gate. Extras authored in those two
 * levels are deliberately excluded from the pre-check cap: they may sit behind the very
 * gate being evaluated (and Dam_Busters sits behind the 60-monkey FixThePlane gate).
 * Unmapped minigame/golf extras are also excluded from the cap for safety.
 */
static void rh_policy_recompute(int pietro) {
    int want[RHV_N];
    memset(want, 0, sizeof want);
    int extra_tot = 0, extra_col = 0, coin_tot = 0, coin_col = 0, level_col = 0;
    int gmt[RH_GN], gmc[RH_GN], gct[RH_GN], gcc[RH_GN];
    memset(gmt, 0, sizeof gmt); memset(gmc, 0, sizeof gmc); memset(gct, 0, sizeof gct); memset(gcc, 0, sizeof gcc);
    int pcache_price[4], pcache_gate[RH_GATE_N], pcache_rem[RH_GATE_N];
    char lvl[RH_LEVEL_LEN];
    if (pietro > 0) pietro = 1; else pietro = 0;
    pthread_mutex_lock(&rh_mu);
    snprintf(lvl, sizeof lvl, "%s", rh_level);
    if (rh_want_enabled) {
        for (int i = 0; i < rh_want.nentries; i++) {
            struct rh_entry *e = &rh_want.entries[i];
            if (!rh_want.packs[e->pack].enabled) continue;
            int val = e->value > 0 ? e->value : 1, col = rh_is_collected_locked(e->id);
            int g = rh_group_of_level(e->level);
            if (e->kind == 0) {
                extra_tot++; if (col) extra_col++;
                if (g >= 0) { gmt[g]++; if (col) gmc[g]++; }
            } else {
                coin_tot += val; if (col) coin_col += val;
                if (g >= 0) { gct[g] += val; if (col) gcc[g] += val; }
                if (col && lvl[0] && !strcmp(e->level, lvl)) level_col += val;
            }
        }
    }
    int p_on = rh_price_on, p_cap = rh_price_cap, g_on = rh_gate_on;
    float p_mult = rh_price_mult, g_mult = rh_gate_mult;
    static const int bases[4] = { 5, 10, 25, 50 };
    double ratio = (1600.0 + (double)coin_tot) / 1600.0 * (double)p_mult;
    if (!(ratio > 1.0)) ratio = 1.0;
    if (p_cap < 1) p_cap = 1;
    for (int k = 0; k < 4; k++) {
        long v = bases[k];
        if (p_on) {
            double raw = ceil((double)bases[k] * ratio);
            if (raw < bases[k]) raw = bases[k];
            if (raw > p_cap) raw = p_cap;
            if (raw < bases[k]) raw = bases[k];
            v = (long)raw;
        }
        want[k] = pcache_price[k] = (int)v;
    }
    int total_monkeys = 101 + extra_tot;
    int pre_extra = 0;
    for (int g = 0; g < RH_GN; g++) if (g != 1 && g != 2) pre_extra += gmt[g];
    int pre_obtainable = 101 + pre_extra;
    for (int k = 0; k < RH_GATE_N; k++) {
        int base = rh_gate_bases[k], v = base;
        if (g_on) {
            double raw = ceil((double)base * (double)total_monkeys * (double)g_mult / 101.0);
            if (raw < base) raw = base;
            if (raw > pre_obtainable) raw = pre_obtainable;
            if (raw < base) raw = base;
            v = (int)raw;
        }
        pcache_gate[k] = v;
        /* Script checks compare the vanilla MonkeyIDs list count (max 100; Pietro is
         * tracked separately). When scaling is on the effective requirement includes
         * Pietro and collected extras; when off the vanilla requirement excludes Pietro
         * but collected extras still count toward the unchanged base threshold. */
        int rem = v - extra_col - (g_on ? pietro : 0);
        if (rem < 0) rem = 0;
        pcache_rem[k] = rem;
        want[rh_gate_vars[k]] = rem;
    }
    want[7] = extra_col; want[8] = extra_tot; want[9] = coin_col; want[10] = coin_tot; want[11] = level_col;
    for (int g = 0; g < RH_GN; g++) {
        int at = RHV_GBASE + g * 4;
        want[at] = gmc[g]; want[at + 1] = gmt[g]; want[at + 2] = gcc[g]; want[at + 3] = gct[g];
    }
    rh_pcache_ready = 1;
    for (int k = 0; k < 4; k++) rh_pcache.price[k] = pcache_price[k];
    for (int k = 0; k < RH_GATE_N; k++) { rh_pcache.gate_eff[k] = pcache_gate[k]; rh_pcache.gate_remaining[k] = pcache_rem[k]; }
    rh_pcache.extra_m_total = extra_tot; rh_pcache.extra_m_collected = extra_col;
    rh_pcache.extra_coin_total = coin_tot; rh_pcache.extra_coin_collected = coin_col;
    rh_pcache.level_extra_coin = level_col;
    memcpy(rh_pcache.g_monkey_total, gmt, sizeof gmt);
    memcpy(rh_pcache.g_monkey_collected, gmc, sizeof gmc);
    memcpy(rh_pcache.g_coin_total, gct, sizeof gct);
    memcpy(rh_pcache.g_coin_collected, gcc, sizeof gcc);
    for (int i = 0; i < RHV_N; i++) rh_gvars[i].want = want[i];
    pthread_mutex_unlock(&rh_mu);
}
static int rh_gvar_write(int i, int backoff) {
    struct rh_gvar *g = &rh_gvars[i];
    if (g->want == g->last) return 1;
    if (g->next_try && t60_ticks < g->next_try) return 0;
    u32 val = (u32)g->want;
    if (!g->obj || g->obj + 0x30 >= g_heap_top || rd32(g->obj + 8) != g->strp) {
        g->obj = 0; g->strp = 0;
        u32 sp = 0, o = mad2_cv_find(rh_gvar_names[i], 0x7fffffff, &sp);
        if (!o) { if (backoff) g->next_try = t60_ticks + 120; return 0; }
        g->obj = o; g->strp = sp;
    }
    if (rd32(g->obj + 0x24) != val) wr32(g->obj + 0x24, val);
    g->last = (int)val; g->next_try = 0;
    return 1;
}
static void rh_gvar_init_defaults(void) {
    if (rh_gvars_ready) return;
    for (int i = 0; i < RHV_N; i++) { rh_gvars[i].last = rh_gvar_default(i); rh_gvars[i].want = rh_gvar_default(i); }
    memset(&rh_pcache, 0, sizeof rh_pcache);
    for (int k = 0; k < 4; k++) rh_pcache.price[k] = rh_gvar_default(k);
    for (int k = 0; k < RH_GATE_N; k++) { rh_pcache.gate_eff[k] = rh_gvar_default(rh_gate_vars[k]); rh_pcache.gate_remaining[k] = rh_gvar_default(rh_gate_vars[k]); }
    rh_gvars_ready = 1;
}
/* A new level has its own copy of every global ValueInfo, and its scripts may read
 * them during PreScript/StartUp before the first engine ticks. Recompute and write
 * every changed value synchronously here; any value whose object is not in the heap
 * yet is left pending for the regular per-tick writer. */
static void rh_apply_values_now(void) {
    rh_gvar_init_defaults();
    rh_reapply_values = 0;
    for (int i = 0; i < RHV_N; i++) {
        int def = rh_gvar_default(i);
        rh_gvars[i].obj = 0; rh_gvars[i].strp = 0; rh_gvars[i].next_try = 0;
        if (rh_gvars[i].want != def) rh_gvars[i].last = def;      /* rewrite on the new level's copy */
    }
    rh_pietro_obj = 0; rh_pietro_strp = 0; rh_pietro_next_try = 0;
    int pv = rh_pietro_read();
    rh_pietro_seen = pv;
    rh_vals_dirty = 0;
    rh_policy_recompute(pv);
    for (int i = 0; i < RHV_N; i++)
        if (rh_gvars[i].want != rh_gvars[i].last) rh_gvar_write(i, 0);
}
static void rh_policy_service(void) {
    rh_gvar_init_defaults();
    if (rh_reapply_values) rh_apply_values_now();
    int pv = rh_pietro_read();
    if (pv != rh_pietro_seen) { rh_pietro_seen = pv; rh_vals_dirty = 1; }
    if (rh_vals_dirty) { rh_vals_dirty = 0; rh_policy_recompute(rh_pietro_seen); }
    for (int i = 0; i < RHV_N; i++) {
        if (rh_gvars[i].want != rh_gvars[i].last) {
            if (rh_gvar_write(i, 1)) break;      /* one heap search / write per tick at most */
        }
    }
}

/* ---- level start / spawning ---------------------------------------------- */
static void mad2_rh_note_level(const char *name) {
    const char *c = rh_level_canon(name);
    pthread_mutex_lock(&rh_mu);
    if (c) snprintf(rh_level, sizeof rh_level, "%s", c); else rh_level[0] = 0;
    rh_player_ok = 0; rh_player_a = 0;
    pthread_mutex_unlock(&rh_mu);
    if (!c) rh_say("level '%s' is not a known level name", name ? name : "");
    rh_facing = 0;
    rh_start_tick = t60_ticks;
    rh_forget_live = 1; rh_pending_spawn = 0; rh_wait_try = 0; rh_spawn_next = 0;
    rh_vals_dirty = 1; rh_reapply_values = 1;
    rh_apply_values_now();      /* scripts may read these in PreScript/StartUp this load */
}
static int mad2_rh_is_extra_actor(u32 a) {
    if (!a) return 0;
    int found = 0;
    pthread_mutex_lock(&rh_mu);
    for (int i = 0; i < rh_nlive; i++) if (rh_live[i].a == a) { found = 1; break; }
    pthread_mutex_unlock(&rh_mu);
    return found;
}
static int rh_is_live_actor(u32 a) {
    int found = 0;
    pthread_mutex_lock(&rh_mu);
    for (int i = 0; i < rh_nlive; i++) if (rh_live[i].a == a) { found = 1; break; }
    pthread_mutex_unlock(&rh_mu);
    return found;
}
static u32 rh_tmpl_coin, rh_tmpl_monkey;
static u32 rh_global_monkey, rh_global_monkey_found;
static void rh_look_global_monkey(u32 a) {
    if (rh_global_monkey_found || !t60_ok(a, 0x170) || !ch_isactor(a)) return;
    u32 sc = rd32(a + CH_SCRIPT);
    if (!sc) return;
    if (!strcasecmp(ch_base(ch_name(sc)), "MonkeyPickup.ai")) rh_global_monkey_found = a;
}
/* The global file's actor instances are dropped from the level placement lists on every
 * level load (state 4), so remember the global MonkeyPickup template from startup, like
 * native_figures.h does for the global bodies. */
static void rh_cache_global_monkey(void) {
    if (rh_global_monkey && t60_ok(rh_global_monkey, 0x170) && ch_isactor(rh_global_monkey)) {
        u32 sc = rd32(rh_global_monkey + CH_SCRIPT);
        if (sc && !strcasecmp(ch_base(ch_name(sc)), "MonkeyPickup.ai")) return;
        rh_global_monkey = 0;
    }
    rh_global_monkey_found = 0;
    ch_walk(rh_look_global_monkey);
    if (rh_global_monkey_found) {
        rh_global_monkey = rh_global_monkey_found;
        fprintf(stderr, "mad2-romhack: cached global MonkeyPickup template actor %08x state %d\n",
                rh_global_monkey, ch_state(rh_global_monkey));
    }
}
static void rh_gather_tmpl(u32 a) {
    if (rh_tmpl_coin && rh_tmpl_monkey) return;
    if (!t60_ok(a, 0x170) || !ch_isactor(a)) return;
    u32 id = rd32(a + 0xe4);
    if (id >= RH_ID_BASE || id == 1000u) return;
    if (rh_is_live_actor(a)) return;
    const char *scr = ch_base(ch_name(ch_rd(a + CH_SCRIPT)));
    int st = ch_state(a);
    if (!strcasecmp(scr, "Generic_Coin.ai")) { if (st < 3 && !rh_tmpl_coin) rh_tmpl_coin = a; }
    else if (!strcasecmp(scr, "MonkeyPickup.ai") && ob_vn(a, "monkey collected?") <= 0) { if (st < 2 && !rh_tmpl_monkey) rh_tmpl_monkey = a; }
}
static void rh_matrix(float *m, const float *base, const struct rh_entry *e) {
    memcpy(m, base, 64);
    if (e->yaw != 0.f) {
        float a = e->yaw * 0.017453292519943295f, c = cosf(a), s = sinf(a);
        for (int k = 0; k < 3; k++) { float x = m[4 * k], z = m[4 * k + 2]; m[4 * k] = x * c + z * s; m[4 * k + 2] = -x * s + z * c; }
    }
    m[12] = e->x; m[13] = e->y; m[14] = e->z;
}
static void rh_remove_made(void) {
    for (int i = 0; i < rh_nmade; i++) {
        u32 a = rh_made[i];
        if (a && t60_ok(a, 0x170) && ch_isactor(a) && ch_state(a) < 3) ch_remove(a);
    }
    rh_nmade = 0;
}
static void rh_spawn_level(XCtx *c) {
    (void)c;
    char lvl[RH_LEVEL_LEN];
    pthread_mutex_lock(&rh_mu);
    snprintf(lvl, sizeof lvl, "%s", rh_level);
    if (!rh_use_enabled || !lvl[0]) { pthread_mutex_unlock(&rh_mu); rh_pending_spawn = 0; return; }
    rh_npend = 0;
    for (int i = 0; i < rh_use.nentries && rh_npend < RH_MAX_LEVEL_ENTRIES; i++) {
        struct rh_entry *e = &rh_use.entries[i];
        if (strcmp(e->level, lvl) || !rh_use.packs[e->pack].enabled) continue;
        if (rh_is_collected_locked(e->id)) continue;
        int live = 0; for (int k = 0; k < rh_nlive; k++) if (!strcmp(rh_live[k].id, e->id)) { live = 1; break; }
        if (live) continue;
        int dup = 0; for (int k = 0; k < rh_npend; k++) if (!strcmp(rh_pend[k].id, e->id)) { dup = 1; break; }
        if (dup) continue;
        rh_pend[rh_npend++] = *e;
    }
    int nlive = rh_nlive;
    pthread_mutex_unlock(&rh_mu);
    if (!rh_npend) { rh_pending_spawn = 0; return; }
    if (nlive + rh_npend > RH_MAX_LIVE) { rh_say("live actor cap (%d) reached; no placements spawned in %s", RH_MAX_LIVE, lvl); rh_pending_spawn = 0; return; }
    if (!rh_clone_init) {
        rh_f_clone = mad2_oob_export("ScriptInfoLib.dll", "?AddClone@AbstractPlacement@TFBScriptInfo@Gap@@QAEPAV123@ABVigVec3f@Math@3@PAVValueRHSVariant@23@@Z");
        if (!rh_var) rh_var = guest_try_alloc(32);
        if (!rh_f_clone || !rh_var) { rh_f_clone = 0; rh_say("AddClone is not available; no placements spawned in %s", lvl); rh_pending_spawn = 0; return; }
        rh_clone_init = 1;
    }
    if (!rh_facing) rh_facing = tp_facing();
    if (!rh_facing) { rh_say("no Spawn step in level %s for AddClone facing; no placements spawned", lvl); rh_pending_spawn = 0; return; }
    int need_m = 0, need_c = 0;
    for (int i = 0; i < rh_npend; i++) { if (rh_pend[i].kind) need_c = 1; else need_m = 1; }
    rh_tmpl_coin = rh_tmpl_monkey = 0;
    ch_walk(rh_gather_tmpl);
    if (need_m && !rh_tmpl_monkey) {
        rh_cache_global_monkey();
        if (rh_global_monkey) rh_tmpl_monkey = rh_global_monkey;
    }
    if ((need_c && !rh_tmpl_coin) || (need_m && !rh_tmpl_monkey)) {
        const char *what = (need_c && !rh_tmpl_coin) ? (!need_m || rh_tmpl_monkey ? "coin" : "coin/monkey") : "monkey";
        if (++rh_wait_try >= 60) { rh_say("level %s has no %s template; no placements spawned", lvl, what); rh_pending_spawn = 0; rh_wait_try = 0; }
        return;
    }
    rh_wait_try = 0;
    rh_nmade = 0; int ok = 1;
    for (int i = 0; i < rh_npend; i++) {
        struct rh_entry *e = &rh_pend[i];
        u32 tmpl = e->kind ? rh_tmpl_coin : rh_tmpl_monkey;
        float pos[3] = { e->x, e->y, e->z };
        memset(xrc_mem + rh_var, 0, 32); memcpy(xrc_mem + rh_var, pos, 12);
        u32 id = RH_ID_BASE + (e->kind ? (u32)(e->value > 0 ? e->value : 1) : (u32)(e->seq % 101));
        u32 tmpl_id = rd32(tmpl + 0xe4);
        wr32(tmpl + 0xe4, id);
        u32 recv = tmpl;
        if (tmpl == rh_global_monkey) { u32 pl = ch_player(); if (pl) recv = pl; }
        u32 was = rd32(TP_RECEIVER); wr32(TP_RECEIVER, recv);
        u32 a = CH_CALL(rh_f_clone, tmpl, rh_var, rh_facing);
        wr32(TP_RECEIVER, was);
        wr32(tmpl + 0xe4, tmpl_id);
        if (!a || !t60_ok(a, 0x170) || !ch_isactor(a)) {
            rh_say("AddClone failed for %s in %s; spawn aborted cleanly", e->id, lvl);
            ok = 0; break;
        }
        float m[16]; rh_matrix(m, (const float *)(xrc_mem + tmpl + CH_ORIGIN), e);
        memcpy(xrc_mem + a + CH_ORIGIN, m, 64);
        memcpy(xrc_mem + a + CH_WORLD, m, 64);
        wr32(a + 0xe4, id);
        wr32(a + 0x12c, 0);   /* deactivation buffer 0: always awake (the engine deletes clones that fall asleep) */
        rh_made[rh_nmade++] = a;
    }
    if (!ok) { rh_remove_made(); rh_pending_spawn = 0; return; }
    pthread_mutex_lock(&rh_mu);
    for (int i = 0; i < rh_nmade && rh_nlive < RH_MAX_LIVE; i++) {
        struct rh_live *lv = &rh_live[rh_nlive++];
        lv->a = rh_made[i]; lv->kind = rh_pend[i].kind;
        snprintf(lv->id, RH_ID_LEN, "%s", rh_pend[i].id);
    }
    pthread_mutex_unlock(&rh_mu);
    for (int i = 0; i < rh_npend; i++) {
        struct rh_entry *e = &rh_pend[i];
        u32 a = rh_made[i];
        fprintf(stderr, "mad2-romhack: spawned %s %s at %.2f %.2f %.2f yaw %.1f in %s (actor %08x id %u vt %08x tmpl %08x tid %u state %d range %.0f/%.0f tick %u+%d)\n", rh_kind_name(e->kind), e->id, e->x, e->y, e->z, e->yaw, lvl, a, rd32(a + 0xe4), rd32(a), e->kind ? rh_tmpl_coin : rh_tmpl_monkey, rd32((e->kind ? rh_tmpl_coin : rh_tmpl_monkey) + 0xe4), t60_ok(a, 0x170) ? ch_state(a) : -1, GF(a + 0x128), GF(a + 0x12c), rh_start_tick, (int)(t60_ticks - rh_start_tick));
    }
    rh_nmade = 0;
    rh_pending_spawn = 0;
}
static void rh_clear_live_game(int remove_actors) {
    pthread_mutex_lock(&rh_mu);
    int n = rh_nlive;
    memcpy(rh_snap, rh_live, (size_t)n * sizeof *rh_snap);
    rh_nlive = 0;
    pthread_mutex_unlock(&rh_mu);
    if (remove_actors) for (int i = 0; i < n; i++) {
        u32 a = rh_snap[i].a;
        if (a && t60_ok(a, 0x170) && ch_isactor(a) && ch_state(a) < 3) ch_remove(a);
    }
}
static void rh_mark_collected(const char *id) {
    int added = 0;
    pthread_mutex_lock(&rh_mu);
    added = rh_add_collected_locked(id);
    if (added) { rh_dirty = 1; rh_vals_dirty = 1; }
    pthread_mutex_unlock(&rh_mu);
    if (added) {
        fprintf(stderr, "mad2-romhack: collected %s\n", id);
        mad2_lua_event_push("romhack_collected", id);
    }
}
static void rh_live_scan(void) {
    pthread_mutex_lock(&rh_mu);
    rh_nsnap = rh_nlive;
    memcpy(rh_snap, rh_live, (size_t)rh_nsnap * sizeof *rh_snap);
    pthread_mutex_unlock(&rh_mu);
    if (!rh_nsnap) return;
    rh_ngot = 0;
    unsigned char state[RH_MAX_LIVE];      /* 0 keep, 1 collected, 2 gone */
    memset(state, 0, (size_t)rh_nsnap);
    for (int i = 0; i < rh_nsnap; i++) {
        u32 a = rh_snap[i].a; int got = 0, gone = 0;
        int ok = a && t60_ok(a, 0x170), isact = ok ? ch_isactor(a) : 0;
        int st = isact ? ch_state(a) : -1;
        if (!isact) gone = 1;
        else {
            if (rh_snap[i].kind == 1) got = rd32(a + 0xe4) == 1000u;
            else got = ob_vn(a, "monkey collected?") > 0;
            if (!got && st == 3) gone = 1;
        }
        if (got) { state[i] = 1; snprintf(rh_got_ids[rh_ngot++], RH_ID_LEN, "%s", rh_snap[i].id); }
        else if (gone) { state[i] = 2; fprintf(stderr, "mad2-romhack: live actor %s gone at tick %u+%d (actor %08x ok=%d isactor=%d state=%d)\n", rh_snap[i].id, rh_start_tick, (int)(t60_ticks - rh_start_tick), a, ok, isact, st); }
    }
    if (!rh_ngot) {
        int any = 0; for (int i = 0; i < rh_nsnap; i++) if (state[i]) { any = 1; break; }
        if (!any) return;
    }
    pthread_mutex_lock(&rh_mu);
    int keep = 0;
    for (int i = 0; i < rh_nlive; i++) {
        /* match the live entry against the snapshot (same thread, so pointers/ids still line up) */
        int drop = 0;
        for (int k = 0; k < rh_nsnap; k++) if (rh_snap[k].a == rh_live[i].a && !strcmp(rh_snap[k].id, rh_live[i].id)) { if (state[k]) drop = 1; break; }
        if (!drop) { if (keep != i) rh_live[keep] = rh_live[i]; keep++; }
    }
    rh_nlive = keep;
    pthread_mutex_unlock(&rh_mu);
    for (int i = 0; i < rh_ngot; i++) rh_mark_collected(rh_got_ids[i]);
    rh_ngot = 0;
}
static void mad2_rh_after_place(XCtx *c) {
    if (rh_forget_live) {
        rh_clear_live_game(0);
        rh_forget_live = 0; rh_pending_spawn = 1;
    }
    if (!rh_use_enabled || !rh_pending_spawn) return;
    if (!(mad2_in_play() && ch_player())) return;
    if (t60_ticks - rh_start_tick < 120) return;   /* let the level's placements settle before cloning templates */
    if (t60_ticks < rh_spawn_next) return;
    rh_spawn_next = t60_ticks + 60;
    ch_init(); if (!mad2_ch.ready || !mad2_place_mgr) return;
    ch_sp = (c->esp - 0x800) & ~15u;
    rh_spawn_level(c);
}
static void mad2_rh_service(XCtx *c) {
    static unsigned last_tick;
    if (last_tick == t60_ticks) return; last_tick = t60_ticks;
    if (rh_sync) {
        pthread_mutex_lock(&rh_mu);
        rh_use = rh_want; rh_use_enabled = rh_want_enabled;
        rh_sync = 0;
        pthread_mutex_unlock(&rh_mu);
        rh_respawn = 1;
    }
    if (!mad2_place_mgr) {
        pthread_mutex_lock(&rh_mu); rh_player_ok = 0; pthread_mutex_unlock(&rh_mu);
        return;
    }
    ch_init(); if (!mad2_ch.ready) return;
    ch_sp = (c->esp - 0x800) & ~15u;
    rh_policy_service();
    rh_cache_global_monkey();
    if (rh_respawn) {
        rh_respawn = 0;
        rh_clear_live_game(1);
        rh_pending_spawn = 1;
    }
    /* one player position for the authoring capture API */
    {
        char lvl[RH_LEVEL_LEN]; int ok = 0;
        pthread_mutex_lock(&rh_mu); snprintf(lvl, sizeof lvl, "%s", rh_level); pthread_mutex_unlock(&rh_mu);
        if (mad2_in_play() && lvl[0] && strcasecmp(lvl, "title") && strcasecmp(lvl, "DutyFree") &&
            strcasecmp(lvl, "map") && strcasecmp(lvl, "Credits") && strcasecmp(lvl, "MultiplayerTourneyFinish")) {
            u32 p = ch_player();
            if (p && t60_ok(p, 0x170) && ch_state(p) < 2) {
                float x = GF(p + CH_WORLD + 0x30), y = GF(p + CH_WORLD + 0x34), z = GF(p + CH_WORLD + 0x38);
                if (isfinite(x) && isfinite(y) && isfinite(z)) {
                    pthread_mutex_lock(&rh_mu); rh_player_a = p; rh_player_pos[0] = x; rh_player_pos[1] = y; rh_player_pos[2] = z; rh_player_ok = 1; pthread_mutex_unlock(&rh_mu);
                    ok = 1;
                }
            }
        }
        if (!ok) { pthread_mutex_lock(&rh_mu); rh_player_ok = 0; pthread_mutex_unlock(&rh_mu); }
    }
    rh_live_scan();
}

/* ---- Lua API ------------------------------------------------------------- */
static int lua_rh_reload(lua_State *L) {
    int ok = rh_reload();
    if (ok) { lua_pushboolean(L, 1); lua_pushinteger(L, rh_want.npacks); return 2; }
    lua_pushboolean(L, 0); lua_pushstring(L, rh_error); return 2;
}
static int lua_rh_last_error(lua_State *L) {
    pthread_mutex_lock(&rh_mu);
    lua_pushstring(L, rh_error[0] ? rh_error : (rh_io_error[0] ? rh_io_error : ""));
    pthread_mutex_unlock(&rh_mu);
    return 1;
}
static int lua_rh_enabled(lua_State *L) {
    if (lua_isnoneornil(L, 1)) {
        pthread_mutex_lock(&rh_mu); int v = rh_want_enabled; pthread_mutex_unlock(&rh_mu);
        lua_pushboolean(L, v); return 1;
    }
    int v = lua_toboolean(L, 1) ? 1 : 0, was;
    pthread_mutex_lock(&rh_mu); was = rh_want_enabled; rh_want_enabled = v; pthread_mutex_unlock(&rh_mu);
    if (was != v) { rh_sync = 1; rh_vals_dirty = 1; }
    lua_pushboolean(L, v); return 1;
}
static int lua_rh_set_pack(lua_State *L) {
    const char *id = luaL_checkstring(L, 1); int on = lua_toboolean(L, 2) ? 1 : 0;
    int found = 0, changed = 0;
    pthread_mutex_lock(&rh_mu);
    for (int i = 0; i < rh_want.npacks; i++) if (!strcmp(rh_want.packs[i].id, id)) {
        found = 1;
        if (rh_want.packs[i].enabled != on) { rh_want.packs[i].enabled = on; changed = 1; }
    }
    pthread_mutex_unlock(&rh_mu);
    if (changed) { rh_sync = 1; rh_vals_dirty = 1; }
    lua_pushboolean(L, found); lua_pushboolean(L, changed); return 2;
}
static int lua_rh_packs(lua_State *L) {
    pthread_mutex_lock(&rh_mu);
    lua_newtable(L);
    for (int i = 0; i < rh_want.npacks; i++) {
        int n = 0; for (int k = 0; k < rh_want.nentries; k++) if (rh_want.entries[k].pack == i) n++;
        lua_newtable(L);
        lua_pushstring(L, rh_want.packs[i].id); lua_setfield(L, -2, "id");
        lua_pushstring(L, rh_want.packs[i].name); lua_setfield(L, -2, "name");
        lua_pushinteger(L, rh_want.packs[i].version); lua_setfield(L, -2, "version");
        lua_pushboolean(L, rh_want.packs[i].enabled); lua_setfield(L, -2, "enabled");
        lua_pushinteger(L, n); lua_setfield(L, -2, "entries");
        lua_rawseti(L, -2, i + 1);
    }
    pthread_mutex_unlock(&rh_mu);
    return 1;
}
static int lua_rh_placements(lua_State *L) {
    const char *filter = lua_isnoneornil(L, 1) ? NULL : luaL_checkstring(L, 1);
    const char *cf = filter ? rh_level_canon(filter) : NULL;
    if (filter && !cf) cf = filter;
    pthread_mutex_lock(&rh_mu);
    lua_newtable(L); int n = 0;
    for (int i = 0; i < rh_want.nentries; i++) {
        struct rh_entry *e = &rh_want.entries[i];
        if (cf && strcmp(e->level, cf)) continue;
        lua_newtable(L);
        lua_pushstring(L, e->id); lua_setfield(L, -2, "id");
        lua_pushstring(L, rh_want.packs[e->pack].id); lua_setfield(L, -2, "pack");
        lua_pushstring(L, e->level); lua_setfield(L, -2, "level");
        lua_pushstring(L, rh_kind_name(e->kind)); lua_setfield(L, -2, "kind");
        lua_pushinteger(L, e->seq); lua_setfield(L, -2, "seq");
        lua_pushnumber(L, e->x); lua_setfield(L, -2, "x");
        lua_pushnumber(L, e->y); lua_setfield(L, -2, "y");
        lua_pushnumber(L, e->z); lua_setfield(L, -2, "z");
        lua_pushnumber(L, e->yaw); lua_setfield(L, -2, "yaw");
        lua_pushinteger(L, e->value); lua_setfield(L, -2, "value");
        lua_pushboolean(L, rh_is_collected_locked(e->id)); lua_setfield(L, -2, "collected");
        lua_pushboolean(L, rh_want.packs[e->pack].enabled); lua_setfield(L, -2, "enabled");
        lua_rawseti(L, -2, ++n);
    }
    pthread_mutex_unlock(&rh_mu);
    return 1;
}
static int lua_rh_collected(lua_State *L) {
    pthread_mutex_lock(&rh_mu);
    lua_newtable(L);
    for (int i = 0; i < rh_ncollected; i++) { lua_pushstring(L, rh_collected[i]); lua_rawseti(L, -2, i + 1); }
    pthread_mutex_unlock(&rh_mu);
    return 1;
}
static int lua_rh_is_collected(lua_State *L) {
    const char *id = luaL_checkstring(L, 1);
    pthread_mutex_lock(&rh_mu); int c = rh_is_collected_locked(id); pthread_mutex_unlock(&rh_mu);
    lua_pushboolean(L, c); return 1;
}
static int lua_rh_counts(lua_State *L) {
    const char *filter = lua_isnoneornil(L, 1) ? NULL : luaL_checkstring(L, 1);
    const char *cf = filter ? rh_level_canon(filter) : NULL;
    if (filter && !cf) cf = filter;
    int mt = 0, mc = 0, ct = 0, cc = 0, cv = 0, tv = 0;
    pthread_mutex_lock(&rh_mu);
    for (int i = 0; i < rh_want.nentries; i++) {
        struct rh_entry *e = &rh_want.entries[i];
        if (!rh_want.packs[e->pack].enabled) continue;
        if (cf && strcmp(e->level, cf)) continue;
        int col = rh_is_collected_locked(e->id);
        if (e->kind == 0) { mt++; if (col) mc++; }
        else { ct++; tv += e->value > 0 ? e->value : 1; if (col) { cc++; cv += e->value > 0 ? e->value : 1; } }
    }
    pthread_mutex_unlock(&rh_mu);
    lua_newtable(L);
    lua_pushinteger(L, mt); lua_setfield(L, -2, "monkeys_total");
    lua_pushinteger(L, mc); lua_setfield(L, -2, "monkeys_collected");
    lua_pushinteger(L, ct); lua_setfield(L, -2, "coins_total");
    lua_pushinteger(L, cc); lua_setfield(L, -2, "coins_collected");
    lua_pushinteger(L, tv); lua_setfield(L, -2, "coins_value_total");
    lua_pushinteger(L, cv); lua_setfield(L, -2, "coins_value_collected");
    return 1;
}
static int lua_rh_collect(lua_State *L) {
    const char *id = luaL_checkstring(L, 1);
    int have = 0, added = 0;
    pthread_mutex_lock(&rh_mu);
    for (int i = 0; i < rh_want.nentries; i++) if (!strcmp(rh_want.entries[i].id, id)) {
        int pk = rh_want.entries[i].pack;
        if (rh_want.packs[pk].enabled) { have = 1; }
        break;
    }
    if (have) { added = rh_add_collected_locked(id); if (added) { rh_dirty = 1; rh_vals_dirty = 1; } }
    pthread_mutex_unlock(&rh_mu);
    if (added) { fprintf(stderr, "mad2-romhack: collected %s (host)\n", id); mad2_lua_event_push("romhack_collected", id); }
    lua_pushboolean(L, have); return 1;
}
static int lua_rh_player(lua_State *L) {
    char lvl[RH_LEVEL_LEN]; float p[3]; int ok;
    pthread_mutex_lock(&rh_mu);
    snprintf(lvl, sizeof lvl, "%s", rh_level); memcpy(p, rh_player_pos, sizeof p); ok = rh_player_ok && lvl[0];
    pthread_mutex_unlock(&rh_mu);
    if (!ok || !isfinite(p[0]) || !isfinite(p[1]) || !isfinite(p[2])) { lua_pushnil(L); return 1; }
    lua_pushstring(L, lvl); lua_pushnumber(L, p[0]); lua_pushnumber(L, p[1]); lua_pushnumber(L, p[2]); return 4;
}
static int lua_rh_level(lua_State *L) {
    char lvl[RH_LEVEL_LEN];
    pthread_mutex_lock(&rh_mu); snprintf(lvl, sizeof lvl, "%s", rh_level); pthread_mutex_unlock(&rh_mu);
    lua_pushstring(L, lvl); return 1;
}
static int lua_rh_state(lua_State *L) {
    pthread_mutex_lock(&rh_mu);
    lua_newtable(L);
    lua_pushboolean(L, rh_want_enabled); lua_setfield(L, -2, "enabled");
    lua_pushstring(L, rh_level); lua_setfield(L, -2, "level");
    lua_pushinteger(L, rh_active_slot); lua_setfield(L, -2, "save_slot");
    lua_pushboolean(L, rh_dirty); lua_setfield(L, -2, "dirty");
    lua_pushinteger(L, rh_ncollected); lua_setfield(L, -2, "collected");
    lua_pushinteger(L, rh_nlive); lua_setfield(L, -2, "live");
    lua_pushinteger(L, rh_want.npacks); lua_setfield(L, -2, "packs");
    lua_pushinteger(L, rh_want.nentries); lua_setfield(L, -2, "placements");
    lua_pushstring(L, rh_error[0] ? rh_error : rh_io_error); lua_setfield(L, -2, "last_error");
    pthread_mutex_unlock(&rh_mu);
    return 1;
}
static int lua_rh_set_price_policy(lua_State *L) {
    int on = lua_toboolean(L, 1) ? 1 : 0;
    double mult = lua_isnoneornil(L, 2) ? 1.0 : luaL_checknumber(L, 2);
    int cap = lua_isnoneornil(L, 3) ? 9999 : (int)luaL_checkinteger(L, 3);
    if (!(mult > 0.0) || !isfinite(mult)) mult = 1.0;
    if (cap < 1) cap = 1;
    if (cap > 1000000) cap = 1000000;
    rh_price_on = on; rh_price_mult = (float)mult; rh_price_cap = cap; rh_vals_dirty = 1;
    lua_pushboolean(L, 1); return 1;
}
static int lua_rh_set_gate_policy(lua_State *L) {
    int on = lua_toboolean(L, 1) ? 1 : 0;
    double mult = lua_isnoneornil(L, 2) ? 1.0 : luaL_checknumber(L, 2);
    if (!(mult > 0.0) || !isfinite(mult)) mult = 1.0;
    rh_gate_on = on; rh_gate_mult = (float)mult; rh_vals_dirty = 1;
    lua_pushboolean(L, 1); return 1;
}
static int lua_rh_policy(lua_State *L) {
    pthread_mutex_lock(&rh_mu);
    struct rh_policy_cache c = rh_pcache;
    int on = rh_price_on, cap = rh_price_cap, gon = rh_gate_on;
    float pm = rh_price_mult, gm = rh_gate_mult;
    int ready = rh_pcache_ready;
    pthread_mutex_unlock(&rh_mu);
    static const int bases[4] = { 5, 10, 25, 50 };
    lua_newtable(L);
    lua_pushboolean(L, on); lua_setfield(L, -2, "price_enabled");
    lua_pushnumber(L, pm); lua_setfield(L, -2, "price_multiplier");
    lua_pushinteger(L, cap); lua_setfield(L, -2, "price_cap");
    lua_pushboolean(L, gon); lua_setfield(L, -2, "gate_enabled");
    lua_pushnumber(L, gm); lua_setfield(L, -2, "gate_multiplier");
    lua_pushboolean(L, ready); lua_setfield(L, -2, "ready");
    lua_newtable(L);
    for (int k = 0; k < 4; k++) {
        lua_pushinteger(L, bases[k]); lua_pushinteger(L, c.price[k]); lua_settable(L, -3);
    }
    lua_setfield(L, -2, "price_tiers");
    lua_newtable(L);
    for (int k = 0; k < RH_GATE_N; k++) {
        lua_pushinteger(L, rh_gate_bases[k]); lua_pushinteger(L, c.gate_eff[k]); lua_settable(L, -3);
    }
    lua_setfield(L, -2, "gate_thresholds");
    lua_newtable(L);
    for (int k = 0; k < RH_GATE_N; k++) {
        lua_pushinteger(L, rh_gate_bases[k]); lua_pushinteger(L, c.gate_remaining[k]); lua_settable(L, -3);
    }
    lua_setfield(L, -2, "gate_remaining");
    lua_pushinteger(L, 101 + c.extra_m_total); lua_setfield(L, -2, "monkey_total");
    lua_pushinteger(L, c.extra_m_total); lua_setfield(L, -2, "extra_monkeys_total");
    lua_pushinteger(L, c.extra_m_collected); lua_setfield(L, -2, "extra_monkeys_collected");
    lua_pushinteger(L, c.extra_coin_total); lua_setfield(L, -2, "extra_coin_value_total");
    lua_pushinteger(L, c.extra_coin_collected); lua_setfield(L, -2, "extra_coin_value_collected");
    lua_pushinteger(L, c.level_extra_coin); lua_setfield(L, -2, "level_extra_coin_value");
    lua_newtable(L);
    for (int g = 0; g < RH_GN; g++) {
        lua_newtable(L);
        lua_pushinteger(L, c.g_monkey_collected[g]); lua_setfield(L, -2, "monkeys_collected");
        lua_pushinteger(L, c.g_monkey_total[g]); lua_setfield(L, -2, "monkeys_total");
        lua_pushinteger(L, c.g_coin_collected[g]); lua_setfield(L, -2, "coin_value_collected");
        lua_pushinteger(L, c.g_coin_total[g]); lua_setfield(L, -2, "coin_value_total");
        lua_setfield(L, -2, rh_group_names[g]);
    }
    lua_setfield(L, -2, "groups");
    return 1;
}
static const luaL_Reg mad2_lua_rh_funcs[] = {
    { "reload", lua_rh_reload }, { "last_error", lua_rh_last_error }, { "enabled", lua_rh_enabled },
    { "set_pack", lua_rh_set_pack }, { "packs", lua_rh_packs }, { "placements", lua_rh_placements },
    { "collected", lua_rh_collected }, { "is_collected", lua_rh_is_collected }, { "counts", lua_rh_counts },
    { "collect", lua_rh_collect }, { "player", lua_rh_player }, { "level", lua_rh_level }, { "state", lua_rh_state },
    { "set_price_policy", lua_rh_set_price_policy }, { "set_gate_policy", lua_rh_set_gate_policy }, { "policy", lua_rh_policy },
    { NULL, NULL }
};
static void mad2_lua_rh_open(lua_State *L) { luaL_newlib(L, mad2_lua_rh_funcs); }
#endif
