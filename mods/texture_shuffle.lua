-- Texture Shuffle
--
-- The pictures on characters, objects and scenery change places within a level.
--
-- How the game holds them: a binding (+0x0c the slot: 0 colours, 1 bumps,
-- 2 shine, 6 baked light ...; +0x10 a texture), the texture (+0x2c its image),
-- the image (+0x08 the name of its file, +0x18 its format). Only colours are
-- mixed, and only images of one format, because the ones with holes in them
-- (leaves, hair) need to stay among themselves. The texture objects trade their
-- images, so every image still has exactly one owner when the level goes away.
--
-- Texts, menus, the numbers on the screen and button pictures are another kind
-- of object, or are left out by name. No file is changed. Everything is off
-- until it is switched on in the menu.

local mod = { id = "texture_shuffle", name = "Texture Shuffle", version = "1.0" }

local CONFIG = modloader.data_path("texture_shuffle.cfg")
local BIND_VT, TEXTURE_VT, IMAGE_VT = 0x2802add4, 0x2802ad64, 0x220be02c
local LEAVE = { "globaltextures", "/shaders/", "/fonts/", "/sprites/", "/particles/", "buttonicons", "/ui_", "backbuffer" }

local OPTIONS = { "scenery", "models", "mix" }
local g = {
    scenery = false, models = false, mix = false,
    status = "off",
    old = {},       -- texture -> { the image it had, the one it has now }
    times = {},     -- when to look through the memory again
    level = nil,    -- the level that is loaded, for the status
}

local u32 = mem.read_u32
local function log(...) modloader.log("texture_shuffle: " .. string.format(...)) end
local function any() return g.scenery or g.models end

local function load_config()
    local f = io.open(CONFIG, "r")
    if not f then return end
    local s = f:read("*a")
    f:close()
    for _, k in ipairs(OPTIONS) do
        local v = s:match(k .. "%s*=%s*(%d)")
        if v then g[k] = v ~= "0" end
    end
end

local function save_config()
    local f = io.open(CONFIG, "w")
    if not f then return end
    for _, k in ipairs(OPTIONS) do f:write(k, "=", (g.kept or g)[k] and 1 or 0, "\n") end
    f:close()
end

local function name_of(image)
    local p = u32(image + 8)
    local s = p and p > 0x10000 and (mem.read_bytes(p, 200) or mem.read_bytes(p, 64))
    return s and s:match("^[^\0]*"):lower():gsub("\\", "/") or ""
end

-- "scenery", "models" or nil = leave it alone
local function kind_of(image)
    local n = name_of(image)
    if n == "" then return nil end
    for _, w in ipairs(LEAVE) do if n:find(w, 1, true) then return nil end end
    return n:find("/models/", 1, true) and "models" or n:find("/levels/", 1, true) and "scenery" or nil
end

