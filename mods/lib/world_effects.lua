-- World effects for the chaos mode (mods/chaos.lua): the player teleported to a known place of the level, another number of mangoes, the
-- level's moving things exchanged. Ported from mad2gameeffectsmod.
local level = require("level")
local M = {}

local PLAYER_CHAIN = { 0x1C, 0x20, 0x148, 0x8, 0x160, 0x54 }
local MANGO_CHAIN = { 0x1C, 0x20, 0x104, 0x9D8, 0x98, 0x44 }
local HAVOK_VTABLE_OFF = 0x2EEA00
local FORCE_ATTEMPTS = 5
local FORCE_INTERVAL_MS = 16
local MANGO_RANDOM_CEILING = 10000
local COORDS_REL_PATH = "assets/game_effects/coordinates.yaml"
local MANGO_LEVELS = { bravenewwild = true, waterhole = true, ritesofpassage = true, rites = true }

local state = {
    coords = {},
    coord_entries = 0,
    coord_levels = 0,
    pending = nil,
    status = "Ready.",
}

local function resolve_chain(base_offset, offsets)
    local base = modloader.module_base("ActorInfoLib.dll")
    if not base then return 0 end
    local ptr = mem.follow(base + base_offset, offsets)
    if not ptr or ptr < 0x1000 then return 0 end
    return ptr
end

local function resolve_player_pos()
    return resolve_chain(0x1A030, PLAYER_CHAIN)
end

local function resolve_mango_pos()
    return resolve_chain(0x1A030, MANGO_CHAIN)
end

