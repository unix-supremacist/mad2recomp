-- The route of the randomizer: which level is in which place of the story.
--
-- The story keeps its shape. Its places ("slots") follow each other as in the original game: Madagascar, both parts
-- of the plane, Welcome to Africa, the Watering Hole with its side trips, the repaired plane, the dam. Only what waits in
-- each place is different. Whoever leaves the level in the slot of Marty's Race has finished Marty's Race as far as the
-- story goes on, so no level can block the way, wherever it is: a mini-game cannot, and the Watering Hole itself cannot.
--
-- Pure logic, no game needed (tools/test/route_test.lua plays thousands of rounds of it).

local R = {}

-- slot, name for the player, kind. The order of the story comes first, then the mini-game menu's.
R.UNITS = {
    { "IslandFever", "In Madagascar", "story" }, { "Prepare2Launch", "Prepare to Launch", "story" },
    { "Prepare2Launch_Plane", "Prepare to Launch: The Plane", "story" }, { "BraveNewWild", "Welcome to Africa", "story" },
    { "Waterhole", "The Watering Hole", "story" }, { "MartyRace", "Marty's Race", "story" },
    { "DrMelman", "Melman's Clinic", "story" }, { "RitesOfPassage", "Rites of Passage", "story" },
    { "penguins", "Penguin Caper", "story" }, { "penguins2", "Penguin Getaway", "story" },
    { "ConvoyChase", "Convoy Chase", "story" }, { "Watercaves", "Water Caves", "story" },
    { "Wooing_Gloria", "Wooing Gloria", "story" }, { "Morts_Adventure", "Mort's Adventure", "story" },
    { "VolcanoRave", "Volcano Rave", "story" }, { "FixThePlane", "Fix The Plane", "story" },
    { "Dam_Busters", "Dam Busters", "story" },
    { "animal_chess", "Jungle Chess", "mini" }, { "Card_Match_Game", "Monkey Match", "mini" },
    { "Minigame_Diving_Location_Menu", "Diving", "mini" }, { "Golf_minigame", "Mini Golf", "mini" },
    { "Minigame_HotDurian", "Hot Durian", "mini" }, { "HungryHippo", "Juicy Juicy", "mini" },
    { "RoP_MusicalChairs", "Musical Chairs", "mini" }, { "Soccer", "Soccer", "mini" },
}
R.KIND, R.NAME, R.ID = {}, {}, {}
for _, u in ipairs(R.UNITS) do R.KIND[u[1]], R.NAME[u[1]], R.ID[u[1]:lower()] = u[3], u[2], u[1] end
for _, l in ipairs { "3holes", "baggagecheck", "cratercrossing", "crossedpaths", "foosaBall", "ravenousRhinos", "junkyard", "maze", "lovelylumps", "cake", "targetTree" } do
    R.ID["golf_" .. l:lower()] = "Golf_minigame"
end
for _, l in ipairs { "islandfever", "preparetolaunch", "ritesofpassage", "waterhole" } do R.ID["divinglocation_" .. l] = "Minigame_Diving_Location_Menu" end
-- the level or course a level's file belongs to; nil: none of ours (title, map, Duty Free, credits)
function R.unit(level) return R.ID[(level or ""):lower()] end

-- what comes after a slot; "hub" = back to the Watering Hole
local NEXT = { IslandFever = "Prepare2Launch", Prepare2Launch = "Prepare2Launch_Plane", Prepare2Launch_Plane = "BraveNewWild",
    penguins = "penguins2", penguins2 = "ConvoyChase", Watercaves = "Wooing_Gloria", Dam_Busters = "end" }
local CHAIN = { "IslandFever", "Prepare2Launch", "Prepare2Launch_Plane", "BraveNewWild" }
-- as long as the Watering Hole has not turned up, its side trips come one after the other
local SIDE = { "MartyRace", "DrMelman", "RitesOfPassage", "penguins", "penguins2", "ConvoyChase", "Watercaves", "Wooing_Gloria", "Morts_Adventure", "VolcanoRave", "FixThePlane" }

