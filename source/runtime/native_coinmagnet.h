/* Coin Magnet cheat (variable Cheat_CoinMagnet == 2). Included by native_cheatvars.h; runs on its thread.
 *
 * The game's own coin script (Generic_Coin.ai, one copy per level) already slides a coin to the player once it is near:
 *     C1: IF distance to player <= Coin_PickupDistance { collect }
 *     C2: IF <that distance> <= "Slide to Player Radius" (7) { slide to the player at Powerup_SlideToPlayerSpeed }
 * The cheat points C2's right side at a constant of our own, so coins come from further away. Range 50 = COIN_MAGNET_RANGE of the first
 * game's magnet (street.stream, coin script: range 50, power 5 -> 200, failsafe 4 s); MAD2_COINMAGNET_RANGE overrides it.
 * C2 is found by pointers, never by address: Coin_PickupDistance <- value stack <- right side <- C1 <- value stack <- C2. All 21 retail
 * levels with Generic_Coin.ai have exactly one match (checked 2026-12-22). Only one pointer is ever written, and only after the whole chain checks out.
 *
 * And how it slides (same place in all 13 levels with coins, checked 2026-12-26): when a coin comes into the range, its distance is run down to 0 at
 * a fixed speed (25), and every frame the coin is SET to that distance:
 *     C2+5: SET state = own distance to player     C2+9: SET own distance to player = state
 * A player who walks towards the coin faster than that is closer than "state" says, and the coin is pushed away from them. From 7 units nobody sees it,
 * from 50 everybody does. So the magnet also points the right side of C2+9 at "own distance to player - step" (step = 45 * frame time): only ever closer.
 * The word +0x14 of a right side IS the operation (another vtable for each operator; +0x0c is only what the file says), so it comes from a line that
 * subtracts: C2+57, "SET own height = 0 - height". With the one of a plain value it is "own distance = own distance" and the coins stand still.
 * +0x18 is what the line writes to (its left side's last object): the same as in the line that is replaced.
 * Script distances are feet: 50 = 15 m.
 *
 * Object layout used (32-bit words): op check value: +0x28 left stack, +0x2c relation (0 = "<="), +0x30 right side;
 * set value: +0x24 left stack, +0x28 right side; right side: +0x08 -> value stack, +0x0c operator (-1 none, 1 minus), +0x10 -> second value stack; stack: +0x08 count, +0x14 -> array of objects, (right side only) +0x1c type, +0x20 constant. */
#ifndef NATIVE_COINMAGNET_H
#define NATIVE_COINMAGNET_H
static u32 guest_try_alloc(u32 n);

#define MAD2_CM_SPAN 0x01000000u      /* a level's script objects lie in one block of a few MB */
#define MAD2_CM_MAX 8
static struct { u32 op, orig, mine, set, sorig, smine; } mad2_cm[MAD2_CM_MAX];
static volatile u32 mad2_cm_step;       /* the constant "step", kept by mad2_cm_frame() */
static int mad2_cm_n, mad2_cm_new;      /* new: checks found since the level (or the cheat) started */

static int mad2_cm_ptr(u32 a) { return a >= 0x80000000u && a < g_heap_top - 0x40u && !(a & 3u); }

/* next 4-byte aligned word == val in [*at, end); returns its address or 0 */
static u32 mad2_cm_next(u32 val, u32 *at, u32 end) {
    while (*at + 4 <= end) {
        u8 *r = memmem(xrc_mem + *at, end - *at, &val, 4);
        if (!r) break;
        u32 a = (u32)(r - xrc_mem); *at = a + 1;
        if (!(a & 3u)) return a;
    }
    *at = end; return 0;
}

/* the check ops whose left (side 0x28) or right (side 0x30) names object `o` as its first element */
static int mad2_cm_ops(u32 o, u32 side, u32 lo, u32 hi, u32 *out, int max) {
    int n = 0; u32 a1 = lo, e, s, q, v;
    while ((e = mad2_cm_next(o, &a1, hi)))                                      /* e: array slot holding o */
        for (u32 a2 = lo; (s = mad2_cm_next(e, &a2, hi));) {
            s -= 0x14; if (s < lo || rd32(s + 8) == 0 || rd32(s + 8) > 8) continue;      /* s: value stack */
            if (side == 0x28) {
                for (u32 a3 = lo; (q = mad2_cm_next(s, &a3, hi));) if (q >= lo + side && n < max) out[n++] = q - side;
            } else
                for (u32 a3 = lo; (v = mad2_cm_next(s, &a3, hi));) {            /* v: right side */
                    v -= 8; if (v < lo) continue;
                    for (u32 a4 = lo; (q = mad2_cm_next(v, &a4, hi));) if (q >= lo + side && n < max) out[n++] = q - side;
                }
        }
    return n;
}

