-- The route of the randomizer: which level is in which place of the story.
--
-- The story keeps its shape. Its places ("slots") follow each other as in the original game: Madagascar, both parts
-- of the plane, Welcome to Africa, the Watering Hole with its side trips, the repaired plane, the dam. Only what waits in
-- each place is different. Whoever leaves the level in the slot of Marty's Race has finished Marty's Race as far as the
-- story goes on, so no level can block the way, wherever it is: a mini-game cannot, and the Watering Hole itself cannot.
--
-- Every candidate mapping is checked by `R.check` before it is accepted. The checker is a conservative reachability
-- proof: it tracks the 25 slots, the 100 regular monkeys plus Pietro, the 1600 coins, the four Volcano Rave songs
-- (25 coins each), the Watering Hole 10-monkey door, the Fix the Plane 20/30/40/60/100 checks, BNW's post-Rites
-- monkeys/coins and all save-independent transitions (map, title, hub doors, onward, Credits). It never assumes a
-- reward before the content that gives it is reachable, and counts shortfalls rather than optimistic timing. If 1000
-- ordinary draws do not pass, a deterministic fallback chooses a fixed proved mapping (the identity route first).
--
-- Pure logic, no game needed (tools/test/route_test.lua checks the proof, adversarial maps and policy combinations).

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
for _, l in ipairs { "islandfever", "preparetolaunch", "ritesofpassage", "waterhole" } do
    R.ID["divinglocation_" .. l] = "Minigame_Diving_Location_Menu"
end
-- the level or course a level's file belongs to; nil: none of ours (title, map, Duty Free, credits)
function R.unit(level) return R.ID[(level or ""):lower()] end

-- what comes after a slot; "hub" = back to the Watering Hole
local NEXT = { IslandFever = "Prepare2Launch", Prepare2Launch = "Prepare2Launch_Plane", Prepare2Launch_Plane = "BraveNewWild",
    penguins = "penguins2", penguins2 = "ConvoyChase", Watercaves = "Wooing_Gloria", Dam_Busters = "end" }
local CHAIN = { "IslandFever", "Prepare2Launch", "Prepare2Launch_Plane", "BraveNewWild" }
-- as long as the Watering Hole has not turned up, its side trips come one after the other
local SIDE = { "MartyRace", "DrMelman", "RitesOfPassage", "penguins", "penguins2", "ConvoyChase", "Watercaves", "Wooing_Gloria", "Morts_Adventure", "VolcanoRave", "FixThePlane" }
local STAGE = { MartyRace = 4, DrMelman = 6, RitesOfPassage = 8, Wooing_Gloria = 10 }