local function rng(seed)      -- the same numbers in every Lua and on every machine
    local x = (seed * 2654435761 + 1) % 4294967296
    return function(n) x = (x * 1664525 + 1013904223) % 4294967296; return (x // 256) % n + 1 end
end
local function shuffle(list, r) for i = #list, 2, -1 do local j = r(i); list[i], list[j] = list[j], list[i] end return list end

R.MONKEYS = { DrMelman = 2, BraveNewWild = 15, ConvoyChase = 10, RitesOfPassage = 15, VolcanoRave = 5, Watercaves = 10, Waterhole = 25, Wooing_Gloria = 15, MartyRace = 3 }
R.BASE_GATE = 60

-- Romhack hook: the loader/host owns the monkey-gate policy and passes the already-capped effective
-- threshold (default 60) plus the extra monkeys each level has. Sets nil / no extras restores vanilla.
R.MONKEY_POLICY = nil
function R.set_monkey_policy(policy)
    if not policy then R.MONKEY_POLICY = nil; return end
    local extras = {}
    for level, n in pairs(policy.extra_monkeys or {}) do
        local unit = R.unit(level)
        n = math.max(0, math.floor(tonumber(n) or 0))
        if unit and n > 0 then extras[unit] = (extras[unit] or 0) + n end
    end
    R.MONKEY_POLICY = { threshold = math.max(1, math.floor(tonumber(policy.threshold) or R.BASE_GATE)), extras = extras }
end
function R.gate_threshold() return R.MONKEY_POLICY and R.MONKEY_POLICY.threshold or R.BASE_GATE end
function R.monkeys(level)
    local unit = R.unit(level) or level
    local n = R.MONKEYS[unit] or 0
    if R.MONKEY_POLICY then n = n + (R.MONKEY_POLICY.extras[unit] or 0) end
    return n
end

-- The only door to the dam is inside Fix the Plane, and opens with 60 monkeys: both that level and the Watering Hole have to be met on the
-- way there, and enough monkeys (75 of the 100, so that nobody has to find them all). The title's menu is never needed for the story.
-- With the romhack gate active the same 15-monkey margin above the effective threshold is kept.
local function fits(map)
    local monkeys = 0; for slot, level in pairs(map) do if R.KIND[slot] == "story" and slot ~= "Dam_Busters" then monkeys = monkeys + R.monkeys(level) end end
    if monkeys < R.gate_threshold() + (75 - R.BASE_GATE) then return false end
    if map.Dam_Busters == "FixThePlane" or map.Dam_Busters == "Waterhole" then return false end
    for slot, level in pairs(map) do if R.KIND[slot] == "mini" and (level == "FixThePlane" or level == "Waterhole") then return false end end
    return true
end

-- levels: "all" = everything anywhere, "kind" = levels of the story among themselves and mini-games among themselves, "off"
function R.new(seed, levels)
    local run = { seed = seed, levels = levels, map = {}, done = {}, seen = {}, played = {}, won = {}, slot = {} }
    local r = rng(seed)
    for try = 1, 1000 do
        for _, kinds in ipairs(levels == "all" and { { "story", "mini" } } or { { "story" }, { "mini" } }) do
            local slots, content = {}, {}
            for _, u in ipairs(R.UNITS) do for _, k in ipairs(kinds) do if u[3] == k then slots[#slots + 1] = u[1]; content[#content + 1] = u[1] end end end
            if levels ~= "off" then shuffle(content, r) end
            for i, s in ipairs(slots) do run.map[s] = content[i] end
        end
        if fits(run.map) then break end
    end
    for s, c in pairs(run.map) do run.slot[c] = s end
    return run
end

local function hub(run)
    if run.done.BraveNewWild and not run.done.Waterhole and run.map.Waterhole ~= "Waterhole" then return run.map.Waterhole end
    if run.seen.Waterhole then return "Waterhole" end
    if not run.done.Waterhole then return run.map.Waterhole end
    for _, s in ipairs(SIDE) do if not run.done[s] then return run.map[s] end end
    return "map"
end

-- where the level in this slot leads
local function after(run, slot)
    if R.KIND[slot] == "mini" then return R.KIND[run.map[slot]] == "mini" and "title" or "map" end
    local n = NEXT[slot]
    if n == "end" then return "Credits" end
    if n and not (slot == "Watercaves" and run.done[n]) then return run.map[n] end
    return hub(run)
end
-- The Watering Hole's way back to Brave New Wild leads on from wherever the Watering Hole is: first to what of the beginning is still missing,
-- then to what follows its own slot (Penguin Caper, Getaway, Convoy Chase are one behind the other), and only then to Brave New Wild.
local function onward(run)
    for _, s in ipairs(CHAIN) do if not run.done[s] and run.map[s] ~= "Waterhole" then return run.map[s] end end
    if not run.done.Waterhole and run.map.Waterhole ~= "Waterhole" then return run.map.Waterhole end
    local s = NEXT[run.slot.Waterhole]
    while s and s ~= "end" do if not run.done[s] then return run.map[s] end s = NEXT[s] end
    return run.map.BraveNewWild
end

-- A level's script asks for `to`; `here` = the level it is in. Gives the level to go to, and the slot that was finished by leaving (or nil).
function R.leave(run, here, to)
    local c, t = R.unit(here), R.unit(to)
    if not c or t == c then return to end      -- within a golf course, or the same level again
    local slot = run.slot[c]
    if c == "Minigame_Diving_Location_Menu" and t then return to end
    if c == "Waterhole" then
        if not t then return to end
        run.done[slot] = true
        if t == "BraveNewWild" then return onward(run), slot end
        local dest = run.map[t]
        if dest == "Waterhole" then run.done[t] = true; return dest, t end      -- this door leads back here: that much is done
        return dest, slot
    end
    run.done[slot], run.played[c] = true, true
    if c == "FixThePlane" and t == "Dam_Busters" then return run.map.Dam_Busters, slot end
    return after(run, slot), slot
end
-- a mini-game is chosen in the title's menu, or a new game begins there
function R.enter(run, to) local t = R.unit(to); return t and run.map[t] or to end
function R.arrive(run, level) local c = R.unit(level); if c then run.seen[c] = true; run.at = c end end

-- What the Watering Hole gets to see: its scripts know the story by the variables "..._Complete" (0 no, 1 yes, 2 just now: the
-- player comes from there) and Progression_Stage. They belong to the slots there; everywhere else to the levels.
R.FLAGS = { BraveNewWild = "Wilds_Complete", MartyRace = "MartyRace_Complete", DrMelman = "Dr_Melman_Complete", RitesOfPassage = "Rites_Complete",
    ConvoyChase = "Jeep_Complete", FixThePlane = "Repair_Complete", Watercaves = "Water_Caves_Complete", Wooing_Gloria = "WhooGloria_Complete",
    VolcanoRave = "Volcano_Complete", Morts_Adventure = "Morts_Complete" }
R.OTHERS = { "Progression_Stage", "Monkey_Collection_Activated" }
local STAGE = { MartyRace = 4, DrMelman = 6, RitesOfPassage = 8, Wooing_Gloria = 10 }
local JUST = { MartyRace = true, DrMelman = true, RitesOfPassage = true, ConvoyChase = true, FixThePlane = true, Wooing_Gloria = true }      -- it has a scene for coming back from there

-- hub: what the variables were when the player was in the Watering Hole last; just: the slot that was left a moment ago
function R.hub_view(run, just)
    local v, old = {}, run.hub or {}
    for slot, name in pairs(R.FLAGS) do v[name] = math.max(old[name] or 0, run.done[slot] and 1 or 0); if v[name] > 1 then v[name] = 1 end end
    v.Progression_Stage = old.Progression_Stage or 0
    for slot, st in pairs(STAGE) do if run.done[slot] and v.Progression_Stage < st then v.Progression_Stage = st end end
    v.Monkey_Collection_Activated = old.Monkey_Collection_Activated or 0
    if just and JUST[just] then v[R.FLAGS[just]] = 2; if v.Wilds_Complete == 0 then v.Wilds_Complete = 1 end else v.Wilds_Complete = (just or v.Wilds_Complete == 0) and 2 or 1 end
    return v
end
function R.level_view(run, level)
    local v, c = {}, R.unit(level)
    for l, name in pairs(R.FLAGS) do v[name] = run.played[l] and 1 or 0 end
    v.Monkey_Collection_Activated = (c == "ConvoyChase" and not run.played.ConvoyChase) and 0 or 1
    return v
end

return R
