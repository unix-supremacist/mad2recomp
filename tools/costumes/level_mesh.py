"""Reads the mesh lists and the Havok collision of a level.bld (and writes a new collision mesh into one)."""
from __future__ import annotations

import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "mango_uttp"))
from igz import Level  # noqa: E402


HAVOK_MAGIC = 0x57E0E057


HAVOK_ENDIAN = 0x10C0C010


HAVOK_SHAPE_CLASS = "tfbSimpleMeshShape"


HAVOK_QUERY_CLASS = "tfbTriangleCollisionQuerie"


HIDE_ACTOR_POS = (100000.0, -10000.0, 100000.0)


def _list_elements(L, nl_addr: int, cls_filter: str | None = None) -> list[int]:
    """Resolve an IGZ list-like object's 4-byte ROFS element array."""
    if not nl_addr or nl_addr not in L.objects:
        return []
    info = L.list_info(nl_addr)
    if info is not None:
        arr, cnt, _es, _raw = info
    else:
        if not (nl_addr + 0x14) in L.fix[6]:
            return []
        cnt = L.word(nl_addr + 8)
        arr = L.ptr(nl_addr + 0x14)
        if not arr:
            return []
    out = []
    for i in range(cnt):
        slot = arr + i * 4
        if slot not in L.fix[6]:
            continue
        w = L.word(slot)
        if not w:
            continue
        t = L.resolve(w)
        if t is None or t not in L.objects:
            continue
        if cls_filter is None or L.cname(L.objects[t]) == cls_filter:
            out.append(t)
    return out


def _tech_geometries(L, tech_addr: int) -> list[int]:
    nl = L.ptr(tech_addr + 0x1C)
    if not nl:
        return []
    return _list_elements(L, nl, "igGeometry")


