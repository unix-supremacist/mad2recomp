#ifndef NATIVE_D3DX_CTAB_H
#define NATIVE_D3DX_CTAB_H

/* Allocation-free D3D9 shader CTAB view, with no dependency on Windows headers.
 *
 * parse() returns 1 only after validating the complete CTAB payload, or 0 on
 * malformed/unsupported input. It clears *out on failure. Supply the actual
 * accessible byte length, not an estimated maximum. The bytes and returned
 * string/default pointers are borrowed: keep the buffer alive and immutable
 * for the lifetime of the view. This is not a shader bytecode validator: it
 * walks tokens until the first CTAB and does not inspect instructions after it.
 * A buffer ending exactly at the CTAB comment is sufficient.
 *
 * Supports SM2/SM3 vertex/pixel shader tokens, top-level non-struct constants,
 * including arrays, scalar/vector/matrix/object type metadata, register set,
 * index/count, and bounded default data. Default byte spans are interpreted
 * as 4 bytes per bool register and 16 per int4/float4 register; only a real
 * float4 vector default has been verified here. Structs/nested members,
 * unknown type classes/register sets, and sampler defaults are rejected rather than silently
 * misrepresented. No COM, shader execution, name lookup, array-element handle,
 * register packing, semantic validation, or host/guest pointer conversion.
 * get() enumerates top-level constants by zero-based index and returns 1/0.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    const unsigned char *data; /* beginning of CTAB header, after FourCC */
    size_t size;
    uint32_t version, flags, constant_count, constant_offset;
    const char *creator, *target;
} d3dx_ctab;

typedef struct {
    const char *name;
    uint16_t register_set, register_index, register_count;
    uint16_t class_id, type, rows, columns, elements;
    const unsigned char *default_value; /* NULL if absent; raw LE register data */
    size_t default_size;
} d3dx_ctab_constant;

static inline uint16_t d3dx_ctab_u16(const unsigned char *p)
{
    return (uint16_t)((uint16_t)p[0] | (uint16_t)p[1] << 8);
}
static inline uint32_t d3dx_ctab_u32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static inline int d3dx_ctab_range(size_t size, size_t off, size_t bytes)
{
    return off <= size && bytes <= size - off;
}
static inline const char *d3dx_ctab_string(const d3dx_ctab *t, uint32_t off)
{
    if (!off || off >= t->size || !memchr(t->data + off, 0, t->size - off))
        return NULL;
    return (const char *)(t->data + off);
}
/* Also used by parse: never trust offsets even on enumeration. */
static inline int d3dx_ctab_get(const d3dx_ctab *t, uint32_t index,
                                d3dx_ctab_constant *out)
{
    d3dx_ctab_constant c; const unsigned char *p, *type;
    uint32_t toff, def; size_t off, unit;
    if (!t || !out || !t->data || index >= t->constant_count ||
        t->constant_offset > t->size ||
        (size_t)index >= (t->size - t->constant_offset) / 20) return 0;
    off = (size_t)t->constant_offset + (size_t)index * 20;
    p = t->data + off;
    memset(&c, 0, sizeof(c));
    c.name = d3dx_ctab_string(t, d3dx_ctab_u32(p));
    c.register_set = d3dx_ctab_u16(p + 4);
    c.register_index = d3dx_ctab_u16(p + 6);
    c.register_count = d3dx_ctab_u16(p + 8);
    toff = d3dx_ctab_u32(p + 12); def = d3dx_ctab_u32(p + 16);
    if (!c.name || c.register_set > 3 || !c.register_count ||
        (uint32_t)c.register_index + c.register_count > 65536u ||
        !toff || !d3dx_ctab_range(t->size, toff, 16)) return 0;
    type = t->data + toff;
    c.class_id = d3dx_ctab_u16(type);
    c.type = d3dx_ctab_u16(type + 2);
    c.rows = d3dx_ctab_u16(type + 4);
    c.columns = d3dx_ctab_u16(type + 6);
    c.elements = d3dx_ctab_u16(type + 8);
    /* vkd3d emits member-info=1 even for non-struct types with zero
     * members. It is not dereferenced; reject other unsupported values. */
    if (c.class_id > 4 || !c.rows || !c.columns || !c.elements ||
        d3dx_ctab_u16(type + 10) || d3dx_ctab_u32(type + 12) > 1u) return 0;
    if (def) {
        if (c.register_set == 3) return 0;
        unit = c.register_set == 0 ? 4 : 16;
        c.default_size = (size_t)c.register_count * unit;
        if (!d3dx_ctab_range(t->size, def, c.default_size)) return 0;
        c.default_value = t->data + def;
    }
    *out = c;
    return 1;
}
static inline int d3dx_ctab_parse(d3dx_ctab *out, const void *buf, size_t len)
{
    const unsigned char *p = (const unsigned char *)buf;
    d3dx_ctab t; d3dx_ctab_constant c;
    uint32_t version, token, i, header; size_t pos = 4, bytes;
    if (!out) return 0;
    memset(out, 0, sizeof(*out));
    if (!p || len < 4) return 0;
    version = d3dx_ctab_u32(p);
    if (((version >> 16) != 0xfffe && (version >> 16) != 0xffff) ||
        ((version >> 8) & 0xff) < 2 || ((version >> 8) & 0xff) > 3)
        return 0;
    while (d3dx_ctab_range(len, pos, 4)) {
        token = d3dx_ctab_u32(p + pos); pos += 4;
        if ((token & 0xffff) == 0xffff) return 0; /* END */
        if ((token & 0xffff) == 0xfffe) {
            if (token & 0x80000000u) return 0;
            bytes = (size_t)((token >> 16) & 0x7fff) * 4;
            if (!d3dx_ctab_range(len, pos, bytes)) return 0;
            if (bytes >= 4 && memcmp(p + pos, "CTAB", 4) == 0) {
                memset(&t, 0, sizeof(t));
                t.data = p + pos + 4; t.size = bytes - 4;
                if (t.size < 28) return 0;
                header = d3dx_ctab_u32(t.data);
                t.version = d3dx_ctab_u32(t.data + 8);
                t.constant_count = d3dx_ctab_u32(t.data + 12);
                t.constant_offset = d3dx_ctab_u32(t.data + 16);
                t.flags = d3dx_ctab_u32(t.data + 20);
                t.creator = d3dx_ctab_string(&t, d3dx_ctab_u32(t.data + 4));
                /* Some compilers omit Target (offset zero). Do not invent a
                 * profile; nonzero offsets must still name a bounded string. */
                uint32_t target_off = d3dx_ctab_u32(t.data + 24);
                t.target = target_off ? d3dx_ctab_string(&t, target_off) : NULL;
                if (header != 28 || t.version != version || !t.creator || (target_off && !t.target) ||
                    t.constant_offset > t.size ||
                    (t.constant_count && !t.constant_offset) ||
                    (size_t)t.constant_count > (t.size - t.constant_offset) / 20)
                    return 0;
                for (i = 0; i < t.constant_count; ++i)
                    if (!d3dx_ctab_get(&t, i, &c)) return 0;
                *out = t;
                return 1;
            }
        } else {
            /* SM2/3 instruction length excludes the opcode token. */
            bytes = (size_t)((token >> 24) & 0x0f) * 4;
            if (!d3dx_ctab_range(len, pos, bytes)) return 0;
        }
        pos += bytes;
    }
    return 0;
}
#endif
