/* PE resource lookup for FindResource/LoadResource.
 * Part of linux_runtime.c; included there in its original position. */
/* ---- PE resource lookup: FindResourceW/LoadResource support ----
 * Walks type -> name -> first language in the module's .rsrc and returns a
 * pointer to the raw bytes inside the in-memory PE image. */
static int pe_find_resource(Module *m, u32 name, u32 type, u32 *out_ptr, u32 *out_size) {
    u32 idx = (u32)(m - modules);
    const u8 *img = file_images[idx];
    size_t n = file_sizes[idx];
    if (!img || n < 0x100) return 0;
#define R32(p) ((u32)(p)[0] | ((u32)(p)[1] << 8) | ((u32)(p)[2] << 16) | ((u32)(p)[3] << 24))
#define R16(p) ((u32)(p)[0] | ((u32)(p)[1] << 8))
    u32 pe = R32(img + 0x3c);
    if (pe + 0x100 > n) return 0;
    u32 optsz = R16(img + pe + 20), nsec = R16(img + pe + 6);
    u32 dd = pe + 24 + 96;                    /* PE32 optional header dirs */
    if (dd + 24 > n) return 0;
    u32 rsrc = R32(img + dd + 16);
    if (!rsrc) return 0;
    u32 root = 0;
    for (u32 i = 0; i < nsec; i++) {
        u32 s = pe + 24 + optsz + i * 40;
        if (s + 40 > n) break;
        u32 va = R32(img + s + 12), vs = R32(img + s + 8);
        u32 raw = R32(img + s + 20), rs = R32(img + s + 16);
        if (rsrc >= va && rsrc < va + (vs > rs ? vs : rs)) { root = raw + (rsrc - va); break; }
    }
    if (!root || root >= n) return 0;
    u32 cur = root;
    for (int level = 0; level < 3; level++) {
        u32 want = (level == 0) ? type : name;   /* type, then name, then any lang */
        if (cur + 16 > n) return 0;
        u32 nn = R16(img + cur + 12), ni = R16(img + cur + 14);
        int advanced = 0;
        for (u32 i = 0; i < nn + ni; i++) {
            u32 e = cur + 16 + i * 8;
            if (e + 8 > n) return 0;
            u32 nf = R32(img + e), of = R32(img + e + 4);
            int match = 0;
            if (level == 2) match = 1;
            else if (nf & 0x80000000u) {
                if (want > 0x10000u) {
                    u32 so = root + (nf & 0x7fffffffu);
                    if (so + 2 <= n) {
                        u32 len = R16(img + so);
                        match = 1;
                        for (u32 k = 0; k < len; k++) {
                            if (so + 2 + 2 * k + 2 > n || rd16(want + 2 * k) != R16(img + so + 2 + 2 * k)) { match = 0; break; }
                        }
                        if (match && rd16(want + 2 * len)) match = 0;
                    }
                }
            } else if (want <= 0x10000u && nf == want) {
                match = 1;
            }
            if (!match) continue;
            if (of & 0x80000000u) { cur = root + (of & 0x7fffffffu); advanced = 1; break; }
            u32 de = root + of;               /* IMAGE_RESOURCE_DATA_ENTRY */
            if (de + 8 > n) return 0;
            u32 drva = R32(img + de), dsz = R32(img + de + 4);
            u32 doff = 0;
            for (u32 j = 0; j < nsec; j++) {
                u32 s = pe + 24 + optsz + j * 40;
                u32 va = R32(img + s + 12), vs = R32(img + s + 8);
                u32 raw = R32(img + s + 20), rs = R32(img + s + 16);
                if (drva >= va && drva < va + (vs > rs ? vs : rs)) { doff = raw + (drva - va); break; }
            }
            if (!doff || doff + dsz > n) return 0;
            *out_ptr = (u32)doff;
            *out_size = dsz;
            return 1;
        }
        if (!advanced) return 0;
    }
    return 0;
#undef R32
#undef R16
}