def _find_havok_collision_layout(d: bytes) -> dict:
    """Locate the BNW Havok 5.5 packfile and the tfbSimpleMeshShape collision data.

    All offsets are discovered from the packfile header/class table/fixup
    tables; nothing assumes the archive's outer file offset or a particular
    Section-1 base (bob-full-atlas shifts both).
    """
    magic = struct.pack("<I", HAVOK_MAGIC)
    endian = struct.pack("<I", HAVOK_ENDIAN)

    def section_header(base: int, k: int):
        off = base + 0x40 + k * 0x30
        name = bytes(d[off:off + 20]).split(b"\0", 1)[0].decode("latin1")
        fields = struct.unpack_from("<7I", d, off + 20)
        return name, fields

    candidates = []
    st = 0
    while True:
        i = d.find(magic, st)
        if i < 0:
            break
        st = i + 1
        if i + 8 > len(d) or d[i + 4:i + 8] != endian:
            continue
        if i + 0x40 + 3 * 0x30 > len(d):
            continue
        if struct.unpack_from("<I", d, i + 20)[0] != 3:
            continue
        try:
            n0, f0 = section_header(i, 0)
            n1, f1 = section_header(i, 1)
            n2, f2 = section_header(i, 2)
        except Exception:
            continue
        if (n0, n1, n2) != ("__classnames__", "__types__", "__data__"):
            continue
        sec0 = d[i + f0[0]:i + f0[0] + f0[1]]
        if len(sec0) < 12 or sec0[4] != 9 or sec0[5:12] != b"hkClass":
            continue
        # Parse class-name table only after the hkClass header check.
        cls_by_off = {}
        o = 0
        try:
            while o + 5 < len(sec0):
                if sec0[o + 4] != 9:
                    break
                e = sec0.find(b"\0", o + 5)
                if e < 0:
                    break
                cls_by_off[o + 5] = sec0[o + 5:e].decode("latin1")
                o = e + 1
        except Exception:
            continue
        if HAVOK_SHAPE_CLASS not in cls_by_off.values():
            continue
        candidates.append((i, f0, f1, f2, cls_by_off))
    if len(candidates) != 1:
        raise SystemExit(f"expected exactly one Havok blob containing {HAVOK_SHAPE_CLASS}, found {len(candidates)}")
    base, f0, f1, f2, cls_by_off = candidates[0]
    absstart, loc, glob, virt, exp, imp, end = f2
    ds = base + absstart

    # Local fixups: 8-byte (slot offset, target offset) pairs, terminated by 0xffffffff.
    local = {}
    off = ds + loc
    end_local = ds + glob
    while off + 8 <= end_local:
        a, t = struct.unpack_from("<2I", d, off)
        if a == 0xFFFFFFFF:
            break
        local[a] = t
        off += 8

    # Virtual fixups: 12-byte (data offset, section, classNameOffset).
    virt_objs = {}
    off = ds + virt
    end_virt = ds + exp
    while off + 12 <= end_virt:
        a, sec, co = struct.unpack_from("<3I", d, off)
        if a == 0xFFFFFFFF:
            break
        if sec == 0:
            virt_objs[a] = cls_by_off.get(co, "?")
        off += 12

    shape_offsets = [a for a, nm in virt_objs.items() if nm == HAVOK_SHAPE_CLASS]
    rigid_offsets = [a for a, nm in virt_objs.items() if nm == "hkpRigidBody"]
    query_offsets = [a for a, nm in virt_objs.items() if nm == HAVOK_QUERY_CLASS]
    if len(shape_offsets) != 1 or len(rigid_offsets) != 1 or len(query_offsets) != 1:
        raise SystemExit(f"Havok graph shape/rigid/query mismatch: shape={shape_offsets} rigid={rigid_offsets} query={query_offsets}")
    shape_off, rigid_off, query_off = shape_offsets[0], rigid_offsets[0], query_offsets[0]

    # Global fixups: 12-byte (data offset, section, target offset).
    global_entries = []
    off = ds + glob
    end_global = ds + virt
    while off + 12 <= end_global:
        a, sec, t = struct.unpack_from("<3I", d, off)
        if a == 0xFFFFFFFF:
            break
        global_entries.append((off, a, sec, t))
        off += 12

    array_fields = {}
    for name, field_off in (("vertices", 0x44), ("triangles", 0x50), ("materials", 0x5C)):
        if shape_off + field_off not in local:
            raise SystemExit(f"{HAVOK_SHAPE_CLASS}+0x{field_off:x} ({name}) has no local fixup")
        array_fields[name] = local[shape_off + field_off]

    return {
        "base": base, "data_start": ds, "shape_off": shape_off,
        "rigid_off": rigid_off, "query_off": query_off,
        "arrays": array_fields,
        "global_entries": global_entries,
    }


def disable_bnw_grass(d: bytearray, L) -> dict:
    """Move every procedural BNW TFBGrass patch center far outside the level.

    TFBGrass is a shader-driven grass system whose 379 static parameter
    attributes are independent of hidden geometry index counts. The center
    vector (TFBGrass.grassCenter) places each grass patch; relocating all
    centers removes the old grass blades while leaving the SM64 Bob atlas
    technique untouched.
    """
    centers = []
    moved = 0
    for g in L.find("TFBGrassStaticParamsAttr"):
        cv = L.ptr(g + 0x10)
        if not cv or L.obj_class(cv) != "igShaderConstantVector":
            continue
        centers.append(cv)
        struct.pack_into("<3f", d, cv + 0x20, *HIDE_ACTOR_POS)
        moved += 1
    if not centers:
        raise SystemExit("no TFBGrassStaticParamsAttr center vectors found")
    return {
        "grass_attrs": len(L.find("TFBGrassStaticParamsAttr")),
        "grass_centers_moved": moved,
        "new_center": list(HIDE_ACTOR_POS),
    }


def donor_actors(level_bld: Path):
    L = Level(str(level_bld))
    actors = []
    for a, ci in L.objects.items():
        if L.cname(ci) == "ActorInfo":
            actors.append({"addr": a, "name": L.name(a)})
    return L, actors
