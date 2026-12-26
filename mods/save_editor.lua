-- Save Editor (recomp Lua mod).
-- Port of mad2debugmenu's Save Editor tab: edits save_game0..9 cheats,
-- story-progress flags and coin economy in place (PC little-endian or Wii
-- big-endian), recomputes the CRC32 footer and writes the file back.

local mod = { id = "save_editor", name = "Save Editor", version = "1.0" }

local SAVE_SIZE = 13568
local SAVE_CHEATS = {
    { "Super Mangos", 0x128 }, { "Head of the Game", 0x12c }, { "Infinite Sprint", 0x130 },
    { "Penguin Projectile", 0x134 }, { "Unlock Levels", 0x138 }, { "Buddy Pointer", 0x140 },
    { "Debug Mode", 0x144 }, { "Fast Mango", 0x148 }, { "Giant Frogs", 0x14c },
    { "Super Butt Bounce", 0x150 }, { "Pepper at Will", 0x154 }, { "Swim Backwards", 0x158 },
    { "Invulnerable Alex", 0x15c }, { "Invulnerable Gloria", 0x160 }, { "Invulnerable Marty", 0x164 },
    { "Invis New York", 0x168 }, { "Golf Bonus Hole", 0x28c }, { "Stop Ball", 0x2a0 },
}
local MONKEY_BYTES = {
    { 0x30, 1 }, { 0x48, 1 }, { 0x58, 1 }, { 0x68, 2 }, { 0x80, 1 }, { 0xA8, 1 }, { 0x3A0, 1 }, { 0x3A4, 1 },
}
local LEVEL_COINS = {
    { "IslandFever", 0x16C, 100 }, { "Prepare2Launch", 0x170, 15 }, { "BraveNewWild", 0x174, 100 },
    { "Waterhole", 0x178, 120 }, { "penguins", 0x17C, 85 }, { "FixThePlane", 0x180, 300 },
    { "RitesOfPassage", 0x184, 100 }, { "ConvoyChase", 0x188, 100 }, { "Wooing_Gloria", 0x18C, 100 },
    { "VolcanoRave", 0x190, 100 }, { "Morts_Adventure", 0x194, 100 }, { "Dam_Busters", 0x198, 100 },
    { "Unknown0x19C", 0x19C, 0 }, { "Watercaves", 0x1A0, 100 }, { "DrMelman", 0x1A4, 52 },
    { "MartyRace", 0x1A8, 28 }, { "penguins2", 0x1AC, 15 }, { "Prepare2Launch_Plane", 0x1B0, 85 },
}
local PC_GAP_OFFSET, PC_GAP_SIZE = 0x120, 8

local state = { dir = "", slot = nil, data = nil, is_wii = false, failed = false }

local function rd_u32(data, off, is_wii)
    local b1, b2, b3, b4 = string.byte(data, off + 1, off + 4)
    if not b1 then return 0 end
    if is_wii then return b1 * 16777216 + b2 * 65536 + b3 * 256 + b4 end
    return b4 * 16777216 + b3 * 65536 + b2 * 256 + b1
end

local function wr_u32(data, off, val, is_wii)
    val = val % 4294967296
    local b1, b2, b3, b4
    if is_wii then
        b1 = math.floor(val / 16777216) % 256
        b2 = math.floor(val / 65536) % 256
        b3 = math.floor(val / 256) % 256
        b4 = val % 256
    else
        b1 = val % 256
        b2 = math.floor(val / 256) % 256
        b3 = math.floor(val / 65536) % 256
        b4 = math.floor(val / 16777216) % 256
    end
    return data:sub(1, off) .. string.char(b1, b2, b3, b4) .. data:sub(off + 5)
end

local function wr_byte(data, off, val)
    return data:sub(1, off) .. string.char(val % 256) .. data:sub(off + 2)
end

local function save_path(slot)
    return state.dir .. "/" .. slot
end

