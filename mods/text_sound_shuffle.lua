-- Text and Sound Shuffle
--
-- Every text of the game shows another text, every voice line says another line,
-- if wanted in any of the languages on the disc; sound effects and music too.
--
-- Texts: a StringInfo has the pointer to its UTF-16 text at +0x20. The texts of
-- all levels in all languages (about 9000 different ones) are read once from the
-- player's own packs (<level>.bld holds <LANGUAGE>.pak) into memory of our own,
-- so nothing points into a level that is gone. A text is only replaced by one of
-- the same kind: as many numbers (@) and lines, about the same length. Button
-- pictures stay what they were. Yes, No and everything about saving stay too,
-- and the names of the level files, which the game keeps as texts as well.
--
-- Sounds: a SoundInfo points at +0x60 to a SoundDataInfo: +0x14 size and +0x18
-- place of a sound in memory, or +0x1c = the name's hash in the level's .arc;
-- +0x2c/+0x30 = how the mouth moves. The .arc has every voice in all languages.
-- Loops are only swapped with loops, or a script may wait for ever.
--
-- No file is changed. Everything is off until it is switched on in the menu.

local mod = { id = "text_sound_shuffle", name = "Text and Sound Shuffle", version = "1.0" }
local level = require("level")

local CONFIG = modloader.data_path("text_sound_shuffle.cfg")
local STRING_VT, SOUND_VT, DATA_VT = 0x4a037748, 0x4c005838, 0x4c0053f8
local LANGS = { "ENGLISH", "FRENCH", "GERMAN", "ITALIAN", "SPANISH", "DUTCH", "SWEDISH" }
local CODES = { fr = "FRENCH", de = "GERMAN", it = "ITALIAN", es = "SPANISH", nl = "DUTCH", sv = "SWEDISH",
                pl = "POLISH", cs = "CZECH", ru = "RUSSIAN" }
local PACKS = { "global", "title", "IslandFever", "Waterhole", "BraveNewWild", "RitesOfPassage", "Wooing_Gloria",
    "Prepare2Launch", "Prepare2Launch_Plane", "FixThePlane", "DutyFree", "Credits", "Dam_Busters", "ConvoyChase", "penguins",
    "penguins2", "VolcanoRave", "Golf_minigame", "golf_3holes", "golf_baggagecheck", "golf_cake", "golf_cratercrossing",
    "golf_crossedpaths", "golf_foosaBall", "golf_junkyard", "golf_lovelylumps", "golf_maze", "golf_ravenousRhinos",
    "golf_targetTree", "MartyRace", "DivingLocation_Waterhole", "DivingLocation_IslandFever", "DivingLocation_PrepareToLaunch",
    "DivingLocation_RitesOfPassage", "RoP_MusicalChairs", "Watercaves", "DrMelman", "animal_chess", "Minigame_HotDurian", "map",
    "Soccer", "HungryHippo", "Morts_Adventure", "MultiplayerTourneyFinish" }
local FILES = {}
for _, p in ipairs(PACKS) do FILES[p:lower()] = true end
-- levels that go along with their song
local SONG_LEVELS = { volcanorave = true, rop_musicalchairs = true, minigame_hotdurian = true }

local OPTIONS = { "text", "voices", "effects", "music", "languages" }
local g = {
    text = false, voices = false, effects = false, music = false, languages = true,
    status = "off",
    known = {},        -- text -> its kind, false = leave it alone
    pool = {},         -- kind -> { {address, text, language}, ... }
    old = {},          -- object -> { word, what it was, what we put there }
    packs_left = nil,  -- packs still to be read
    times = {},        -- when to look through the memory again
    level = nil,
    voice_level = nil, -- the level the voices below belong to
    donors = nil, voice_ids = nil,
    ring = nil, ring_at = 0,
}

local own = CODES[os.getenv("MAD2_LANGUAGE") or ""] or "ENGLISH"
local function log(...) modloader.log("text_sound_shuffle: " .. string.format(...)) end
local function any() return g.text or g.voices or g.effects or g.music end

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
    for _, k in ipairs(OPTIONS) do f:write(k, "=", g[k] and 1 or 0, "\n") end
    f:close()
end

-- ---- language packs (IGZ files; see tools/content/pak.py) ----

local function u32(s, o) return (string.unpack("<I4", s, o + 1)) end

-- the pack's second section and the places of its objects in it: the texts, then the voices
local function objects(d)
    if #d < 0x40 or u32(d, 0) ~= 0x49475a01 then return nil end
    local s1 = u32(d, 0x20)
    local n = u32(d, s1 + 0x0c)
    if n < 1 or n > 20000 then return nil end
    local t = {}
    for i = 0, n - 1 do t[i + 1] = s1 + u32(d, s1 + 0x1c + 4 * i) end
    return s1, t
