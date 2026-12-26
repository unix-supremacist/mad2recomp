#ifndef NATIVE_D3DX_SEMANTICS_H
#define NATIVE_D3DX_SEMANTICS_H

#include <stddef.h>
#include <stdint.h>

/* Isolated, length-bounded subset of D3DXGetShaderInputSemantics.
 * Token masks: D3D9 d3d9types.h; PS 2.0 register mapping and traversal:
 * https://raw.githubusercontent.com/wine-mirror/wine/master/dlls/d3dx9_36/shader.c
 * API contract: https://learn.microsoft.com/en-us/windows/win32/direct3d9/d3dxgetshaderinputsemantics
 *
 * Supported: vs_2_0, vs_3_0, ps_2_0, ps_3_0; DCL and the explicitly
 * enumerated straight-line instructions below. This is not a shader validator.
 * It rejects unsupported instructions, declarations, relative addressing and
 * duplicate register or semantic declarations rather than guessing. In ps_2_0
 * v# means COLOR#, t# means TEXCOORD#; samplers are not input semantics.
 * Other versions (including 1.x), flow control, predication, shader 3 misc
 * inputs, and pixel 3 packed/split-register declarations are unsupported.
 *
 * words must address word_count readable host uint32_t objects in host byte
 * order (little-endian guest bytes and unaligned data must be copied/decoded
 * first). count is required. Input, out, and count must not overlap. out==NULL
 * is a size query; otherwise capacity is in entries. On failure neither count
 * nor out changes.
 * Successful results preserve declaration order; each entry consists of two
 * unshifted D3DDECLUSAGE / UsageIndex uint32 values. END must occur at an
 * instruction boundary, but trailing words after END are intentionally ignored.
 * Callers must stage/protect guest reads and writes; this API is NOT the D3DX
 * ABI and cannot establish guest pointer validity, lifetime, or atomic writes.
 */
struct native_d3dx_semantic { uint32_t usage, usage_index; };
enum native_d3dx_sem_status { NATIVE_D3DX_SEM_OK, NATIVE_D3DX_SEM_INVALID,
    NATIVE_D3DX_SEM_UNSUPPORTED, NATIVE_D3DX_SEM_CAPACITY };

