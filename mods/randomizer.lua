-- Randomizer
--
-- Every place of the story holds another level: behind Marty's Race may be Soccer, the first level of all may be Volcano
-- Rave, and the Watering Hole itself can be anywhere. The story goes on by its places (mods/lib/route.lua), so nothing
-- can end in a dead end. Coins and monkeys change places within their level.
--
-- No file is exchanged. When a script asks for a level it gets another one (the "level_request" event), so the game's own
-- saving, Restart, Continue, the coins of a level and the loading picture are right by themselves. What was drawn belongs
-- to a saved game: save_gameN.randomizer beside it, written when the game writes that. Saved games without that file are
-- played as ever.

local mod = { id = "randomizer", name = "Randomizer", version = "1.0" }
local R = require("route")
local settings = require("settings")
local cfg = settings.load("randomizer.cfg", { on = true, seed = 0, levels = true, minigames = true, coins = true, monkeys = true, enemies = false, notice = true })

local run, pending, notice      -- the round that is played, what the level that comes needs to know, a line on the screen
local level = "title"
local arcade = false            -- Volcano Rave as a mini-game: it is not mixed, and leaving it finishes nothing
local spoiler = false
local function say(text, sub) notice = { text = text, sub = sub, long = 7000, till = modloader.time_ms() + 7000 } end
local COURSE = { ["title_master.ai"] = "title", ["pausecontroller.ai"] = "pause", ["videooptions_pc.ai"] = "pause", ["map_level_node.ai"] = "map" }