static u32 mad2_cm_constant(u32 orig) {
    float f = 0; const char *e = getenv("MAD2_COINMAGNET_RANGE"); u32 range = e && (f = (float)atof(e)) > 0 ? (u32)f : 50u;
    u32 st = rd32(orig + 8), v = guest_try_alloc(0x60);
    if (!v) return 0;
    memcpy(xrc_mem + v, xrc_mem + orig, 0x1c); memcpy(xrc_mem + v + 0x20, xrc_mem + st, 0x28);
    wr32(v + 8, v + 0x20);
    wr32(v + 0x20 + 8, 0); wr32(v + 0x20 + 0xc, 0); wr32(v + 0x20 + 0x10, 0); wr32(v + 0x20 + 0x14, 0);   /* no objects: a plain constant */
    wr32(v + 0x20 + 0x20, range);
    wr32(v + 4, rd32(v + 4) + 0x10000u); wr32(v + 0x24, rd32(v + 0x24) + 0x10000u);                        /* the engine never frees it */
    return v;
}

/* the slide's last line (see above) for the check op C2; 0 = not found, then only the range changes */
static u32 mad2_cm_slide(u32 op, u32 lo, u32 hi, u32 *orig, u32 *mine) {
    u32 at = lo, p;
    while ((p = mad2_cm_next(op, &at, hi))) {                                   /* p: the script's list of ops */
        if (p + 0x28 > hi || p < lo + 0xa0) continue;
        u32 a = rd32(p + 0x14), b = rd32(p + 0x24), c = rd32(p + 0x10); if (!mad2_cm_ptr(a) || !mad2_cm_ptr(b) || !mad2_cm_ptr(c) || rd32(a) != rd32(b) || rd32(a) != rd32(c)) continue;
        u32 ra = rd32(a + 0x28), rb = rd32(b + 0x28), L = rd32(b + 0x24); if (!mad2_cm_ptr(ra) || !mad2_cm_ptr(rb) || !mad2_cm_ptr(L) || rd32(ra) != rd32(rb)) continue;
        u32 sa = rd32(ra + 8); if (!mad2_cm_ptr(sa) || rd32(ra + 0xc) != ~0u || rd32(rb + 0xc) != ~0u) continue;
        u32 n = rd32(sa + 8); if (n < 1 || n > 4 || n != rd32(L + 8) || memcmp(xrc_mem + rd32(sa + 0x14), xrc_mem + rd32(L + 0x14), 4 * n)) continue;      /* both: own distance */
        u32 type = 0;                                                           /* what a number with a fraction is: from the lines before, "SET ... = 1.75" (2.75, 3.75) */
        for (u32 j = 4; j <= 0xa0 && !type; j += 4) {
            u32 q = rd32(p - j), r, k; if (!mad2_cm_ptr(q) || rd32(q) != rd32(a) || !mad2_cm_ptr(r = rd32(q + 0x28)) || !mad2_cm_ptr(k = rd32(r + 8))) continue;
            if (!rd32(k + 8) && (rd32(k + 0x20) == 0x3fe00000u || rd32(k + 0x20) == 0x40300000u || rd32(k + 0x20) == 0x40700000u)) type = rd32(k + 0x1c);
        }
        u32 sub = 0;                                                            /* the right side of a line that subtracts */
        for (u32 j = 0x28; j <= 0x140 && p + j < hi && !sub; j += 4) {
            u32 q = rd32(p + j), r; if (mad2_cm_ptr(q) && rd32(q) == rd32(a) && mad2_cm_ptr(r = rd32(q + 0x28)) && rd32(r) == rd32(ra) && rd32(r + 0xc) == 1 && rd32(r + 0x14) != rd32(ra + 0x14)) sub = r;
        }
        u32 v = type && sub ? guest_try_alloc(0x60) : 0; if (!v) return 0;
        memcpy(xrc_mem + v, xrc_mem + ra, 0x1c); memcpy(xrc_mem + v + 0x20, xrc_mem + sa, 0x28);
        for (u32 o = 8; o <= 0x14; o += 4) wr32(v + 0x20 + o, 0);
        u32 to = rd32(rb + 0x18); wr32(v + 0x14, rd32(sub + 0x14)); wr32(v + 0x18, to); if (mad2_cm_ptr(to)) wr32(to + 4, rd32(to + 4) + 1);
        wr32(v + 0x3c, type); wr32(v + 0x40, 0); wr32(v + 0xc, 1); wr32(v + 0x10, v + 0x20);
        wr32(v + 4, rd32(v + 4) + 0x10000u); wr32(v + 0x24, rd32(v + 0x24) + 0x10000u); wr32(sa + 4, rd32(sa + 4) + 1);
        mad2_cm_step = v + 0x40; *orig = rb; *mine = v; return b;
    }
    return 0;
}
/* game thread, once a frame */
static void mad2_cm_frame(void) {
    static double last; double dt = mad2_game_clock - last; last = mad2_game_clock; u32 a = mad2_cm_step;
    if (!a || dt <= 0) return;
    float f = dt > 0.08 ? 3.6f : (float)dt * 45.0f; u32 u; memcpy(&u, &f, 4); wr32(a, u);      /* (a coin is picked up from 4 units on) */
}