local function parse_coords(text)
    local by_level = {}
    local total, levels = 0, 0
    local cur = nil
    for line in tostring(text):gmatch("[^\r\n]+") do
        local lv = line:match('level:%s*"([^"]+)"') or line:match("level:%s*'([^']+)'") or line:match("level:%s*([^%s#]+)")
        if lv then
            cur = { key = lv:lower(), x = nil, y = nil, z = nil }
        elseif cur then
            local x = line:match("^%s*[xX]:%s*([^%s#]+)")
            local y = line:match("^%s*[yY]:%s*([^%s#]+)")
            local z = line:match("^%s*[zZ]:%s*([^%s#]+)")
            if x then cur.x = tonumber(x) end
            if y then cur.y = tonumber(y) end
            if z then cur.z = tonumber(z) end
            if cur.x and cur.y and cur.z then
                if not by_level[cur.key] then
                    by_level[cur.key] = {}
                    levels = levels + 1
                end
                local list = by_level[cur.key]
                list[#list + 1] = { x = cur.x, y = cur.y, z = cur.z }
                total = total + 1
                cur = nil
            end
        end
    end
    return by_level, total, levels
end

local function load_coords()
    local path = modloader.mods_dir() .. "/" .. COORDS_REL_PATH
    local f = io.open(path, "r")
    if not f then
        state.coords, state.coord_entries, state.coord_levels = {}, 0, 0
        log("game_effects: cannot open coordinates file " .. path)
        return false
    end
    local text = f:read("*a")
    f:close()
    state.coords, state.coord_entries, state.coord_levels = parse_coords(text)
    return true
end

local function finish_pending(p)
    log(string.format("PlayerTeleport: forced %d/%d writes of (%.3f, %.3f, %.3f) in '%s'",
        p.written, p.total, p.x, p.y, p.z, p.level))
    state.status = string.format("Teleported to (%.3f, %.3f, %.3f) in %s (%d/%d writes).",
        p.x, p.y, p.z, p.level, p.written, p.total)
end

local function write_pending_pos(p)
    local pos = resolve_player_pos()
    if pos == 0 then return false end
    local ok1 = mem.write_float(pos + 0xD0, p.x)
    local ok2 = mem.write_float(pos + 0xD4, p.y)
    local ok3 = mem.write_float(pos + 0xD8, p.z)
    return ok1 and ok2 and ok3
end

local function apply_teleport()
    local cur = level.current()
    if not cur then
        state.status = "Teleport skipped: current level is not known yet."
        log("PlayerTeleport: skipped, current level unknown")
        return
    end
    if cur:lower() == "title" then
        state.status = "Teleport skipped: no active level (current='TITLE')."
        log("PlayerTeleport: skipped, no active level (current='TITLE')")
        return
    end
    local list = state.coords[cur:lower()]
    if not list or #list == 0 then
        state.status = string.format("Teleport skipped: no logged coordinates for level '%s'.", cur)
        log(string.format("PlayerTeleport: skipped, no logged coordinates for level '%s'", cur))
        return
    end
    local pos = resolve_player_pos()
    if pos == 0 then
        state.status = "Teleport skipped: player position pointer unresolved."
        log("PlayerTeleport: skipped, player position pointer unresolved")
        return
    end
    local c = list[math.random(1, #list)]
    local p = {
        x = c.x, y = c.y, z = c.z, level = cur,
        total = FORCE_ATTEMPTS, attempts_left = FORCE_ATTEMPTS - 1, written = 0,
        next_ms = modloader.time_ms() + FORCE_INTERVAL_MS,
    }
    if write_pending_pos(p) then p.written = 1 end
    if p.attempts_left <= 0 then
        finish_pending(p)
        state.pending = nil
    else
        state.pending = p
        state.status = string.format("Teleporting to (%.3f, %.3f, %.3f) in %s...", p.x, p.y, p.z, p.level)
        log(string.format("PlayerTeleport: forcing (%.3f, %.3f, %.3f) in '%s'", p.x, p.y, p.z, p.level))
    end
end

local function apply_mango_mutate()
    local cur = level.current()
    local key = cur and cur:lower() or nil
    if not cur or not MANGO_LEVELS[key] then
        local shown = cur or "(unknown)"
        state.status = string.format("MangoMutate skipped: current level '%s' doesn't show a mango counter.", shown)
        log(string.format("MangoMutate: skipped, current level '%s' doesn't show a mango counter", shown))
        return
    end
    local mango = resolve_mango_pos()
    if mango == 0 then
        state.status = "MangoMutate skipped: mango pointer chain unresolved."
        log("MangoMutate: skipped, mango pointer chain unresolved")
        return
    end
    local before = mem.read_i32(mango + 0x114)
    if not before or before <= 0 or before >= 100000 then
        local shown = tostring(before)
        state.status = string.format("MangoMutate skipped: mango count %s out of range.", shown)
        log(string.format("MangoMutate: skipped, mango count %s out of range", shown))
        return
    end
    local newval = math.random(0, MANGO_RANDOM_CEILING - 1)
    if not mem.write_i32(mango + 0x114, newval) then
        state.status = "MangoMutate failed: could not write mango count."
        log("MangoMutate: failed to write mango count")
        return
    end
    state.status = string.format("Mango count mutated: %d -> %d.", before, newval)
    log(string.format("MangoMutate: mutated mango count from %d to %d", before, newval))
end

local function apply_object_shuffle()
    local havok = modloader.module_base("TfbHavokLibrary.dll")
    if not havok then
        state.status = "ObjectShuffle skipped: TfbHavokLibrary.dll not loaded."
        log("ObjectShuffle: skipped, TfbHavokLibrary.dll not loaded")
        return
    end
    local vtable = havok + HAVOK_VTABLE_OFF
    local player = resolve_player_pos()
    local hits = mem.scan_u32(vtable) or {}
    local found, positions = {}, {}
    for _, addr in ipairs(hits) do
        if addr ~= player and mem.valid(addr + 0xD0, 12) then
            local x = mem.read_float(addr + 0xD0)
            local y = mem.read_float(addr + 0xD4)
            local z = mem.read_float(addr + 0xD8)
            if x and y and z then
                found[#found + 1] = addr
                positions[#positions + 1] = { x, y, z }
            end
        end
    end
    if #found == 0 then
        state.status = "ObjectShuffle skipped: no coordinate objects found to shuffle."
        log("ObjectShuffle: skipped, no coordinate objects found to shuffle")
        return
    end
    local shuffled = {}
    for i = 1, #positions do shuffled[i] = positions[i] end
    for i = #shuffled, 2, -1 do
        local j = math.random(1, i)
        shuffled[i], shuffled[j] = shuffled[j], shuffled[i]
    end
    local written = 0
    for i, addr in ipairs(found) do
        local p = shuffled[i]
        local ok1 = mem.write_float(addr + 0xD0, p[1])
        local ok2 = mem.write_float(addr + 0xD4, p[2])
        local ok3 = mem.write_float(addr + 0xD8, p[3])
        if ok1 and ok2 and ok3 then written = written + 1 end
    end
    state.status = string.format("Shuffled %d level object(s) (%d writes confirmed).", #found, written)
    log(string.format("ObjectShuffle: shuffled %d objects (player excluded)", #found))
end


function M.init()
    state.pending = nil
    if not load_coords() then return end
    log(string.format("world effects: %d places in %d levels", state.coord_entries, state.coord_levels))
end
function M.status() return state.status end
-- the new place is written a few times, or the game's own step takes it back
function M.tick(now)
    local p = state.pending
    if not p or now < p.next_ms then return end
    if write_pending_pos(p) then p.written = p.written + 1 end
    p.attempts_left = p.attempts_left - 1
    p.next_ms = now + FORCE_INTERVAL_MS
    if p.attempts_left <= 0 then finish_pending(p); state.pending = nil end
end
function M.teleport_ready() local c = level.lower(); return c and state.coords[c] and #state.coords[c] > 0 end
function M.mangoes_ready() return MANGO_LEVELS[level.lower() or ""] and true or false end
M.teleport, M.mangoes, M.objects = apply_teleport, apply_mango_mutate, apply_object_shuffle
return M
