-- Monkey Name Randomizer
--
-- The Monkey Gallery in Duty Free shows all 100 collectible monkeys. Their
-- names live in global.bld as the StringInfos Name000..Name099 inside the
-- "Monkey Names" / "MonkeyGallery_JustStringNames.lvl" ScriptSets; the actual
-- UTF-16 display text is loaded into each StringInfo's +0x20 (_unicodeText)
-- pointer at runtime. This mod locates the "Monkey Names" ScriptSet in guest
-- memory and shuffles the 100 text pointers, so every monkey gets a random
-- name from the game's own name list. It works whether the game looks names
-- up through the ScriptSet list or directly through Name000..Name099, and it
-- touches only memory owned by the mod loader (no files are modified).
--
-- More names: mods/assets/monkey_names.txt, one per line. Each monkey gets a
-- name drawn from the game's list and that one together, none twice.
--
-- Scramble once automatically when a level loads; use the menu page to
-- enable/disable or reshuffle immediately.

local mod = { id = "monkey_name_randomizer", name = "Monkey Name Randomizer", version = "1.1" }

local CONFIG_PATH = modloader.data_path("monkey_name_randomizer.cfg")
local EXTRA_PATH = modloader.mods_dir() .. "/assets/monkey_names.txt"
local g = {
    enabled = true,
    extra = true,           -- use the names in EXTRA_PATH too
    extra_ptrs = nil,       -- their texts in the game's memory, made once
    own_ptrs = nil,         -- the game's own texts, as they were
    applied = false,
    seed = nil,
    status = "waiting for global.bld...",
    attempts = 0,
    next_try_ms = 0,
}

local function log(fmt, ...)
    modloader.log(string.format(fmt, ...))
end

local function load_config()
    local f = io.open(CONFIG_PATH, "r")
    if not f then return end
    local s = f:read("*a")
    f:close()
    if s:match("enabled%s*=%s*0") then g.enabled = false end
    if s:match("extra%s*=%s*0") then g.extra = false end
end

local function save_config()
    local f = io.open(CONFIG_PATH, "w")
    if not f then return end
    f:write(string.format("enabled=%d\nextra=%d\n", g.enabled and 1 or 0, g.extra and 1 or 0))
    f:close()
end

-- Find a u32 pointer equal to target in guest memory. Uses the Lua mem API's
-- scan_u32 which understands readable regions and skips gaps.
local function find_pointer_to(target)
    local hits = mem.scan_u32(target)
    if not hits or #hits == 0 then return nil end
    -- Prefer a pointer whose containing object has a valid ScriptSet list.
    for _, p in ipairs(hits) do
        local obj = p - 8
        local list_obj = mem.read_u32(obj + 0x20)
        if list_obj and list_obj >= 0x10000 then
            local count = mem.read_u32(list_obj + 8)
            if count == 100 then
                return p, obj, list_obj
            end
        end
    end
    return hits[1], hits[1] - 8, nil
end

local function collect_stringinfo_objects()
    -- Locate the string "Monkey Names" (in the engine string pool): that is
    -- the ScriptSet name at offset +8 of its object.
    local name_addr = mem.find_bytes("Monkey Names\0")
    if not name_addr then return nil end
    local ptr, set_obj, list_obj = find_pointer_to(name_addr)
    if not ptr then return nil end
    list_obj = list_obj or mem.read_u32(set_obj + 0x20)
    if not list_obj or list_obj < 0x10000 then return nil end
    local count = mem.read_u32(list_obj + 8)
    local capacity = mem.read_u32(list_obj + 12)
    -- Runtime ScriptGroupStack lay out: +8 count, +0xc capacity, +0x14 data.
    local data = mem.read_u32(list_obj + 0x14)
    -- 100 names in the original game, 101 with Pietro
    if not count or count < 2 or count > 512 or not data or data < 0x10000 then return nil end
    local objs = {}
    for i = 0, count - 1 do
        local obj = mem.read_u32(data + i * 4)
        if not obj or obj < 0x10000 then return nil end
        local text_ptr = mem.read_u32(obj + 0x20)
        if not text_ptr or text_ptr < 0x10000 then return nil end
        local name = mem.read_wstring(text_ptr, 64)
        if not name or #name == 0 then return nil end
        objs[i + 1] = { obj = obj, text_ptr = text_ptr, name = name }
    end
    return objs, set_obj, data
end

local function shuffle(t, rng)
    for i = #t, 2, -1 do
        local j = rng(i)
        t[i], t[j] = t[j], t[i]
    end
end