end

local function pack_texts(d)
    local s1, obj = objects(d)
    if not s1 then return {} end
    local size, at = u32(d, obj[1] + 0x18) & 0x7fffffff, s1 + u32(d, obj[1] + 0x1c)
    local block, t, from = d:sub(at + 1, at + size), {}, 1
    while from <= #block do
        local stop = from
        while true do
            stop = block:find("\0\0", stop, true)
            if not stop or (stop - from) % 2 == 0 then break end
            stop = stop + 1
        end
        if not stop then break end
        t[#t + 1] = block:sub(from, stop - 1)
        from = stop + 2
    end
    return t
end

-- ---- texts ----

local LONG = { 3, 6, 9, 13, 18, 25, 35, 50, 80, 150 }

-- The kind of a text, or nil if it is not one to swap (numbers, only buttons, waste). Runs of button pictures count as one.
local function kind_of(raw)
    local n, letters, lines, signs, button = 0, 0, 0, {}, false
    for i = 1, #raw, 2 do
        local c = string.unpack("<I2", raw, i)
        if c == 10 then lines = lines + 1
        elseif c < 32 or (c > 0x17f and not (c >= 0x400 and c < 0x460) and not (c >= 0x2010 and c <= 0x2026)) then return nil end
        local ch = c < 128 and string.char(c) or "x"
        if ch:find("[%[%]{}<>&~^_|]") then
            if not button then signs[#signs + 1] = "B" end
            button = true
        else
            button = false
            if ch == "@" or ch == "%" or ch == "#" or ch == "$" or ch == "\\" then signs[#signs + 1] = ch
            elseif ch:find("%a") then letters = letters + 1; n = n + 1
            else n = n + 1 end
        end
    end
    if letters < 2 then return nil end
    local size = #LONG + 1
    for i, m in ipairs(LONG) do if n <= m then size = i; break end end
    return size .. "/" .. math.min(lines, 3) .. "/" .. table.concat(signs)
end

local function buttons(raw)
    local t, run = {}, nil
    for i = 1, #raw, 2 do
        local ch = raw:sub(i, i + 1)
        if ch:byte(2) == 0 and ch:find("^[%[%]{}<>&~^_|]") then
            if not run then run = i end
        elseif run then t[#t + 1] = { run, raw:sub(run, i - 1) }; run = nil end
    end
    if run then t[#t + 1] = { run, raw:sub(run) } end
    return t
end

-- text `new` with the button pictures of text `old`
local function with_buttons(new, old)
    local a, b = buttons(new), buttons(old)
    if #a == 0 or #a ~= #b then return new end
    local out, from = {}, 1
    for i, run in ipairs(a) do
        out[#out + 1] = new:sub(from, run[1] - 1)
        out[#out + 1] = b[i][2]
        from = run[1] + #run[2]
    end
    out[#out + 1] = new:sub(from)
    return table.concat(out)
end

local arena, arena_left = 0, 0
local placed = {}      -- text -> its address in our memory
local function place(raw)
    local p = placed[raw]
    if p then return p end
    local n = #raw + 2
    if arena_left < n then
        arena = mem.alloc(262144)
        arena_left = arena and 262144 or 0
        if not arena then return nil end
    end
    p = arena
    if not mem.write_bytes(p, raw .. "\0\0") then return nil end
    arena, arena_left = arena + n, arena_left - n
    placed[raw] = p
    return p
end

local function plain(raw) return (raw:gsub("(.)(.)", function(a, b) return b == "\0" and a or "?" end)) end

-- one pack a frame
local function read_next_pack()
    local name = table.remove(g.packs_left)
    if not name then
        g.packs_left = false
        modloader.read_pack()
        local n = 0
        for _, t in pairs(g.pool) do n = n + #t end
        log("%d texts to choose from", n)
        g.times = { modloader.time_ms() }
        return
    end
    local keep, list = {}, { "ENGLISH" }
    for _, l in ipairs(LANGS) do if l ~= "ENGLISH" then list[#list + 1] = l end end
    if own == "POLISH" or own == "CZECH" or own == "RUSSIAN" then list[#list + 1] = own end
    for _, lang in ipairs(list) do
        local d = modloader.read_pack(name .. ".bld", lang .. ".pak")
        for i, raw in ipairs(d and pack_texts(d) or {}) do
            if lang == "ENGLISH" then
                local s = plain(raw):lower()
                keep[i] = s == "yes" or s == "no" or s:find("sure") or s:find("overwrit") or s:find("delete") or s:find("sav") or s:find("power") or s:find("lost")
            end
            local s = plain(raw):lower()
            if keep[i] or FILES[s] or #s > 5 and s:find("_", 1, true) and s:find("^[%w_]+$") then g.known[raw] = false
            elseif g.known[raw] == nil then
                local k = kind_of(raw)
                g.known[raw] = k or false
                if k then
                    g.pool[k] = g.pool[k] or {}
                    table.insert(g.pool[k], { raw, lang })
                end
            end
        end
    end
end

local function raw_text(p)
    local s = mem.read_bytes(p, 600) or mem.read_bytes(p, 64)
    if not s then return nil end
    local e = 1
    while true do
        e = s:find("\0\0", e, true)
        if not e then return nil end
        if e % 2 == 1 then return s:sub(1, e - 1) end
        e = e + 1
    end
end

local function put(obj, word, value, old)
    if value and value ~= old and mem.write_u32(obj + word, value) then
        g.old[obj] = { word, g.old[obj] and g.old[obj][3] == old and g.old[obj][2] or old, value }
        return true
    end
end

local function shuffle_texts()
    local n, all, fit = 0, 0, {}
    -- with one language only: the texts of that language
    local function choices(k)
        if g.languages then return g.pool[k] or {} end
        if not fit[k] then
            fit[k] = {}
            for _, t in ipairs(g.pool[k] or {}) do if t[2] == own then table.insert(fit[k], t) end end
        end
        return fit[k]
    end
    for _, obj in ipairs(mem.scan_u32(STRING_VT) or {}) do
        local p = mem.read_u32(obj + 0x20)
        local was = g.old[obj]
        if p and p > 0x10000 and not (was and was[3] == p) then
            local raw = raw_text(p)
            local k = raw and g.known[raw]
            if k then
                all = all + 1
                local c = choices(k)
                local new = #c > 0 and c[math.random(#c)][1]
                if new and new ~= raw and put(obj, 0x20, place(with_buttons(new, raw)), p) then n = n + 1 end
            end
        end
    end
    return n, all
end

-- ---- sounds ----

-- the lines of this level in all languages, as far as its .arc has them
local function read_voices(name)
    if g.voice_level == name then return end
    g.voice_level, g.donors, g.voice_ids = name, {}, {}
    local have, common = modloader.pack_ids(name .. ".arc") or {}, modloader.pack_ids("global.arc") or {}
    local list = { own }
    for _, l in ipairs(LANGS) do if l ~= own then list[#list + 1] = l end end
    for _, lang in ipairs(list) do
        local d = modloader.read_pack(name .. ".bld", lang .. ".pak")
        local s1, obj
        if d then s1, obj = objects(d) end
        for i = 2, s1 and #obj or 0 do
            local o = obj[i]
            local id = o + 0x34 <= #d and u32(d, o + 0x1c) or 0
            if u32(d, o) == u32(d, obj[2]) and id ~= 0 and (have[id] or common[id]) then
                local size = u32(d, o + 0x2c)
                local mouth = size > 0x80000000 and size < 0x80010000 and d:sub(s1 + u32(d, o + 0x30) + 1, s1 + u32(d, o + 0x30) + (size & 0xffff)) or ""
                if lang == own then g.voice_ids[id] = true end
                table.insert(g.donors, { id, mouth, lang })
            end
        end
    end
    modloader.read_pack()
    log("%s: %d voice lines to choose from", name, #g.donors)
end

-- a SoundDataInfo of our own for one of these lines, made like `like`; the memory is used again after a long while
local RING = 4 * 1024 * 1024
local function voice_data(like, v)
    if not g.ring then g.ring = mem.alloc(RING) end
    if not g.ring then return nil end
    local n = (0x40 + #v[2] + 15) & ~15
    if g.ring_at + n > RING then g.ring_at = 0 end
    local p, head = g.ring + g.ring_at, mem.read_bytes(like, 0x34)
    if not head then return nil end
    g.ring_at = g.ring_at + n
    local refs = u32(head, 4) + 0x100      -- nobody gives it back
    mem.write_bytes(p, head:sub(1, 4) .. string.pack("<I4", refs) .. head:sub(9, 0x1c) .. string.pack("<I4", v[1])
        .. head:sub(0x21, 0x2c) .. string.pack("<I4I4", #v[2] | 0x80000000, #v[2] > 0 and p + 0x40 or 0) .. string.rep("\0", 12) .. v[2])
    return p
end

local function mix(t)
    for i = #t, 2, -1 do local j = math.random(i); t[i], t[j] = t[j], t[i] end
    return t
end

local function shuffle_sounds()
    local name = level.current()
    if g.voices and name then read_voices(name) end
    local groups, n = {}, { voices = 0, effects = 0, music = 0 }
    local songs = SONG_LEVELS[(name or ""):lower()]
    local donors = {}
    for _, v in ipairs(g.voices and g.donors or {}) do if g.languages or v[3] == own then donors[#donors + 1] = v end end
    for _, obj in ipairs(mem.scan_u32(SOUND_VT) or {}) do
        local flags, sd, was = mem.read_u32(obj + 0x24), mem.read_u32(obj + 0x60), g.old[obj]
        if flags and sd and sd > 0x10000 and not (was and was[3] == sd) and mem.read_u32(sd) == DATA_VT then
            local size, id, tag = mem.read_u32(sd + 0x14), mem.read_u32(sd + 0x1c), mem.read_u32(obj + 4) >> 23
            if flags & 0x500 ~= 0 then      -- the controller's rumble and speaker
            elseif flags & 2 ~= 0 and id ~= 0 and g.voices and g.voice_ids[id] and flags & 1 == 0 then
                if #donors > 0 and put(obj, 0x60, voice_data(sd, donors[math.random(#donors)]), sd) then n.voices = n.voices + 1 end
            else
                local k = flags & 2 == 0 and size ~= 0 and g.effects and "effects"
                    or flags & 3 == 3 and id ~= 0 and g.music and not songs and "music"
                if k then
                    -- only within one pack: the other one may go first
                    local key = k .. (flags & 1) .. "/" .. tag
                    groups[key] = groups[key] or { k = k }
                    table.insert(groups[key], { obj, sd })
                end
            end
        end
    end
    for _, t in pairs(groups) do
        local to = {}
        for i, s in ipairs(t) do to[i] = s[2] end
        mix(to)
        for i, s in ipairs(t) do
            if to[i] ~= s[2] and mem.write_u32(to[i] + 4, mem.read_u32(to[i] + 4) + 1) and put(s[1], 0x60, to[i], s[2]) then n[t.k] = n[t.k] + 1 end
        end
    end
    return n
end

-- ---- when ----

-- everything back as it was, as far as it is still there
local function restore()
    for obj, o in pairs(g.old) do
        local vt = mem.read_u32(obj)
        if (vt == STRING_VT or vt == SOUND_VT) and mem.read_u32(obj + o[1]) == o[3] then mem.write_u32(obj + o[1], o[2]) end
    end
    g.old = {}
end

local function apply()
    local t, all, s = 0, 0, nil
    if g.text and g.packs_left == false then t, all = shuffle_texts() end
    if g.voices or g.effects or g.music then s = shuffle_sounds() end
    if t > 0 or s and s.voices + s.effects + s.music > 0 then
        g.status = string.format("%s: %d texts, %d voices, %d effects, %d songs", level.current() or "?", t, s and s.voices or 0, s and s.effects or 0, s and s.music or 0)
        log("%s (%d texts known)", g.status, all)
    end
end

local function start()
    if g.text and g.packs_left == nil then
        g.packs_left = { table.unpack(PACKS) }
        g.status = "reading the texts of all levels ..."
    end
    g.times = { modloader.time_ms() }
end

function mod.init()
    math.randomseed(os.time(), modloader.time_ms())
    load_config()
    if any() then start() end
    -- a new level: its objects come a little later, on a slow disk much later
    modloader.on("file_open", function(path)
        if not (any() and type(path) == "string" and path:lower():sub(-4) == ".bld") then return end
        local now = modloader.time_ms()
        g.times = { now + 1500, now + 3500, now + 8000, now + 20000 }
    end)
end

function mod.on_frame()
    if not any() then return end
    if g.packs_left then read_next_pack() return end
    local t = g.times[1]
    if t and modloader.time_ms() >= t then
        table.remove(g.times, 1)
        apply()
    end
end

local LABELS = { text = "Texts", voices = "Voices", effects = "Sound effects", music = "Music", languages = "Mix all languages" }
function mod.page_render(ui)
    ui.section("Text and Sound Shuffle")
    ui.hint("Every text and every voice line becomes another one of the game. Yes, No and everything about saving stay as they are.")
    for _, k in ipairs(OPTIONS) do
        local v = ui.checkbox_row(LABELS[k], g[k])
        if v ~= g[k] then
            g[k] = v
            save_config()
            restore()
            if any() then start() else g.status = "off" end
        end
    end
    if any() and ui.button_row("Shuffle again") then restore(); start() end
    ui.label_colored("Status: " .. tostring(g.status), 0xFFB0FFB0)
end

mod.page = { title = "Text and Sound Shuffle", render = mod.page_render }
return mod