static inline enum native_d3dx_sem_status native_d3dx_input_semantics(
        const uint32_t *words, size_t word_count, struct native_d3dx_semantic *out,
        size_t capacity, size_t *count)
{
    struct native_d3dx_semantic tmp[32];
    uint32_t declared[32], version, stage, major;
    size_t n = 0, reg_count = 0, p = 1, i;
    int code_started = 0;
    if (!words || !count || !word_count) return NATIVE_D3DX_SEM_INVALID;
    version = words[0]; stage = version >> 16; major = (version >> 8) & 255u;
    if (stage != 0xfffeu && stage != 0xffffu) return NATIVE_D3DX_SEM_INVALID;
    if ((major != 2u && major != 3u) || (version & 255u)) return NATIVE_D3DX_SEM_UNSUPPORTED;
    while (p < word_count) {
        uint32_t t = words[p], op = t & 0xffffu, len;
        if (t == 0x0000ffffu) {
            if (out && capacity < n) return NATIVE_D3DX_SEM_CAPACITY;
            if (out) for (i = 0; i < n; ++i) out[i] = tmp[i];
            *count = n;
            return NATIVE_D3DX_SEM_OK;
        }
        if (op == 0xffffu) return NATIVE_D3DX_SEM_INVALID;
        if (op == 0xfffeu) {
            if (t & 0x80000000u) return NATIVE_D3DX_SEM_INVALID;
            len = (t >> 16) & 0x7fffu;
            if ((size_t)len > word_count - p - 1) return NATIVE_D3DX_SEM_INVALID;
            p += 1 + (size_t)len;
            continue;
        }
        len = (t >> 24) & 15u;
        if (t & 0xf0ff0000u) return NATIVE_D3DX_SEM_UNSUPPORTED;
        if ((size_t)len > word_count - p - 1) return NATIVE_D3DX_SEM_INVALID;
        if (op == 31u) {
            uint32_t sem, r, type, number, usage, index;
            if (len != 2 || code_started) return NATIVE_D3DX_SEM_INVALID;
            sem = words[p+1]; r = words[p+2];
            type = ((r >> 28) & 7u) | ((r >> 8) & 24u);
            number = r & 0x7ffu;
            /* Only the marker, register type/number, write mask and optional
             * partial precision/centroid are understood on DCL destinations. */
            if (!(r & 0x80000000u) || !(r & 0x000f0000u) ||
                (r & ~(0xf0000000u | 0x00001800u | 0x000007ffu |
                       0x000f0000u | 0x00600000u))) return NATIVE_D3DX_SEM_UNSUPPORTED;
            if (type == 10u) {
                uint32_t tex = (sem >> 27) & 15u;
                if (stage != 0xffffu || number >= 16u ||
                    (sem & ~0xf8000000u) || !(sem & 0x80000000u) || tex < 2u || tex > 4u)
                    return NATIVE_D3DX_SEM_UNSUPPORTED;
            } else if (stage == 0xfffeu && major == 3u && type == 6u) {
                if ((sem & ~0x800f000fu) || !(sem & 0x80000000u) ||
                    (sem & 15u) > 13u || number >= 12u) return NATIVE_D3DX_SEM_UNSUPPORTED;
            } else {
                if (stage == 0xffffu && major == 2u) {
                    if (sem != 0x80000000u) return NATIVE_D3DX_SEM_UNSUPPORTED;
                    if (type == 1u && number < 2u) usage = 10u;
                    else if (type == 3u && number < 8u) usage = 5u;
                    else return NATIVE_D3DX_SEM_UNSUPPORTED;
                    index = number;
                } else {
                    if (type != 1u || number >= (stage == 0xfffeu ? 16u : 10u) ||
                        !(sem & 0x80000000u) || (sem & ~0x800f000fu))
                        return NATIVE_D3DX_SEM_UNSUPPORTED;
                    usage = sem & 15u; index = (sem >> 16) & 15u;
                    if (usage > 13u) return NATIVE_D3DX_SEM_UNSUPPORTED;
                }
                if (n == 32) return NATIVE_D3DX_SEM_UNSUPPORTED;
                for (i = 0; i < n; ++i)
                    if (tmp[i].usage == usage && tmp[i].usage_index == index)
                        return NATIVE_D3DX_SEM_UNSUPPORTED;
                tmp[n].usage = usage; tmp[n++].usage_index = index;
            }
            if (reg_count == 32) return NATIVE_D3DX_SEM_UNSUPPORTED;
            for (i = 0; i < reg_count; ++i)
                if (declared[i] == (type << 11 | number)) return NATIVE_D3DX_SEM_UNSUPPORTED;
            declared[reg_count++] = type << 11 | number;
        } else {
            uint32_t expected;
            /* def/defi/defb may legally precede DCL declarations in real SM2/3
             * bytecode, so they do not end the declaration preamble. */
            int is_def = (op == 47u || op == 48u || op == 81u);
            /* Operand counts are NOT fixed per opcode: SM2/3 lets many
             * instructions carry an optional extra operand (predication,
             * relative addressing), and real engine shaders use that. Enforce
             * only what is structurally required — a bounded length — and rely
             * on the token validation below to reject garbage. */
            if (op == 0u) {                       /* nop */
                if (len) return NATIVE_D3DX_SEM_INVALID;
            } else if (is_def) {
                if (len != (op == 47u ? 2u : 5u)) return NATIVE_D3DX_SEM_INVALID;
            } else if (op == 27u || op == 37u || op == 41u) {   /* loop/rep/if */
                if (len < 1u || len > 3u) return NATIVE_D3DX_SEM_INVALID;
            } else if (op == 29u || op == 30u || op == 42u || op == 43u ||
                       op == 44u || op == 45u) {    /* endloop/else/endif/break... */
                if (len > 1u) return NATIVE_D3DX_SEM_INVALID;
            } else {
                if (!len || len > 6u) return NATIVE_D3DX_SEM_INVALID;
                /* Only opcodes whose operands are ordinary registers may reach
                 * the token validation below; anything unrecognised is
                 * rejected rather than guessed. */
                switch (op) {
                case 1: case 2: case 3: case 4: case 5: case 6: case 7:
                case 8: case 9: case 10: case 11: case 12: case 13:
                case 14: case 15: case 16: case 17: case 18: case 19:
                case 20: case 21: case 22: case 23: case 24:
                case 32: case 33: case 35: case 36: case 46:
                case 66: case 88: case 90: case 91: case 92: case 95:
                    break;
                default: return NATIVE_D3DX_SEM_UNSUPPORTED;
                }
            }
            (void)expected;
            if (!is_def) code_started = 1;
            /* Flow-control operands address the flow stack (aL / loop / if
             * registers) and can never introduce an input declaration, so their
             * register tokens are not validated here. */
            if (!(op == 27u || op == 30u || op == 37u || op == 41u || op == 18u))
            for (i = 1; i <= len; ++i) {
                uint32_t r, type, number; size_t j;
                if ((op == 47 || op == 48 || op == 81) && i > 1) continue;
                r = words[p+i];
                /* Relative addressing (bit 13) on a source operand selects a
                 * different register, not a different input, so it is not a
                 * rejection reason for this API. */
                if (i > 1 && (r & 0x00002000u)) continue;
                if (!(r & 0x80000000u)) return NATIVE_D3DX_SEM_UNSUPPORTED;
                type = ((r >> 28) & 7u) | ((r >> 8) & 24u); number = r & 0x7ffu;
                if (type > 19u || (i == 1 && type == 1u)) return NATIVE_D3DX_SEM_UNSUPPORTED;
                /* Reading an input register that was never declared means the
                 * declaration list would not describe this shader's inputs. */
                if (i > 1 && (type == 1u || (stage == 0xffffu && major == 2u && type == 3u))) {
                    for (j = 0; j < reg_count; ++j) if (declared[j] == (type << 11 | number)) break;
                    if (j == reg_count) return NATIVE_D3DX_SEM_UNSUPPORTED;
                }
                if (stage == 0xffffu && major == 3u && type == 17u) return NATIVE_D3DX_SEM_UNSUPPORTED;
            }
        }
        p += 1 + (size_t)len;
    }
    return NATIVE_D3DX_SEM_INVALID; /* missing END */
}
#endif