-- A name as the game wants it: UTF-16 with a closing zero, in its own memory.
local function put_name(name)
    local units = {}
    local ok = pcall(function()
        for _, c in utf8.codes(name) do
            if c < 0x10000 then units[#units + 1] = c end
        end
    end)
    if not ok or #units == 0 or #units > 60 then return nil end
    local p = mem.alloc(2 * #units + 2)
    if not p then return nil end
    for i, c in ipairs(units) do mem.write_u16(p + 2 * (i - 1), c) end
    mem.write_u16(p + 2 * #units, 0)
    return p
end

local function extra_names()
    if g.extra_ptrs then return g.extra_ptrs end
    g.extra_ptrs = {}
    local f = io.open(EXTRA_PATH, "r")
    if not f then return g.extra_ptrs end
    for line in f:lines() do
        local name = line:gsub("^%s+", ""):gsub("%s+$", "")
        local p = name ~= "" and put_name(name)
        if p then g.extra_ptrs[#g.extra_ptrs + 1] = p end
    end
    f:close()
    log("monkey_name_randomizer: %d more names", #g.extra_ptrs)
    return g.extra_ptrs
end

local function apply_randomization(reason)
    if not g.enabled then
        g.status = "disabled"
        return false
    end
    local objs, set_obj, data = collect_stringinfo_objects()
    if not objs then
        g.status = "waiting for global.bld..."
        return false
    end
    local ptrs = {}
    local names = {}
    for i = 1, #objs do
        ptrs[i] = objs[i].text_ptr
        names[i] = objs[i].name
    end
    if g.own_ptrs and #g.own_ptrs == #objs then ptrs = { table.unpack(g.own_ptrs) } else g.own_ptrs = { table.unpack(ptrs) } end
    if g.extra then for _, p in ipairs(extra_names()) do ptrs[#ptrs + 1] = p end end
    math.randomseed(os.time(), modloader.time_ms(), #objs)
    shuffle(ptrs, function(n) return math.random(1, n) end)
    local changed = 0
    for i = 1, #objs do
        if mem.write_u32(objs[i].obj + 0x20, ptrs[i]) then
            if ptrs[i] ~= objs[i].text_ptr then changed = changed + 1 end
        end
    end
    g.applied = true
    g.seed = os.time()
    g.status = string.format("randomized %d names", changed)
    local sample = {}
    for i = 1, math.min(5, #objs) do
        local new_name = mem.read_wstring(mem.read_u32(objs[i].obj + 0x20), 64) or "?"
        sample[#sample + 1] = string.format("%s->%s", names[i], new_name)
    end
    log("monkey_name_randomizer: applied (%s) set=0x%08x data=0x%08x, %d changed; %s",
        reason or "auto", set_obj or 0, data or 0, changed, table.concat(sample, ", "))
    return changed > 0
end

function mod.init()
    load_config()
    log("monkey_name_randomizer: init enabled=%s", tostring(g.enabled))
end

function mod.on_frame(dt)
    if not g.enabled or g.applied then return end
    local now = modloader.time_ms()
    if now < g.next_try_ms then return end
    -- a try reads all of the game's memory (0.15 s): wait longer after each miss, then stop
    g.attempts = g.attempts + 1
    if g.attempts > 6 then
        g.next_try_ms = math.huge
        g.status = "Monkey Names set not found"
        return
    end
    g.next_try_ms = now + 1000 * 2 ^ g.attempts
    apply_randomization("auto")
end

function mod.page_render(ui)
    ui.section("Monkey Name Randomizer")
    ui.hint("Randomizes the Monkey Gallery names in Duty Free from the game's own names and the ones in mods/assets/monkey_names.txt. "
        .. "No files are modified; toggling this off does not restore names until the next game launch.")
    local en = ui.checkbox_row("Enabled", g.enabled)
    if en ~= g.enabled then
        g.enabled = en
        save_config()
        if en then g.applied = false; g.next_try_ms = 0; g.attempts = 0 end
        g.status = en and "enabled; waiting" or "disabled"
    end
    local ex = ui.checkbox_row("More names (monkey_names.txt)", g.extra)
    if ex ~= g.extra then g.extra = ex; save_config() end
    if ui.button_row("Reshuffle Monkey Names Now") then
        g.enabled = true
        save_config()
        g.applied = false
        g.attempts = 0
        g.next_try_ms = 0
        apply_randomization("menu")
    end
    ui.label_colored("Status: " .. tostring(g.status), 0xFFB0FFB0)
    if g.seed then ui.label("Seed/time: " .. tostring(g.seed)) end
end

mod.page = { title = "Monkey Names", render = mod.page_render }
return mod