-- the textures that are only used for colours
local function colour_textures()
    local only = {}
    for _, b in ipairs(mem.scan_u32(BIND_VT) or {}) do
        local t, slot = u32(b + 0x10), u32(b + 0x0c)
        if t and slot and t > 0x10000 and u32(t) == TEXTURE_VT then
            if slot & 0xffff ~= 0 then only[t] = false
            elseif only[t] == nil then only[t] = true end
        end
    end
    local list = {}
    for t, yes in pairs(only) do if yes then list[#list + 1] = t end end
    table.sort(list)
    return list
end

local function shuffle()
    local groups, n = {}, 0
    local list = colour_textures()
    for t, o in pairs(g.old) do      -- gone with their level
        if u32(t) ~= TEXTURE_VT or u32(t + 0x2c) ~= o[2] then g.old[t] = nil end
    end
    for _, t in ipairs(list) do
        local image = u32(t + 0x2c)
        if not g.old[t] and image and image > 0x10000 and u32(image) == IMAGE_VT then
            local kind = kind_of(image)
            if kind and g[kind] then
                -- of one file only: the other one may go first
                local key = string.format("%s/%x/%x/%x", g.mix and "all" or kind, u32(image + 0x18), u32(image + 4) >> 23, u32(t + 4) >> 23)
                groups[key] = groups[key] or {}
                table.insert(groups[key], t)
            end
        end
    end
    for _, ts in pairs(groups) do
        local images = {}
        for i, t in ipairs(ts) do images[i] = u32(t + 0x2c) end
        -- one round trip through all of them in random order: none keeps its own
        for i = #images, 2, -1 do
            local j = math.random(i - 1)
            images[i], images[j] = images[j], images[i]
        end
        if #ts > 1 then
            for i, t in ipairs(ts) do
                g.old[t] = { u32(t + 0x2c), images[i] }
                mem.write_u32(t + 0x2c, images[i])
                n = n + 1
            end
        end
    end
    return n, #list
end

-- everything back as it was, as far as it is still there
local function restore()
    for t, o in pairs(g.old) do
        if u32(t) == TEXTURE_VT and u32(t + 0x2c) == o[2] then mem.write_u32(t + 0x2c, o[1]) end
    end
    g.old = {}
end

local function apply()
    local t = modloader.time_ms()
    local n, all = shuffle()
    if n > 0 then
        g.total = (g.total or 0) + n
        g.status = string.format("%s: %d pictures have changed places", g.level or "this level", g.total)
        log("%s (%d new, %d in the level, %d ms)", g.status, n, all, modloader.time_ms() - t)
    end
    return n
end

function mod.init()
    math.randomseed(os.time(), modloader.time_ms())
    load_config()
    require("effects").dealers.textures = { mod = mod, ready = any, deal = function() restore(); g.total, g.times = 0, { modloader.time_ms() } end }
    if any() then g.times = { modloader.time_ms() } end
    -- a new level: its objects come a little later, on a slow disk much later
    modloader.on("file_open", function(path)
        if type(path) ~= "string" then return end
        local level = path:match("([^/\\]+)%.[bB][lL][dD]$")
        if not level or level:lower() == "global" then return end
        g.level, g.total = level, 0
        restore()      -- the next level's objects may come to lie exactly where these are, and would pass for them
        if any() then
            local now = modloader.time_ms()
            g.times = { now + 1200, now + 2500, now + 6000, now + 15000 }
        end
    end)
end

function mod.on_frame()
    local t = g.times[1]
    if t and any() and modloader.time_ms() >= t then
        table.remove(g.times, 1)
        -- looking through the memory takes a moment: not again in the middle of the game once all of it was there
        if apply() == 0 and (g.total or 0) > 0 then g.times = {} end
    end
end

-- For the Chaos Mode: everything shuffled for a while, whatever is set here; nothing is saved.
function mod.for_a_while(on)
    if on and not g.kept then
        g.kept = {}
        for _, k in ipairs(OPTIONS) do g.kept[k] = g[k] end
        g.scenery, g.models = true, true
    elseif not on and g.kept then
        for k, v in pairs(g.kept) do g[k] = v end
        g.kept = nil
    end
    restore()
    g.total, g.times = 0, any() and { modloader.time_ms() } or {}
end

-- A copy that only the Chaos Mode uses: what is set for the mod itself is not meant for it.
function mod.hosted()
    for _, k in ipairs(OPTIONS) do g[k] = false end
    g.times = {}
end

function mod.on_unload()
    local d = require("effects").dealers
    if d.textures and d.textures.mod == mod then d.textures = nil end
    restore()
end

local LABELS = { scenery = "Scenery", models = "Characters and objects", mix = "Mix the two with each other" }
function mod.page_render(ui)
    ui.section("Texture Shuffle")
    ui.hint("The pictures on things change places, anew in every level. Menus, texts and what is shown on the screen stay as they are.")
    for _, k in ipairs(OPTIONS) do
        local v = ui.checkbox_row(LABELS[k], g[k])
        if v ~= g[k] then
            g[k] = v
            if g.kept then g.kept[k] = v end
            save_config()
            restore()
            g.total, g.status = 0, any() and "waiting for a level" or "off"
            if any() then g.times = { modloader.time_ms() } end
        end
    end
    if any() and ui.button_row("Shuffle again") then
        restore()
        g.total, g.times = 0, { modloader.time_ms() }
    end
    ui.label_colored("Status: " .. tostring(g.status), 0xFFB0FFB0)
end

mod.page = { title = "Texture Shuffle", render = mod.page_render }
return mod