local function rng(seed)      -- the same numbers in every Lua and on every machine
    local x = (seed * 2654435761 + 1) % 4294967296
    return function(n) x = (x * 1664525 + 1013904223) % 4294967296; return (x // 256) % n + 1 end
end
local function shuffle(list, r) for i = #list, 2, -1 do local j = r(i); list[i], list[j] = list[j], list[i] end return list end

-- Vanilla rewards. The 100 regular monkeys and 1600 coins are the sums of these tables; Pietro is
-- the 101st monkey from Volcano Rave's fourth song (Samba). Mini-game units carry no base rewards.
R.MONKEYS = { DrMelman = 2, BraveNewWild = 15, ConvoyChase = 10, RitesOfPassage = 15, VolcanoRave = 5, Watercaves = 10, Waterhole = 25, Wooing_Gloria = 15, MartyRace = 3 }
R.COINS = { IslandFever = 100, Prepare2Launch = 15, Prepare2Launch_Plane = 85, BraveNewWild = 100, Waterhole = 120, MartyRace = 28,
    DrMelman = 52, RitesOfPassage = 100, penguins = 85, penguins2 = 15, ConvoyChase = 100, Watercaves = 100, Wooing_Gloria = 100,
    Morts_Adventure = 100, VolcanoRave = 100, FixThePlane = 300, Dam_Busters = 100 }
R.BASE_GATE = 60
local GATE_BASES = { 10, 20, 30, 40, 60, 100 }
R.GATES = GATE_BASES

-- Romhack hook: the loader/host owns price/gate policy and passes the effective gate thresholds, extra monkeys and
-- extra coin values (keyed by level/unit), the effective 25-coin shop price and whether gate scaling counts Pietro.
-- Nil restores vanilla. The old { threshold=, extra_monkeys= } form remains accepted.
R.MONKEY_POLICY = nil
local function normalise_policy(policy)
    if not policy then return nil end
    local gates = {}
    for _, b in ipairs(GATE_BASES) do gates[b] = b end
    if type(policy.gates) == "table" then
        for _, b in ipairs(GATE_BASES) do
            local v = tonumber(policy.gates[b])
            if v then gates[b] = math.max(1, math.floor(v)) end
        end
    end
    if policy.threshold ~= nil then
        gates[60] = math.max(1, math.floor(tonumber(policy.threshold) or R.BASE_GATE))
    end
    local extras, extra_coins = {}, {}
    for level, n in pairs(policy.extra_monkeys or {}) do
        local unit = R.unit(level) or level
        n = math.max(0, math.floor(tonumber(n) or 0))
        if R.KIND[unit] and n > 0 then extras[unit] = (extras[unit] or 0) + n end
    end
    for level, n in pairs(policy.extra_coins or {}) do
        local unit = R.unit(level) or level
        n = math.max(0, math.floor(tonumber(n) or 0))
        if R.KIND[unit] and n > 0 then extra_coins[unit] = (extra_coins[unit] or 0) + n end
    end
    return {
        gates = gates, extras = extras, extra_coins = extra_coins,
        price25 = math.max(1, math.floor(tonumber(policy.price25) or 25)),
        gate_scaled = policy.gate_scaled and true or false,
    }
end
function R.set_monkey_policy(policy)
    R.MONKEY_POLICY = normalise_policy(policy)
end
function R.gate_threshold(base)
    base = base or R.BASE_GATE
    local p = R.MONKEY_POLICY
    return p and (p.gates[base] or base) or base
end
function R.monkeys(level)
    local unit = R.unit(level) or level
    local n = R.MONKEYS[unit] or 0
    if R.MONKEY_POLICY then n = n + (R.MONKEY_POLICY.extras[unit] or 0) end
    return n
end
function R.coins(level)
    local unit = R.unit(level) or level
    local n = R.COINS[unit] or 0
    if R.MONKEY_POLICY then n = n + (R.MONKEY_POLICY.extra_coins[unit] or 0) end
    return n
end

-- Structural invariant kept by the randomizer since its first version: the place of Dam Busters never holds the
-- Watering Hole or Fix the Plane (both have special exits that would not lead to Credits), and those two levels are
-- never placed in mini-game slots. The checker enforces the same invariant.
local function valid_map(map)
    if type(map) ~= "table" then return false, "no map" end
    local seen = {}
    for _, u in ipairs(R.UNITS) do
        local s = u[1]
        local c = map[s]
        if not R.KIND[c] then return false, "slot " .. s .. " has no level" end
        if seen[c] then return false, "level " .. c .. " is in two places" end
        seen[c] = true
    end
    for _, u in ipairs(R.UNITS) do if not seen[u[1]] then return false, "level " .. u[1] .. " is missing" end end
    if map.Dam_Busters == "FixThePlane" or map.Dam_Busters == "Waterhole" then return false, "Dam Busters holds Fix the Plane or the Watering Hole" end
    for _, u in ipairs(R.UNITS) do
        if u[3] == "mini" and (map[u[1]] == "FixThePlane" or map[u[1]] == "Waterhole") then
            return false, "a mini-game slot holds Fix the Plane or the Watering Hole"
        end
    end
    return true
end

-- Complete conservative checker for one mapping. Returns ok, info. The reachability closure uses only facts the
-- game scripts/gates establish:
--   * all 8 title mini slots and the new-game slot IslandFever start reachable;
--   * a story level's regular rewards are collected only after its slot can be finished; BNW's last 3 monkeys, its
--     100 coins and its extras wait for the Rites of Passage content to have been finished/played; FTF's 300 coins
--     and extras wait for all of its 20/30/40/60 gates to pass; Volcano Rave's base/song monkeys wait for its slot,
--     its 100 coins for all four songs, and Pietro for song 4;
--   * the Waterhole hub can be revisited once seen and opens its doors from done slot flags/stage and the 10-monkey
--     repair gate; its own 25 monkeys and 120 coins are available on leaving the hub;
--   * Watercaves -> Wooing Gloria, the chains, hub/onward, pause/map/title returns and the Dam Busters Credits exit
--     follow mods/lib/route.lua exactly;
--   * the four Volcano Rave songs are bought in order for the effective 25-coin price; song 1..3 each give one regular
--     monkey, song 4 gives Pietro; all four are required for the 100 Volcano Rave coins.
-- No optimistic timing is assumed: resources are recomputed as a monotone least fixed point and only then spent.
function R.check(map)
    local okmap, why = valid_map(map)
    if not okmap then return false, { why = why } end
    local p = R.MONKEY_POLICY
    local gates = p and p.gates or {}
    local extras = p and p.extras or {}
    local coin_extras = p and p.extra_coins or {}
    local price = p and p.price25 or 25
    local gate_scaled = p and p.gate_scaled or false
    local slot_of = {}
    for _, u in ipairs(R.UNITS) do slot_of[map[u[1]]] = u[1] end

    local done, seen, played, entered = {}, {}, {}, {}
    local songs = {}
    local song_count = 0
    local hub_seen = false
    local credit = false

    local function enter_slot(slot)
        if entered[slot] then return false end
        entered[slot] = true
        local c = map[slot]
        seen[c] = true
        if c == "Waterhole" then hub_seen = true end
        return true
    end
    local function enter_content(c)
        if not R.KIND[c] then return false end
        if c == "Waterhole" then hub_seen = true end
        return enter_slot(slot_of[c])
    end
    local function finish(slot)
        if done[slot] then return false end
        done[slot] = true
        local c = map[slot]
        if c ~= "Waterhole" then played[c] = true end
        return true
    end

    local function raw_resources(include_ftf)
        local reg, coins, ext_m, ext_coin, pietro = 0, 0, 0, 0, 0
        for _, u in ipairs(R.UNITS) do
            local c = u[1]
            if done[slot_of[c]] then
                local em, ec = extras[c] or 0, coin_extras[c] or 0
                if R.KIND[c] == "mini" then
                    ext_m, ext_coin = ext_m + em, ext_coin + ec
                elseif c == "Waterhole" then
                    reg, coins = reg + 25, coins + 120
                    ext_m, ext_coin = ext_m + em, ext_coin + ec
                elseif c == "BraveNewWild" then
                    reg = reg + 12
                    if played.RitesOfPassage then
                        reg, coins = reg + 3, coins + 100
                        ext_m, ext_coin = ext_m + em, ext_coin + ec
                    end
                elseif c == "VolcanoRave" then
                    reg = reg + 2
                    for i = 1, 3 do if songs[i] then reg = reg + 1 end end
                    if songs[4] then pietro = 1 end
                    if song_count == 4 then coins = coins + 100 end
                    ext_m, ext_coin = ext_m + em, ext_coin + ec
                elseif c == "FixThePlane" then
                    if include_ftf then
                        coins = coins + 300
                        ext_m, ext_coin = ext_m + em, ext_coin + ec
                    end
                else
                    reg, coins = reg + (R.MONKEYS[c] or 0), coins + (R.COINS[c] or 0)
                    ext_m, ext_coin = ext_m + em, ext_coin + ec
                end
            end
        end
        return reg, coins, ext_m, ext_coin, pietro
    end

    local function gate_ok(base, reg, ext_m, pietro)
        local total = reg + ext_m + ((gate_scaled and pietro > 0) and 1 or 0)
        return total >= (gates[base] or base)
    end
    local function ftf_gates_ok()
        local reg, _, ext_m, _, pietro = raw_resources(false)
        for _, base in ipairs { 20, 30, 40, 60 } do
            if not gate_ok(base, reg, ext_m, pietro) then return false end
        end
        return true
    end

    local function hub_destination()
        if done.BraveNewWild and not done.Waterhole and map.Waterhole ~= "Waterhole" then return map.Waterhole end
        if seen.Waterhole then return "Waterhole" end
        if not done.Waterhole then return map.Waterhole end
        for _, s in ipairs(SIDE) do if not done[s] then return map[s] end end
        return "map"
    end
    local function onward()
        for _, s in ipairs(CHAIN) do
            if not done[s] and map[s] ~= "Waterhole" then return map[s] end
        end
        if not done.Waterhole and map.Waterhole ~= "Waterhole" then return map.Waterhole end
        local s = NEXT[slot_of.Waterhole]
        while s and s ~= "end" do
            if not done[s] then return map[s] end
            s = NEXT[s]
        end
        return map.BraveNewWild
    end
    local function after_slot(slot)
        if R.KIND[slot] == "mini" then return nil end      -- title/map: no new slot without replaying seen content
        local n = NEXT[slot]
        if n == "end" then credit = true; return nil end
        if n and not (slot == "Watercaves" and done[n]) then return map[n] end
        local d = hub_destination()
        if d == "map" then return nil end
        return d
    end
    local function hub_doors(gate_ok10)
        local stage = 2
        for s, st in pairs(STAGE) do if done[s] and st > stage then stage = st end end
        local d = { "BraveNewWild", "MartyRace" }
        if stage >= 4 then d[#d + 1] = "DrMelman" end
        if stage >= 6 then d[#d + 1] = "RitesOfPassage" end
        if stage >= 8 then d[#d + 1] = "Watercaves" end
        if done.Wooing_Gloria then d[#d + 1] = "VolcanoRave"; d[#d + 1] = "Morts_Adventure" end
        if not done.ConvoyChase then
            d[#d + 1] = "penguins"
        else
            d[#d + 1] = "ConvoyChase"
            if gate_ok10() then d[#d + 1] = "FixThePlane" end
        end
        return d
    end

    for _, u in ipairs(R.UNITS) do if u[3] == "mini" then entered[u[1]] = true; seen[map[u[1]]] = true end end
    enter_slot("IslandFever")
    if map.IslandFever == "Waterhole" then hub_seen = true end

    for _ = 1, 1000 do
        local prog = false
        for _, u in ipairs(R.UNITS) do
            local s = u[1]
            if entered[s] and not seen[map[s]] then seen[map[s]] = true; prog = true end
            if entered[s] and map[s] == "Waterhole" then hub_seen = true end
        end
        local function resources()
            local ftf = ftf_gates_ok()
            return raw_resources(ftf)
        end
        local reg, coins, ext_m, ext_coin, pietro = resources()
        while song_count < 4 and coins >= price * (song_count + 1) do
            for i = 1, 4 do
                if not songs[i] then songs[i] = true; song_count = song_count + 1; prog = true; break end
            end
            reg, coins, ext_m, ext_coin, pietro = resources()
        end

        for _, u in ipairs(R.UNITS) do
            local s = u[1]
            if entered[s] and not done[s] then
                local c = map[s]
                if c == "Waterhole" then
                    if finish(s) then prog = true end
                elseif c == "FixThePlane" then
                    if finish(s) then prog = true end
                    local d = after_slot(s)
                    if d and enter_content(d) then prog = true end
                else
                    if finish(s) then prog = true end
                    local d = after_slot(s)
                    if d and enter_content(d) then prog = true end
                end
            end
        end

        if hub_seen then
            local ws = slot_of.Waterhole
            if not entered[ws] then entered[ws] = true; seen.Waterhole = true; prog = true end
            if not done[ws] then finish(ws); prog = true end
            local r, _, em, _, pi = resources()
            local function g10() return gate_ok(10, r, em, pi) end
            for _, t in ipairs(hub_doors(g10)) do
                if t == "BraveNewWild" then
                    local dest = onward()
                    if enter_content(dest) then prog = true end
                else
                    local dest = map[t]
                    if dest == "Waterhole" then
                        if not done[t] then done[t] = true; prog = true end
                        if enter_content("Waterhole") then prog = true end
                    else
                        if enter_content(dest) then prog = true end
                    end
                end
            end
        end

        if seen.FixThePlane and ftf_gates_ok() then
            if enter_content(map.Dam_Busters) then prog = true end
        end
        if not prog then break end
    end

    local ftf = ftf_gates_ok()
    local reg, coins, ext_m, ext_coin, pietro = raw_resources(ftf)
    local target_m = 101 + 0
    local target_coins = 1600 + 0
    for _, u in ipairs(R.UNITS) do
        target_m = target_m + (extras[u[1]] or 0)
        target_coins = target_coins + (coin_extras[u[1]] or 0)
    end
    local total_m = reg + ext_m + pietro
    local total_coins = coins + ext_coin
    local missing = {}
    for _, u in ipairs(R.UNITS) do if not done[u[1]] then missing[#missing + 1] = u[1] .. "(" .. map[u[1]] .. ")" end end
    local ok = #missing == 0 and song_count == 4 and credit and total_m >= target_m and total_coins >= target_coins
    if ok then return true, { missing = missing, songs = song_count, monkeys = total_m, target_monkeys = target_m,
        coins = total_coins, target_coins = target_coins, credit = credit, done = done, seen = seen, played = played,
        entered = entered, songs_set = songs } end
    local why = {}
    if #missing > 0 then why[#why + 1] = "missing " .. table.concat(missing, " ") end
    if song_count < 4 then why[#why + 1] = "songs " .. song_count .. "/4" end
    if total_m < target_m then why[#why + 1] = "monkeys " .. total_m .. "/" .. target_m end
    if total_coins < target_coins then why[#why + 1] = "coins " .. total_coins .. "/" .. target_coins end
    if not credit then why[#why + 1] = "no credits" end
    return false, { why = table.concat(why, "; "), missing = missing, songs = song_count, monkeys = total_m,
        target_monkeys = target_m, coins = total_coins, target_coins = target_coins, credit = credit, done = done, seen = seen,
        played = played, entered = entered, songs_set = songs }
end

-- levels: "all" = everything anywhere, "kind" = levels of the story among themselves and mini-games among themselves, "off"
local function build_identity()
    local map = {}
    for _, u in ipairs(R.UNITS) do map[u[1]] = u[1] end
    return map
end
local function fill_run(run)
    for s, c in pairs(run.map) do run.slot[c] = s end
    return run
end

function R.new(seed, levels, max_tries)
    local run = { seed = seed, levels = levels, map = {}, done = {}, seen = {}, played = {}, won = {}, slot = {} }
    local function done_map(map)
        run.map = map
        fill_run(run)
        run.checked, run.check_info = R.check(run.map)
        return run
    end
    if levels == "off" then
        -- No level shuffle: the identity route is the only mapping.
        done_map(build_identity())
        return run
    end
    local r = rng(seed)
    max_tries = math.max(1, math.floor(tonumber(max_tries) or 1000))
    run.tries = 0
    for try = 1, max_tries do
        run.map = {}
        for _, kinds in ipairs(levels == "all" and { { "story", "mini" } } or { { "story" }, { "mini" } }) do
            local slots, content = {}, {}
            for _, u in ipairs(R.UNITS) do for _, k in ipairs(kinds) do if u[3] == k then slots[#slots + 1] = u[1]; content[#content + 1] = u[1] end end end
            shuffle(content, r)
            for i, s in ipairs(slots) do run.map[s] = content[i] end
        end
        run.tries = try
        local okm = valid_map(run.map)
        if okm and R.check(run.map) then return done_map(run.map) end
    end
    -- Deterministic fallback/repair after the reroll budget is spent: identity first, then a few fixed cyclic
    -- arrangements that preserve the configured story/mini-game split. This only matters when a host policy makes
    -- ordinary draws fail; native_romhack's per-check prerequisite cap leaves the identity route valid.
    run.fallback = true
    local identity = build_identity()
    if R.check(identity) then return done_map(identity) end
    local function cyclic(kinds, off)
        local slots, content = {}, {}
        for _, u in ipairs(R.UNITS) do
            for _, k in ipairs(kinds) do
                if u[3] == k then slots[#slots + 1] = u[1]; content[#content + 1] = u[1] end
            end
        end
        local m = {}
        for i, sl in ipairs(slots) do m[sl] = content[(i + off - 1) % #content + 1] end
        return m
    end
    local tries = levels == "all" and { { "story", "mini" } } or { { "story" }, { "mini" } }
    for off = 1, #R.UNITS - 1 do
        local m = {}
        for _, kinds in ipairs(tries) do
            for sl, c in pairs(cyclic(kinds, off)) do m[sl] = c end
        end
        if valid_map(m) and R.check(m) then return done_map(m) end
    end
    -- No mapping satisfies the current host policy (for example a price policy that puts the four required songs
    -- beyond the total coin supply). Return the identity map with checked=false so callers do not accept the round.
    return done_map(identity)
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