---------------------------------------------------------------- the file beside the save
local function path(slot) return modloader.save_dir() .. "/save_game" .. slot .. ".randomizer" end
local function list(t) local l = {}; for k, v in pairs(t) do if v then l[#l + 1] = k end end table.sort(l); return table.concat(l, " ") end
local function write_run(slot)
    local out = { "version=1", "seed=" .. run.seed, "levels=" .. run.levels, "coins=" .. (run.coins and 1 or 0), "monkeys=" .. (run.monkeys and 1 or 0), "enemies=" .. (run.enemies and 1 or 0),
        "done=" .. list(run.done), "seen=" .. list(run.seen), "played=" .. list(run.played), "won=" .. list(run.won), "at=" .. (run.at or "") }
    if run.fix then out[#out + 1] = "fix=" .. run.fix end
    for _, u in ipairs(R.UNITS) do out[#out + 1] = "place." .. u[1] .. "=" .. run.map[u[1]] end
    local h = {}; for k, v in pairs(run.hub or {}) do h[#h + 1] = "hub." .. k .. "=" .. v end table.sort(h)
    for _, l in ipairs(h) do out[#out + 1] = l end
    local name = path(slot); local f = io.open(name .. ".tmp", "w"); if not f then log("cannot write " .. name); return end
    f:write(table.concat(out, "\n"), "\n"); f:close(); os.remove(name); os.rename(name .. ".tmp", name)
end
local function read_run(slot)
    if slot < 0 then return nil end
    local f = io.open(path(slot), "r"); if not f then return nil end
    local t = {}; for l in f:lines() do local k, v = l:match("^([^=]+)=(.*)$"); if k then t[k] = v end end f:close()
    local r = { seed = tonumber(t.seed) or 0, levels = t.levels or "off", coins = t.coins == "1", monkeys = t.monkeys == "1", enemies = t.enemies == "1", map = {}, slot = {}, done = {}, seen = {}, played = {}, won = {}, fix = tonumber(t.fix) }
    for _, k in ipairs { "done", "seen", "played", "won" } do for w in (t[k] or ""):gmatch("%S+") do if R.KIND[w] then r[k][w] = true end end end
    for _, u in ipairs(R.UNITS) do local c = t["place." .. u[1]]; if not R.KIND[c or ""] or r.slot[c] then log("save_game" .. slot .. ".randomizer is damaged, not used"); return nil end r.map[u[1]] = c; r.slot[c] = u[1] end
    for k, v in pairs(t) do local n = k:match("^hub%.(.+)$"); if n then r.hub = r.hub or {}; r.hub[n] = math.tointeger(tonumber(v)) or 0 end end
    r.at = R.KIND[t.at or ""] and t.at or nil
    return r
end

local function begin()
    local seed = cfg.seed > 0 and cfg.seed or (os.time() * 7919 + modloader.time_ms() // 1) % 999999 + 1
    local r = R.new(seed, not cfg.levels and "off" or cfg.minigames and "all" or "kind")
    r.coins, r.monkeys, r.enemies = cfg.coins, cfg.monkeys, cfg.enemies
    if not r.checked then
        local why = r.check_info and r.check_info.why or "unknown"
        log("no guaranteed route under the current romhack policy (" .. why .. "); the new game is not randomized")
        return nil
    elseif r.fallback then
        log("a new round, seed " .. seed .. " (fixed fallback route)")
    else
        log("a new round, seed " .. seed)
    end
    return r
end

-- the achievements of the story: for what was played, not for the place it was in
local DONE = { IslandFever = "new_york_or_bust", Prepare2Launch_Plane = "airborne", BraveNewWild = "wild_in_africa", penguins2 = "hit_the_road" }
local FLAG_DONE = { ConvoyChase = "drivers_license", RitesOfPassage = "part_of_the_pride", Morts_Adventure = "log_a_rhythm", Watercaves = "expert_swimmer", Wooing_Gloria = "social_haul", VolcanoRave = "hot_footed", FixThePlane = "airborne_redux" }
local function finished(c)      -- the level that was left; its own scripts set its flag to 2 when it is won, some of them only while the next one loads
    if FLAG_DONE[c] and vars.get(R.FLAGS[c]) == 2 then
        achievements.finished(FLAG_DONE[c]); run.won[c] = true
        if run.won.VolcanoRave and run.won.Watercaves and run.won.Morts_Adventure and (vars.get("Fishing_Complete") or 0) > 0 then achievements.finished("what_a_hole") end
    end
end

---------------------------------------------------------------- the map: open is where you have been
local PLACES = { { "01_Island Fever", "IslandFever" }, { "02_PrepareToLaunch", "Prepare2Launch", "Prepare2Launch_Plane" }, { "03_ BraveNewWild", "BraveNewWild" },
    { "04_Water Hole", "Waterhole" }, { "05_RitesOfPassage", "RitesOfPassage" }, { "06_PenguinSafari", "penguins", "penguins2" }, { "07_JeepChase", "ConvoyChase" },
    { "08_WooingGloria", "Wooing_Gloria" }, { "09_Watercaves", "Watercaves" }, { "10_MortsAdventure", "Morts_Adventure" }, { "11_FixThePlane", "FixThePlane" },
    { "12_VolcanoRave", "VolcanoRave" }, { "13_DamBusters", "Dam_Busters" } }
local function map_places() for i, p in ipairs(PLACES) do vars.set(p[1], (i == 1 or run.seen[p[2]] or run.seen[p[3] or ""]) and 1 or 0) end end      -- (Madagascar's is where a round can always be taken up)
local PAIR = { Prepare2Launch = "Prepare2Launch_Plane", Prepare2Launch_Plane = "Prepare2Launch", penguins = "penguins2", penguins2 = "penguins" }      -- one place on the map for both
function mod.on_frame() if run and level:lower() == "map" then map_places() end end

---------------------------------------------------------------- doors
-- the variable the title's mini-game menu sets; the story saves and goes on only without it
local function mode(level)
    local mini = R.KIND[R.unit(level) or ""] == "mini"
    if not mini and vars.get("Minigame Launch Mode") == 1 then objects.remove("MinigameModeManager") end
    vars.set("Minigame Launch Mode", mini and 1 or 0); vars.set("Tournament Mode Active", 0); vars.set("start_point", 0)
end
local function new_game() return (vars.get("Last Loaded Level") or 0) == 0 end

local function request(to, from, script, actor)
    local by = COURSE[script:lower()]
    pending = nil
    if arcade and by ~= "title" then return end
    if by == "pause" then      -- Restart, out to the map or the title: as asked. But who quits a mini-game that has the place of a story level goes on with the story
        local c = R.unit(from); if not (run and c and R.KIND[c] == "mini" and R.KIND[run.slot[c]] == "story" and to:lower() == "title") then return end
    end
    if by == "title" then
        arcade = false
        local menu = vars.get("Minigame Launch Mode") == 1
        if menu then
            run = read_run(modloader.save_slot())
            if not run or vars.get("Tournament Mode Active") ~= 0 or (vars.get("Mad1_Mode") or 0) ~= 0 or not R.unit(to) then return end
            if R.KIND[R.unit(to)] ~= "mini" then arcade = true; return end
        elseif new_game() and R.unit(to) == "IslandFever" then
            local slot = modloader.save_slot()
            run = read_run(slot) or cfg.on and begin() or nil      -- (it has a file already: begun, but left before the game saved for the first time)
            if not run then return end
            if slot >= 0 then write_run(slot) end
        else
            run = read_run(modloader.save_slot()); if run then log("going on with the round of seed " .. run.seed) end
            return      -- it is the level that was played last already
        end
        local dest = R.enter(run, to); mode(dest); pending = { }
        return dest
    end
    if not run then return end
    if by == "map" then
        local c = R.unit(to); if not c then return end
        pending = {}
        if not run.seen[c] and run.seen[PAIR[c] or ""] then c = PAIR[c] end
        if not run.seen[c] then c = run.map.IslandFever end
        mode(c); return c
    end
    if not R.unit(from) then return end
    local dest, slot = R.leave(run, from, to)
    if R.unit(dest) == R.unit(from) and not slot then return end
    if slot and DONE[R.unit(from)] and script ~= "" then achievements.finished(DONE[R.unit(from)]) end
    mode(dest); pending = { just = slot }
    return dest
end

---------------------------------------------------------------- a level begins, none of its scripts has run
local function start(name)
    level = name
    if not run or arcade then return end
    local c, p = R.unit(level), pending; pending = nil
    if run.at and run.at ~= "Waterhole" and (c ~= run.at or p) then finished(run.at) end
    if run.at == "Waterhole" and (c ~= "Waterhole" or p) then      -- what the Watering Hole has come to
        run.hub = {}
        for _, n in pairs(R.FLAGS) do run.hub[n] = vars.get(n) end
        for _, n in ipairs(R.OTHERS) do run.hub[n] = vars.get(n) end
        if run.fix then vars.set("FixThePlane_State", run.fix); run.fix = nil end
    end
    if not c then if level:lower() ~= "title" then run.at = nil end return end
    if p then
        local v = c == "Waterhole" and R.hub_view(run, p.just) or R.level_view(run, c)
        if c == "Waterhole" then run.fix = vars.get("FixThePlane_State"); v.FixThePlane_State = run.done.FixThePlane and math.max(run.fix or 0, 1) or 0 end
        for n, x in pairs(v) do vars.set(n, x) end
        if cfg.notice then
            local s = run.slot[c]; say(R.NAME[c], s == c and "where it always was" or "in the place of " .. R.NAME[s] .. (R.KIND[c] == "mini" and R.KIND[s] == "story" and " - quit it and the story goes on" or ""))
        end
    end
    R.arrive(run, c)
    if R.KIND[c] == "mini" then return end
    -- a monkey looks like the other, so it is with the coins that they trade places; coins alone: gold where bronze was
    local what = run.monkeys and { { "Generic_Coin.ai", "MonkeyPickup.ai" } } or run.coins and { "Generic_Coin.ai" } or {}
    if run.enemies and c == "Waterhole" then what[#what + 1] = { "Crocodile.ai", "Lion_Fruit_Throwers.ai" } end
    if #what > 0 then local h = run.seed; for i = 1, #level do h = (h * 31 + level:lower():byte(i)) % 1000003 end; objects.shuffle(h, what) end
end

function mod.init()
    modloader.on("level_request", request)
    modloader.on("level_start", start)
    modloader.on("save_new", function(slot) run = nil; os.remove(path(slot)) end)      -- another game in that place
    modloader.on("save_write", function(slot) if run and level:lower() ~= "title" then write_run(slot) end end)
    modloader.on("file_delete", function(p) local n = p:match("save_game(%d)$"); if n then os.remove(path(n)) end end)
    if modloader.save_slot() >= 0 then run = read_run(modloader.save_slot()) end      -- switched on in the middle
end

function mod.on_hud(hud, w, h)
    if not notice then return end
    local left = notice.till - modloader.time_ms(); if left <= 0 then notice = nil; return end
    local f = math.min(1, left / 600, (notice.long - left) / 400); if f <= 0 then return end
    local a = math.floor(f * 255) * 0x1000000
    local w1, h1 = hud.write_size(notice.text, true); local w2, h2 = 0, 0; if notice.sub then w2, h2 = hud.write_size(notice.sub) end
    local k = h / 480; local x, y, ww = 14 * k, h * .17, math.max(w1, w2)
    hud.rect(x, y, ww + 20 * k, h1 + h2 + 14 * k, math.floor(f * 216) * 0x1000000 + 0x141C28); hud.rect(x, y, 3 * k, h1 + h2 + 14 * k, a + 0xFFD24A)
    hud.write(x + 11 * k, y + 6 * k, notice.text, a + 0xFFFFFF, true); if notice.sub then hud.write(x + 11 * k, y + 7 * k + h1, notice.sub, a + 0xC8D0DC) end
end

---------------------------------------------------------------- the page
function mod.page_render(ui)
    ui.section("New games")
    ui.hint("Every place of the story holds another level. It is drawn when a new game begins, and belongs to that saved game. Games that were saved without it stay as they are.", 50)
    cfg.on = ui.checkbox_row("Randomize new games", cfg.on)
    if cfg.on then
        cfg.seed = ui.prop_int_row("Seed (0 = another one every time)", cfg.seed, 0, 999999, 1)
        cfg.levels = ui.checkbox_row("Levels", cfg.levels)
        if cfg.levels then cfg.minigames = ui.checkbox_row("Mini-games mixed with the story", cfg.minigames) end
        cfg.coins = ui.checkbox_row("Coins change places within their level", cfg.coins or cfg.monkeys)
        if cfg.coins then cfg.monkeys = ui.checkbox_row("Monkeys and coins trade places", cfg.monkeys) else cfg.monkeys = false end
        cfg.enemies = ui.checkbox_row("Watering Hole: crocodiles and lions too", cfg.enemies)
    end
    cfg.notice = ui.checkbox_row("Tell me where I am at the start", cfg.notice)
    settings.keep(cfg)
    ui.section("This game")
    if not run then ui.hint("Not randomized."); return end
    local n, all = 0, 0; for _, u in ipairs(R.UNITS) do if u[3] == "story" then all = all + 1; if run.done[u[1]] then n = n + 1 end end end
    ui.label_wrap(string.format("Seed %d, %d of %d places of the story finished", run.seed, n, all), 24, 0xFFB0FFB0)
    ui.hint("Lost? The pause menu leads to the map, and the map to every level you have been to. From here you can also go to those that the map does not have.", 50)
    spoiler = ui.checkbox_row("Show the whole route (spoilers)", spoiler)
    for _, u in ipairs(R.UNITS) do
        local c = run.map[u[1]]
        if spoiler or run.seen[c] then
            ui.row(26, 3); ui.label(u[2]); ui.label_colored(R.NAME[c], run.done[u[1]] and 0xFFB0FFB0 or 0xFFFFFFFF)
            if run.seen[c] and u[3] == "story" and level:lower() ~= "title" then if ui.button("Go there") then pending = {}; mode(c); modloader.change_level(c) end else ui.label(run.seen[c] and "" or "not seen yet") end
        end
    end
end
mod.page = { title = "Randomizer", render = mod.page_render }
return mod
