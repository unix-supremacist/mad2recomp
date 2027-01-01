-- lua5.4 tools/test/route_test.lua [SEEDS]: plays the randomizer's route (mods/lib/route.lua) without the game: at every door a random one of those that are open there, as the levels' scripts decide it.
-- Fails when a round cannot be finished, when a place of the story cannot be reached without the title's menu, or when the way goes round in circles.
package.path = (arg[0]:match("(.*)/tools/test/") or ".") .. "/mods/lib/?.lua;" .. package.path
local R = require("route")
local SEEDS = tonumber(arg[1]) or 3000
local rnd = 1
local function random(n) rnd = (rnd * 1103515245 + 12345) % 2147483648; return (rnd // 65536) % n + 1 end

local function doors(run, at, view, monkeys)
    if at == "Waterhole" then
        local d, s = { "BraveNewWild" }, math.max(view.Progression_Stage, 2)      -- (the photographs and what else happens inside the level)
        if s >= 2 then d[#d + 1] = "MartyRace" end
        if s >= 4 then d[#d + 1] = "DrMelman" end
        if s >= 6 then d[#d + 1] = "RitesOfPassage" end
        if s >= 8 then d[#d + 1] = "Watercaves" end
        if view.WhooGloria_Complete > 0 then d[#d + 1] = "VolcanoRave"; d[#d + 1] = "Morts_Adventure" end
        if view.Jeep_Complete == 0 then d[#d + 1] = "penguins" else d[#d + 1] = "ConvoyChase"; if monkeys >= 10 then d[#d + 1] = "FixThePlane" end end
        return d
    elseif at == "FixThePlane" then return monkeys >= R.gate_threshold() and { "Dam_Busters", "Waterhole" } or { "Waterhole" }
    elseif at == "Watercaves" then return { "Wooing_Gloria", "Waterhole" }
    elseif at == "VolcanoRave" then return { "map" } elseif at == "Dam_Busters" then return { "Credits" }
    elseif at == "IslandFever" then return { "Prepare2Launch" } elseif at == "Prepare2Launch" then return { "Prepare2Launch_Plane" }
    elseif at == "Prepare2Launch_Plane" then return { "BraveNewWild" } elseif at == "penguins" then return { "penguins2" } elseif at == "penguins2" then return { "ConvoyChase" }
    elseif R.KIND[at] == "mini" then return { "title" } end
    return { "Waterhole" }
end

local function missing(run, monkeys)
    local m = {}; for _, u in ipairs(R.UNITS) do if u[3] == "story" and not run.done[u[1]] then m[#m + 1] = u[1] .. "(" .. run.map[u[1]] .. ")" end end
    return ", the Watering Hole is in " .. run.slot.Waterhole .. ", stage " .. tostring(run.hub and run.hub.Progression_Stage) .. ", " .. monkeys .. " monkeys, missing: " .. table.concat(m, " ")
end
local worst, sum, mix, first = 0, 0, 0, {}
local function play(seed, levels)
    local run = R.new(seed, levels)
    local count = {}; for s, c in pairs(run.map) do assert(not count[c], c .. " twice"); count[c] = s end
    for _, u in ipairs(R.UNITS) do assert(count[u[1]], u[1] .. " missing, seed " .. seed) end
    assert(run.map.Dam_Busters ~= "FixThePlane")
    for _, u in ipairs(R.UNITS) do if levels == "off" then assert(run.map[u[1]] == u[1]) end; if u[3] == "story" and R.KIND[run.map[u[1]]] == "mini" then mix = mix + 1 end end
    local at, steps, got, monkeys, need = R.enter(run, "IslandFever"), 0, {}, 0, 0
    first[at] = (first[at] or 0) + 1
    for _, u in ipairs(R.UNITS) do if u[3] == "story" and u[1] ~= "Dam_Busters" then need = need + 1 end end
    local view, just = { Progression_Stage = 0 }, nil
    while true do
        steps = steps + 1; if steps > 20000 then return nil, "no end, seed " .. seed .. missing(run, monkeys) end
        if at == "Credits" then break end
        if at == "map" then      -- any place that was seen
            local l = {}; for _, u in ipairs(R.UNITS) do if run.seen[u[1]] and u[3] == "story" and u[1] ~= "MartyRace" and u[1] ~= "DrMelman" then l[#l + 1] = u[1] end end
            at, just = #l > 0 and l[random(#l)] or run.map.IslandFever, nil      -- (nothing seen yet that the map has: the beginning)
        elseif at == "title" then return nil, "thrown out to the title, seed " .. seed end
        R.arrive(run, at)
        if not got[at] then got[at] = true; monkeys = monkeys + R.monkeys(at) end
        if at == "Waterhole" then view = R.hub_view(run, just) else view = R.level_view(run, at) end
        local d = doors(run, at, view, monkeys)
        local done, all = 0, true
        for _, u in ipairs(R.UNITS) do if u[3] == "story" and u[1] ~= "Dam_Busters" and not run.done[u[1]] then all = false end end
        local to = d[random(#d)]
        if to == "Dam_Busters" and not all then to = "Waterhole" end      -- this player wants to see everything first
        if at ~= "Waterhole" and random(6) == 1 and R.KIND[at] == "story" then at, just = "map", nil      -- out by the pause menu, nothing finished
            if view.Progression_Stage then run.hub = view end
        else
            if at == "Waterhole" then run.hub = view end
            at, just = R.leave(run, at, to)
        end
    end
    for _, u in ipairs(R.UNITS) do if u[3] == "story" and not run.done[u[1]] then return nil, u[1] .. " never reached, seed " .. seed end end
    if monkeys < R.gate_threshold() then return nil, "only " .. monkeys .. " monkeys, seed " .. seed end
    sum = sum + steps; if steps > worst then worst = steps end
    return true
end
local bad = 0
for _, levels in ipairs { "all", "kind", "off" } do
    worst, sum, mix, first = 0, 0, 0, {}; local n = levels == "off" and 200 or SEEDS
    for seed = 1, n do local ok, why = play(seed, levels); if not ok then bad = bad + 1; if bad < 12 then print("FAIL", levels, why) end end end
    local firsts = 0; for _ in pairs(first) do firsts = firsts + 1 end
    print(string.format("%-4s %d rounds, %.0f levels on average, at most %d; %.1f mini-games in the story; %d different first levels", levels, n, sum / n, worst, mix / n, firsts))
end
-- the same seed gives the same round
local a, b = R.new(77, "all"), R.new(77, "all"); for s, c in pairs(a.map) do assert(b.map[s] == c) end
-- romhack monkey-gate policy hook: scaled threshold and extra monkeys by level; default restores vanilla
R.set_monkey_policy({ threshold = 72, extra_monkeys = { Waterhole = 20 } })
assert(R.gate_threshold() == 72 and R.monkeys("Waterhole") == 45 and R.monkeys("DrMelman") == 2)
local pbad = 0
for seed = 1, 300 do local ok, why = play(seed, "all"); if not ok then pbad = pbad + 1; if pbad < 5 then print("POLICY FAIL", seed, why) end end end
R.set_monkey_policy({ threshold = 60, extra_monkeys = { Dam_Busters = 100 } })
assert(R.gate_threshold() == 60 and R.monkeys("Dam_Busters") == 100 and R.monkeys("Waterhole") == 25)
for seed = 1, 100 do local ok, why = play(seed, "all"); if not ok then pbad = pbad + 1; if pbad < 8 then print("CAP POLICY FAIL", seed, why) end end end
R.set_monkey_policy(nil)
assert(R.gate_threshold() == 60 and R.monkeys("Waterhole") == 25 and R.monkeys("Dam_Busters") == 0)
print(pbad == 0 and "policy ok" or pbad .. " policy failed")
print(bad == 0 and pbad == 0 and "ok" or (bad + pbad) .. " failed"); os.exit(bad == 0 and pbad == 0 and 0 or 1)