static void mad2_cm_scan(void) {
    static const char nm[] = "Coin_PickupDistance";
    u32 top = g_heap_top;
    for (u32 a = 0x80000000u; a + sizeof nm < top;) {
        u8 *p = memmem(xrc_mem + a, top - a, nm, sizeof nm);
        if (!p) break;
        u32 s = (u32)(p - xrc_mem), q; a = s + 1;
        for (u32 at = 0x80000000u; (q = mad2_cm_next(s, &at, top));) {
            if (q < 0x80000008u) continue;
            u32 V = q - 8, vt = rd32(V); if (vt <= 0x10000000u || vt >= 0x80000000u) continue;
            u32 lo = V > 0x80000000u + MAD2_CM_SPAN ? V - MAD2_CM_SPAN : 0x80000000u, hi = V + MAD2_CM_SPAN < top ? V + MAD2_CM_SPAN : top;
            u32 c1[4], c2[4]; int n1 = mad2_cm_ops(V, 0x30, lo, hi, c1, 4);
            for (int i = 0; i < n1; i++) {
                int n2 = mad2_cm_ops(c1[i], 0x28, lo, hi, c2, 4);
                for (int j = 0; j < n2; j++) {
                    u32 op = c2[j], r = rd32(op + 0x30); int known = 0;
                    if (rd32(op) != rd32(c1[i]) || rd32(op + 0x2c) != 0 || !mad2_cm_ptr(r) || !mad2_cm_ptr(rd32(r + 8))) continue;
                    if (rd32(r) != rd32(rd32(c1[i] + 0x30))) continue;                                     /* same class of right side */
                    for (int k = 0; k < mad2_cm_n; k++) if (mad2_cm[k].op == op && (r == mad2_cm[k].orig || r == mad2_cm[k].mine)) known = 1;
                    if (known) continue;
                    mad2_cm_new++;
                    int k = mad2_cm_n < MAD2_CM_MAX ? mad2_cm_n++ : 0;
                    mad2_cm[k].op = op; mad2_cm[k].orig = r; mad2_cm[k].mine = mad2_cm_constant(r); mad2_cm[k].set = mad2_cm_slide(op, lo, hi, &mad2_cm[k].sorig, &mad2_cm[k].smine);
                    fprintf(stderr, "mad2-coinmagnet: coin script check at %08x, slide at %08x\n", op, mad2_cm[k].set);
                }
            }
        }
    }
}

/* every 100 ms from the cheat thread */
static void mad2_cm_tick(int on, unsigned loads, unsigned long ms) {
    static unsigned lv; static unsigned long since, next; static int was;
    if (lv != loads) { lv = loads; since = ms; next = ms + 1500; mad2_cm_new = 0; mad2_cm_n = 0; mad2_cm_step = 0; }      /* (Restart loads the same level again: other objects) */
    if (on && !was) { since = ms; next = ms; mad2_cm_new = 0; }
    was = on;
    /* a level takes a while to load: look every 2.5 s until its coin script turned up, for a minute at most (levels without coins). Reading all memory costs frame time. */
    if (on && !mad2_cm_new && ms >= next && ms - since < 60000) { mad2_cm_scan(); next = ms + 2500; }
    for (int k = 0; k < mad2_cm_n; k++) {
        u32 r = rd32(mad2_cm[k].op + 0x30);
        if (!mad2_cm[k].mine || (r != mad2_cm[k].orig && r != mad2_cm[k].mine)) { mad2_cm[k] = mad2_cm[--mad2_cm_n]; k--; if (!mad2_cm_n) { mad2_cm_new = 0; since = ms; next = ms + 1500; } continue; }   /* level gone: look again */
        u32 want = on ? mad2_cm[k].mine : mad2_cm[k].orig;
        if (mad2_cm[k].set) { u32 q = rd32(mad2_cm[k].set + 0x28), w = on ? mad2_cm[k].smine : mad2_cm[k].sorig; if (q != w && (q == mad2_cm[k].sorig || q == mad2_cm[k].smine)) wr32(mad2_cm[k].set + 0x28, w); }
        if (r != want) { wr32(mad2_cm[k].op + 0x30, want); fprintf(stderr, "mad2-coinmagnet: %s at %08x\n", on ? "ON" : "off", mad2_cm[k].op); }
    }
}
#endif