local function commit(data, what)
    local crc = modloader.crc32(data:sub(1, #data - 4))
    local checksum = (~crc) & 0xFFFFFFFF
    data = wr_u32(data, #data - 4, checksum, state.is_wii)
    state.data = data
    if not state.slot then return data end
    local f, err = io.open(save_path(state.slot), "wb")
    if not f then
        log("save commit failed for " .. save_path(state.slot) .. ": " .. tostring(err))
        return data
    end
    f:write(data)
    f:close()
    log(string.format("save editor committed %s (%s)", state.slot, what))
    return data
end

local function load_slot(slot)
    state.slot = slot
    state.data = nil
    state.failed = false
    local f = io.open(save_path(slot), "rb")
    if not f then state.failed = true; return end
    local data = f:read("*a")
    f:close()
    if not data or #data < SAVE_SIZE then state.failed = true; return end
    state.data = data
    state.is_wii = (#data >= 0x14 and rd_u32(data, 0x10, true) == 17 and rd_u32(data, 0x10, false) ~= 17)
    log(string.format("save editor loaded %s (%d bytes, %s)", slot, #data,
        state.is_wii and "Wii/big-endian" or "PC/little-endian"))
end

local function list_slots()
    local out = {}
    for i = 0, 9 do
        local name = "save_game" .. i
        local f = io.open(save_path(name), "rb")
        if f then f:close(); out[#out + 1] = name end
    end
    return out
end

local function file_offset(pc_offset, is_wii)
    if is_wii and pc_offset >= PC_GAP_OFFSET + PC_GAP_SIZE then return pc_offset - PC_GAP_SIZE end
    return pc_offset
end

local function apply_u32(off, val, what)
    state.data = commit(wr_u32(state.data, off, val, state.is_wii), what)
end

local function apply_byte(off, val, what)
    state.data = commit(wr_byte(state.data, off, val), what)
end

function mod.init()
    state.dir = modloader.save_dir()
end

function mod.page_render(ui)
    state.dir = modloader.save_dir()
    ui.section("Save Editor (edits the save file on disk directly)")
    local slots = list_slots()
    if #slots == 0 then
        ui.hint("No save_game<N> files found under " .. state.dir .. " yet.", 58)
        return
    end
    for i = 1, #slots, 4 do
        local cols = math.min(4, #slots - i + 1)
        ui.row(24, cols)
        for j = i, i + cols - 1 do
            if slots[j] == state.slot then
                ui.label_colored(slots[j], 0xFFFFD75A)
            else
                if ui.button(slots[j]) then load_slot(slots[j]) end
            end
        end
    end
    ui.space(6)
    if not state.slot then
        ui.row(22, 1); ui.label("Pick a save slot above.")
        return
    end
    if state.failed or not state.data then
        ui.hint("Failed to load that save file (wrong size, or not a Madagascar 2 save).", 34)
        return
    end
    ui.row(18, 1)
    ui.label(string.format("%s -- %s", state.slot, state.is_wii and "Wii (big-endian)" or "PC (little-endian)"))
    ui.hint("0 = Lock, 1 = Unlock, 2 = Enable. Game saves may overwrite this file later.", 34)

    for _, c in ipairs(SAVE_CHEATS) do
        local off = file_offset(c[2], state.is_wii)
        local val = rd_u32(state.data, off, state.is_wii)
        local newv = ui.prop_int_row(c[1], val, 0, 2, 1)
        if newv ~= val then apply_u32(off, newv, string.format("%s = %d", c[1], newv)) end
    end

    ui.space(6)
    ui.section("Story Progress")
    local climb = state.data:byte(0x70 + 1) ~= 0
    local newc = ui.checkbox_row("Climb Ability", climb)
    if newc ~= climb then apply_byte(0x70, newc and 1 or 0, "climb ability") end

    local monkey = rd_u32(state.data, 0x18, state.is_wii) == 0
    local newm = ui.checkbox_row("Monkey Collectibles", monkey)
    if newm ~= monkey then
        local d = state.data
        if newm then
            d = wr_u32(d, 0x18, 0, state.is_wii)
            for _, f in ipairs(MONKEY_BYTES) do d = wr_byte(d, f[1], f[2]) end
        else
            d = wr_u32(d, 0x18, 0xFFFFFFFF, state.is_wii)
            for _, f in ipairs(MONKEY_BYTES) do d = wr_byte(d, f[1], 0) end
        end
        state.data = commit(d, "monkey collectibles")
    end

    ui.space(6)
    ui.section("Coin Economy")
    ui.hint("Shop total = (sum of every level's coins below) - Amount Spent.", 34)
    local spent = rd_u32(state.data, 0, state.is_wii)
    local new_spent = ui.prop_int_row("Amount Spent", spent, 0, 999999, 10)
    if new_spent ~= spent then apply_u32(0, new_spent, "amount spent = " .. new_spent) end
    for _, lc in ipairs(LEVEL_COINS) do
        local val = rd_u32(state.data, lc[2], state.is_wii)
        local maxc = lc[3] > 0 and lc[3] or 999
        local newv = ui.prop_int_row(lc[1], val, 0, maxc, 1)
        if newv ~= val then apply_u32(lc[2], newv, string.format("%s coins = %d", lc[1], newv)) end
    end
end

mod.page = { title = "Save Editor", render = mod.page_render }
return mod
