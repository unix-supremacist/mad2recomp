-- lua5.4 tools/test/route_test.lua [SEEDS]
-- Checks the guaranteed randomizer route (mods/lib/route.lua):
--   * every generated seed for levels all/kind/off passes the complete checker (25 slots, 101 monkeys,
--     1600 coins, 4 songs, Credits) and is deterministic;
--   * determinism, bijection, structural bans, malformed/adversarial maps and policy combinations;
--   * exhaustive permutations of small slot subsets under vanilla and non-vanilla policies;
--   * native-formula romhack policy sweep (gates, extras, coin values, song price, caps);
--   * deterministic fallback when the reroll limit is reached, and explicit rejection when no mapping
--     can satisfy the current policy;
--   * save/restart/Continue state round-trip and the exact route transitions (hub/onward/Watercaves/FTF).
package.path = (arg[0]:match("(.*)/tools/test/") or ".") .. "/mods/lib/?.lua;" .. package.path
local R = require("route")
local SEEDS = tonumber(arg[1]) or 1000
local failures = 0
local function check(cond, msg)
    if not cond then failures = failures + 1; io.stderr:write("FAIL: " .. tostring(msg) .. "\n") end
end
local function identity_map()
    local m = {}; for _, u in ipairs(R.UNITS) do m[u[1]] = u[1] end; return m
end
local function copy(t) local o = {}; for k, v in pairs(t) do o[k] = v end; return o end

-- 1. Every generated mapping passes the proof for every route mode.
for _, levels in ipairs { "all", "kind", "off" } do
    local n = levels == "off" and 1 or SEEDS
    local fallbacks = 0
    for seed = 1, n do
        local run = R.new(seed, levels)
        if run.fallback then fallbacks = fallbacks + 1 end
        check(run.checked, "seed " .. seed .. " levels=" .. levels .. " failed route proof")
        local ok, info = R.check(run.map)
        check(ok, "seed " .. seed .. " recheck failed: " .. tostring(info and info.why))
        if ok then
            local done_n = 0; for _ in pairs(info.done) do done_n = done_n + 1 end
            check(done_n == 25, "seed " .. seed .. " checker finished " .. done_n .. " slots")
            check(#info.missing == 0 and info.songs == 4 and info.credit == true, "seed " .. seed .. " incomplete completion state")
            check(info.monkeys >= info.target_monkeys and info.monkeys >= 101, "seed " .. seed .. " monkey target not met")
            check(info.coins >= info.target_coins and info.coins >= 1600, "seed " .. seed .. " coin target not met")
            check(info.played.RitesOfPassage and info.played.VolcanoRave and info.played.BraveNewWild, "seed " .. seed .. " content flags missing")
        end
        local once = {}
        for _, u in ipairs(R.UNITS) do
            local s, c = u[1], run.map[u[1]]
            check(R.KIND[c], "seed " .. seed .. " slot " .. s .. " has invalid content")
            check(not once[c], "seed " .. seed .. " duplicate content " .. tostring(c))
            once[c] = true
            check(run.slot[c] == s, "seed " .. seed .. " slot index wrong for " .. tostring(c))
            if levels == "off" then check(c == s, "levels=off not identity at " .. s) end
            if levels == "kind" then check(R.KIND[c] == u[3], "levels=kind mixed kinds at " .. s) end
        end
        for _, u in ipairs(R.UNITS) do check(once[u[1]], "seed " .. seed .. " missing " .. u[1]) end
        check(run.map.Dam_Busters ~= "FixThePlane" and run.map.Dam_Busters ~= "Waterhole", "seed " .. seed .. " bad Dam Busters content")
        for _, u in ipairs(R.UNITS) do
            if u[3] == "mini" then
                check(run.map[u[1]] ~= "FixThePlane" and run.map[u[1]] ~= "Waterhole", "seed " .. seed .. " special level in a mini slot")
            end
        end
    end
    check(fallbacks == 0, "levels=" .. levels .. " unexpectedly needed fallback " .. fallbacks .. " times")
    local a, b = R.new(77, levels), R.new(77, levels)
    for s, c in pairs(a.map) do check(b.map[s] == c, "seed 77 not deterministic at " .. s) end
    check(not a.fallback, "seed 77 unexpectedly used fallback for levels=" .. levels)
    print(string.format("levels=%-4s %d/%d mappings proved, deterministic", levels, n, n))
end

-- 2. Adversarial maps: malformed mappings, structural bans, impossible policies.
do
    local base = identity_map()
    check(R.check(base), "identity must pass vanilla")
    check(not R.check(nil), "nil map must fail")
    check(not R.check({}), "empty map must fail")
    local m = copy(base); m.IslandFever = nil
    check(not R.check(m), "missing slot must fail")
    m = copy(base); m.Soccer = "IslandFever"
    check(not R.check(m), "duplicate content must fail")
    m = copy(base); m.Soccer = "NotALevel"
    check(not R.check(m), "unknown content must fail")
    m = copy(base); m.Soccer = "Soccer"; m.Soccer = nil; m.IslandFever = "Soccer"
    check(not R.check(m), "missing content must fail")
    -- swap helper
    local function swap(a, b)
        local t = copy(base); local sa, sb
        for s, c in pairs(t) do if c == a then sa = s elseif c == b then sb = s end end
        t[sa], t[sb] = t[sb], t[sa]; return t
    end
    check(not R.check(swap("FixThePlane", "Soccer")), "Fix the Plane in a mini slot must fail")
    check(not R.check(swap("Waterhole", "Soccer")), "Watering Hole in a mini slot must fail")
    check(not R.check(swap("FixThePlane", "Dam_Busters")), "Fix the Plane in Dam Busters must fail")
    check(not R.check(swap("Waterhole", "Dam_Busters")), "Watering Hole in Dam Busters must fail")
    local ok = false
    for _, m2 in ipairs { swap("BraveNewWild", "DrMelman"), swap("Morts_Adventure", "penguins"), swap("VolcanoRave", "Watercaves") } do
        if R.check(m2) then ok = true end
    end
    check(ok, "ordinary rearrangements should pass")
end

-- 3. Exhaustive small permutation set: 5! = 120 arrangements of these slots (only the structural bans reject).
do
    local slots = { "IslandFever", "Waterhole", "FixThePlane", "Dam_Busters", "Soccer" }
    local total, accepted, rejected = 0, 0, 0
    local base = identity_map()
    local used, arr = {}, {}
    local function rec(i)
        if i > #slots then
            total = total + 1
            local m = identity_map()
            for j = 1, #slots do m[slots[j]] = base[slots[arr[j]]] end
            local banned = false
            for _, u in ipairs(R.UNITS) do
                local s, c = u[1], m[u[1]]
                if u[3] == "mini" and (c == "FixThePlane" or c == "Waterhole") then banned = true end
            end
            if m.Dam_Busters == "FixThePlane" or m.Dam_Busters == "Waterhole" then banned = true end
            local ok = R.check(m)
            if ok then accepted = accepted + 1 else rejected = rejected + 1 end
            check(ok ~= banned, "exhaustive permutation " .. total .. " mismatch (ok=" .. tostring(ok) .. ", banned=" .. tostring(banned) .. ")")
            return
        end
        for j = 1, #slots do
            if not used[j] then used[j] = true; arr[i] = j; rec(i + 1); used[j] = nil end
        end
    end
    rec(1)
    check(total == 120, "expected 120 permutations, got " .. total)
    print(string.format("exhaustive 5-slot permutations: %d checked, %d accepted, %d rejected as banned", total, accepted, rejected))

    -- More small subsets of 4 places, exhaustive under vanilla: every structurally valid permutation is
    -- accepted by the checker, and every banned one (Fix the Plane/Watering Hole in a mini slot, or
    -- either in Dam Busters) is rejected.
    local subsets = {
        { "IslandFever", "Prepare2Launch", "Prepare2Launch_Plane", "BraveNewWild" },
        { "penguins", "penguins2", "ConvoyChase", "Watercaves" },
        { "Watercaves", "Wooing_Gloria", "VolcanoRave", "Morts_Adventure" },
        { "Soccer", "IslandFever", "Waterhole", "FixThePlane" },
        { "Dam_Busters", "DrMelman", "VolcanoRave", "Soccer" },
    }
    local subset_total, subset_accepted = 0, 0
    for _, subset in ipairs(subsets) do
        local used, arr = {}, {}
        local total4 = 0
        local function rec4(i)
            if i > #subset then
                total4 = total4 + 1; subset_total = subset_total + 1
                local m = identity_map()
                for j = 1, #subset do m[subset[j]] = base[subset[arr[j]]] end
                local banned = m.Dam_Busters == "FixThePlane" or m.Dam_Busters == "Waterhole"
                for _, u in ipairs(R.UNITS) do
                    if u[3] == "mini" and (m[u[1]] == "FixThePlane" or m[u[1]] == "Waterhole") then banned = true end
                end
                local ok = R.check(m)
                if ok then subset_accepted = subset_accepted + 1 end
                check(ok == not banned, "exhaustive 4-slot subset mismatch (" .. table.concat(subset, ",") .. ")")
                return
            end
            for j = 1, #subset do
                if not used[j] then used[j] = true; arr[i] = j; rec4(i + 1); used[j] = nil end
            end
        end
        rec4(1)
        check(total4 == 24, "expected 24 permutations for subset, got " .. total4)
    end
    print(string.format("exhaustive 4-slot subsets: %d checked, %d accepted", subset_total, subset_accepted))
end

-- 3b. Exhaustive permutations of a story-only subset under several policy settings: every accepted
--     mapping has a complete checker state, every rejected one has a reason, and malformed/banned
--     maps are always rejected. This covers permutations of Waterhole/FixThePlane/Dam_Busters/BraveNewWild
--     with next/ending transitions under vanilla, scaled gates and extra coins.
do
    local slots = { "Waterhole", "FixThePlane", "Dam_Busters", "BraveNewWild" }
    local base = identity_map()
    local policies = {
        { name = "vanilla", policy = nil },
        { name = "gate70+price40", policy = { gates = { [60] = 70 }, price25 = 40 } },
        { name = "gate100 scaled", policy = { gates = { [60] = 100 }, gate_scaled = true, price25 = 25 } },
        { name = "extras", policy = { extra_monkeys = { Waterhole = 4, VolcanoRave = 3 }, extra_coins = { IslandFever = 50 }, price25 = 25 } },
    }
    for _, pol in ipairs(policies) do
        R.set_monkey_policy(pol.policy)
        local used, arr = {}, {}
        local total, accepted = 0, 0
        local function rec(i)
            if i > #slots then
                total = total + 1
                local m = identity_map()
                for j = 1, #slots do m[slots[j]] = base[slots[arr[j]]] end
                local ok, info = R.check(m)
                if ok then
                    accepted = accepted + 1
                    check(#info.missing == 0 and info.songs == 4 and info.credit, "exhaustive policy accepted incomplete state")
                else
                    check(type(info.why) == "string" and info.why ~= "", "exhaustive policy rejection without reason")
                end
                -- Dam Busters content must never be Fix the Plane or Waterhole under any policy.
                if m.Dam_Busters == "FixThePlane" or m.Dam_Busters == "Waterhole" then
                    check(not ok, "exhaustive policy accepted banned Dam Busters content")
                end
                return
            end
            for j = 1, #slots do
                if not used[j] then used[j] = true; arr[i] = j; rec(i + 1); used[j] = nil end
            end
        end
        rec(1)
        check(total == 24, "expected 24 story permutations, got " .. total)
        check(accepted > 0, "no accepted permutation for policy " .. pol.name)
        print(string.format("exhaustive 4-slot %-16s %d/%d accepted", pol.name, accepted, total))
    end
    R.set_monkey_policy(nil)
end

-- 4. Policy combinations: effective gates, extras, coin scaling, song price, fallback.
do
    local base = identity_map()
    R.set_monkey_policy({
        gates = { [10] = 20, [20] = 30, [30] = 40, [40] = 50, [60] = 70, [100] = 100 },
        gate_scaled = true, price25 = 30,
        extra_monkeys = { Waterhole = 10, Dam_Busters = 5, BraveNewWild = 4, FixThePlane = 3, Soccer = 2 },
        extra_coins = { IslandFever = 100, Dam_Busters = 25, Soccer = 7 },
    })
    local ok, info = R.check(base)
    check(ok, "policy identity must pass: " .. tostring(info and info.why))
    check(R.gate_threshold() == 70 and R.gate_threshold(10) == 20 and R.gate_threshold(40) == 50, "gate thresholds wrong")
    check(R.monkeys("Waterhole") == 35 and R.monkeys("Dam_Busters") == 5 and R.monkeys("Soccer") == 2, "extra monkeys wrong")
    check(R.coins("IslandFever") == 200 and R.coins("Soccer") == 7, "extra coins wrong")
    for seed = 1, math.min(100, SEEDS) do
        local run = R.new(seed, "all")
        check(run.checked, "policy seed " .. seed .. " failed: " .. tostring(run.checked))
        local ia = R.check(run.map)
        if not ia then io.stderr:write("policy check detail: " .. tostring(select(2, R.check(run.map)).why) .. "\n") end
    end
    -- Price scaling to 250 still affordable (4 x 250 <= 1600 + extra coins); 500 is not for this supply.
    R.set_monkey_policy({ price25 = 250 })
    check(R.check(base), "4 songs at 250 each must be affordable")
    R.set_monkey_policy({ price25 = 500 })
    local okprice, ip = R.check(base)
    check(not okprice and ip.songs < 4, "4 songs at 500 each must fail the coin gate")
    -- High gate: identity (Dam Busters holds no monkeys) passes, restrictive seeds can hit the fallback.
    R.set_monkey_policy({ gates = { [60] = 100 }, price25 = 25 })
    check(R.check(base), "gate 100 identity must pass")
    local fallback_seed, fb
    for seed = 1, 200 do
        local run = R.new(seed, "all", 1)
        if run.fallback then fallback_seed, fb = seed, run; break end
    end
    check(fallback_seed ~= nil, "expected a seed needing the deterministic fallback under gate 100")
    if fallback_seed then
        check(fb.checked, "fallback route must be proved")
        local again = R.new(fallback_seed, "all", 1)
        check(again.fallback and again.checked, "fallback must be deterministic and proved")
        local same = true
        for s, c in pairs(fb.map) do if again.map[s] ~= c then same = false end end
        check(same, "fallback mapping changed between calls")
        print("fallback test: seed " .. fallback_seed .. " used fixed proved route")
    end
    R.set_monkey_policy({ gates = { [60] = 999 } })
    local bad, ib = R.check(base)
    check(not bad and ib.why ~= nil and (ib.why:find("Dam_Busters", 1, true) or ib.why:find("coins", 1, true)), "impossible gate must be reported")
    R.set_monkey_policy({ threshold = 72, extra_monkeys = { Waterhole = 20 } })
    check(R.gate_threshold() == 72 and R.monkeys("Waterhole") == 45 and R.monkeys("DrMelman") == 2, "legacy policy hook wrong")
    check(R.check(base), "legacy policy identity must pass")
    R.set_monkey_policy(nil)
    check(R.gate_threshold() == 60 and R.monkeys("Waterhole") == 25 and R.monkeys("Dam_Busters") == 0 and R.coins("IslandFever") == 100, "policy reset wrong")

    -- Level aliases and out-of-route placements: canonical unit keys accept golf/diving aliases, separated
    -- names resolve to their unit, and non-routed levels are ignored by the route policy.
    R.set_monkey_policy({
        extra_monkeys = { ["DivingLocation_Waterhole"] = 2, ["golf_3holes"] = 3, ["FixThePlane"] = 4, ["title"] = 5 },
        extra_coins = { ["Golf_minigame"] = 10, ["DutyFree"] = 99 },
        price25 = 25,
    })
    check(R.monkeys("Minigame_Diving_Location_Menu") == 2, "diving alias monkey extra lost")
    check(R.monkeys("Golf_minigame") == 3, "golf alias monkey extra lost")
    check(R.monkeys("FixThePlane") == 4, "Fix the Plane extra lost")
    check(R.monkeys("title") == 0, "non-routed extra monkey leaked into route")
    check(R.coins("Golf_minigame") == 10 and R.coins("DutyFree") == 0, "extra coin alias/ignored level wrong")
    check(R.check(base), "alias extras identity must pass")
    R.set_monkey_policy(nil)

    -- Pietro is counted at monkey gates only when scaling semantics ask for it (native gate scaling on).
    R.set_monkey_policy({ gates = { [60] = 101 }, gate_scaled = false })
    local ok_p0, ip0 = R.check(base)
    check(not ok_p0 and ip0.why:find("Dam_Busters", 1, true) ~= nil, "gate 101 without Pietro scaling must fail")
    R.set_monkey_policy({ gates = { [60] = 101 }, gate_scaled = true })
    check(R.check(base), "gate 101 with Pietro scaling must pass once the songs are bought")
    -- Extra monkeys placed in Fix the Plane/Dam Busters must not unlock those gates early.
    R.set_monkey_policy({ gates = { [60] = 106 }, gate_scaled = true,
        extra_monkeys = { FixThePlane = 5, Dam_Busters = 1 } })
    local ok_ftf, iftf = R.check(base)
    check(not ok_ftf, "gate above obtainable monkeys must fail")
    check(iftf.why ~= nil and (iftf.why:find("coins", 1, true) or iftf.why:find("missing", 1, true) or iftf.why:find("monkeys", 1, true)), "gated extras failure needs a reason")
    R.set_monkey_policy(nil)

    -- Native-formula policy sweep from native_romhack.h: gates clamp at pre_obtainable (story extras
    -- except Fix the Plane/Dam Busters, minis/golf excluded), price uses all enabled coin value.
    local function unit(level) return R.unit(level) or level end
    local function native_policy(extras, coins, gate_on, gmult, price_on, pmult, cap)
        local extra_tot, coin_tot, pre_extra = 0, 0, 0
        for lv, n in pairs(extras) do
            extra_tot = extra_tot + n
            local u = unit(lv)
            if R.KIND[u] == "story" and u ~= "FixThePlane" and u ~= "Dam_Busters" then pre_extra = pre_extra + n end
        end
        for _, v in pairs(coins) do coin_tot = coin_tot + v end
        local pre = 101 + pre_extra
        local gates = {}
        for _, b in ipairs({ 10, 20, 30, 40, 60, 100 }) do
            local v = b
            if gate_on then
                v = math.ceil(b * (101 + extra_tot) * gmult / 101)
                if v < b then v = b end
                if v > pre then v = pre end
                if v < b then v = b end
            end
            gates[b] = v
        end
        local ratio = (1600 + coin_tot) / 1600 * pmult
        if ratio < 1 then ratio = 1 end
        local p = 25
        if price_on then
            p = math.ceil(25 * ratio)
            if p < 25 then p = 25 end
            if p > cap then p = cap end
            if p < 25 then p = 25 end
        end
        return { gates = gates, extra_monkeys = extras, extra_coins = coins, price25 = p, gate_scaled = gate_on }
    end
    local route_levels = {}
    for _, u in ipairs(R.UNITS) do route_levels[#route_levels + 1] = u[1] end
    local nonroute = { "DutyFree", "golf_3holes", "title", "Waterhole_Demo" }
    local pseed = 20261231
    local function prnd(n) pseed = (pseed * 1664525 + 1013904223) % 4294967296; return (pseed // 256) % n + 1 end
    local function prndf(a, b) return a + (prnd(10000) - 1) / 9999 * (b - a) end
    local swept, fbcount = 0, 0
    for i = 1, 80 do
        local extras, coins = {}, {}
        for _ = 1, prnd(5) do
            local lv = prnd(5) == 1 and nonroute[prnd(#nonroute)] or route_levels[prnd(#route_levels)]
            if prnd(2) == 1 then extras[lv] = (extras[lv] or 0) + prnd(6)
            else coins[lv] = (coins[lv] or 0) + prnd(50) * 4 end
        end
        local gate_on = prnd(2) == 1
        local price_on = prnd(2) == 1
        local pol = native_policy(extras, coins, gate_on, prndf(1, 10), price_on, prndf(1, 10),
            (prnd(2) == 1) and 9999 or (25 + prnd(500)))
        R.set_monkey_policy(pol)
        local run = R.new(prnd(1000) + 1, (prnd(2) == 1) and "all" or "kind", 50)
        -- With UI multipliers (<=10) and small packs there is always a proved route; if the random draw
        -- needed repair it must still be checked and deterministic for that seed/settings.
        check(run.checked, "native sweep " .. i .. " unchecked: " .. tostring(run.check_info and run.check_info.why))
        if run.fallback then fbcount = fbcount + 1 end
        swept = swept + 1
    end
    check(swept == 80, "native sweep count wrong")
    print(string.format("native policy sweep: %d policies, %d fallback repairs", swept, fbcount))
    R.set_monkey_policy(nil)

    -- Impossible policy: no map satisfies it; levels=off must stay identity and randomized modes
    -- must report checked=false (so randomizer.lua declines to start rather than accepting a bad route).
    R.set_monkey_policy({ gates = { [60] = 999 } })
    local offbad = R.new(3, "off")
    check(offbad.checked == false and not offbad.fallback, "levels=off impossible policy must be unchecked identity")
    for _, u in ipairs(R.UNITS) do check(offbad.map[u[1]] == u[1], "levels=off changed map under impossible policy") end
    local bad1, bad2 = R.new(5, "all", 2), R.new(5, "all", 2)
    check(bad1.checked == false and bad1.fallback == true, "impossible policy must fall back and report unchecked")
    for s, c in pairs(bad1.map) do check(bad2.map[s] == c, "impossible-policy fallback not deterministic at " .. s) end
    R.set_monkey_policy(nil)
end

-- 5. Exact route transitions used by randomizer.lua.
do
    local run = R.new(9, "off")
    -- Mini-game slot -> title; story slot -> hub/map/next; Watercaves -> Wooing Gloria unless done; FTF -> Dam Busters.
    local function reset(map)
        local r = { seed = 1, levels = "all", map = map, done = {}, seen = {}, played = {}, won = {}, slot = {} }
        for s, c in pairs(map) do r.slot[c] = s end
        return r
    end
    local m = identity_map()
    m.penguins = "Soccer"          -- mini content in story slot still advances the story
    m.Soccer = "penguins"          -- story content in mini slot returns to map
    local r = reset(m)
    local dest, slot = R.leave(r, "Soccer", "title")
    check(r.done.penguins and r.played.Soccer and dest == "penguins2" and slot == "penguins", "mini in story slot must advance")
    local dest2, slot2 = R.leave(r, "penguins", "title")
    check(dest2 == "map" and slot2 == "Soccer", "story content in a mini slot must return to the map")
    check(r.done.Soccer and r.played.penguins, "story content in mini slot should be marked")
    -- Watercaves skip when Wooing Gloria slot is already done
    m = identity_map(); r = reset(m)
    r.done.Waterhole = true
    for _, x in ipairs { "MartyRace", "DrMelman", "RitesOfPassage", "penguins", "penguins2", "ConvoyChase", "Wooing_Gloria", "Morts_Adventure", "VolcanoRave", "FixThePlane" } do r.done[x] = true end
    local d3, s3 = R.leave(r, "Watercaves", "Waterhole")
    check(d3 == "map" and s3 == "Watercaves" and r.done.Watercaves and r.played.Watercaves, "generic exit marks slot")
    -- Fix the Plane to Dam Busters maps to the content in Dam Busters' place
    m = identity_map(); m.Dam_Busters = "DrMelman"; r = reset(m)
    local dftf = R.leave(r, "FixThePlane", "Dam_Busters")
    check(dftf == "DrMelman", "FTF -> Dam Busters must load Dam Busters slot's content")
    -- Waterhole doors: self door marks target slot done; onward uses the Waterhole's own slot chain.
    m = identity_map(); m.Waterhole = "Waterhole"; r = reset(m)
    local dwh, swh = R.leave(r, "Waterhole", "VolcanoRave")
    check(dwh == "VolcanoRave" and swh == "Waterhole" and r.done.Waterhole, "hub door maps target slot")
    m = identity_map(); m.Waterhole = "VolcanoRave"; m.MartyRace = "Waterhole"; r = reset(m)
    r.done.MartyRace = true
    local dself, sself = R.leave(r, "Waterhole", "MartyRace")
    check(dself == "Waterhole" and sself == "MartyRace" and r.done.MartyRace, "self door marks target slot done")
    -- canonical unit aliases, title/map/non-routed names and enter/arrive
    check(R.unit("golf_3holes") == "Golf_minigame" and R.unit("DivingLocation_Waterhole") == "Minigame_Diving_Location_Menu", "unit aliases wrong")
    check(R.unit("title") == nil and R.unit("map") == nil and R.unit("DutyFree") == nil and R.unit("nope") == nil, "non-unit names resolved")
    local er = R.new(11, "all")
    check(R.enter(er, "golf_cake") == er.map.Golf_minigame, "enter golf alias wrong")
    check(R.enter(er, "DivingLocation_RitesOfPassage") == er.map.Minigame_Diving_Location_Menu, "enter diving alias wrong")
    R.arrive(er, "golf_cake"); check(er.seen.Golf_minigame and er.at == "Golf_minigame", "arrive alias wrong")
    -- hub() first branch: after a slot with no NEXT, go to the content in Waterhole's place when BNW is done
    m = identity_map(); m.Waterhole = "VolcanoRave"; m.VolcanoRave = "Waterhole"; r = reset(m)
    r.done.BraveNewWild = true
    local dh = R.leave(r, "Morts_Adventure", "VolcanoRave")
    check(dh == "VolcanoRave" and r.done.Morts_Adventure, "hub branch to Waterhole slot content wrong")
    -- FTF early exit applies after(slot); FTF gate 60 exit maps to Dam Busters' slot content
    m = identity_map(); m.penguins = "FixThePlane"; m.FixThePlane = "penguins"; r = reset(m)
    local de = R.leave(r, "FixThePlane", "Waterhole")
    check(de == m.penguins2 and r.done.penguins and r.played.FixThePlane, "FTF early exit did not follow slot NEXT")
    m = identity_map(); m.Dam_Busters = "DrMelman"; m.DrMelman = "Dam_Busters"; r = reset(m)
    local dg = R.leave(r, "FixThePlane", "Dam_Busters")
    check(dg == "DrMelman" and r.done.FixThePlane and r.played.FixThePlane, "FTF gate 60 exit did not map to Dam Busters slot content")
    -- hub_view flags by slot, level_view flags by played content
    r = reset(identity_map())
    r.done.DrMelman = true
    local hv = R.hub_view(r, "DrMelman")
    check(hv.Dr_Melman_Complete == 2 and hv.Progression_Stage == 6, "hub_view slot flags/stage")
    r.played.RitesOfPassage = true
    local lv = R.level_view(r, "BraveNewWild")
    check(lv.Rites_Complete == 1 and lv.Wilds_Complete == 0, "level_view content flags")
    -- Save/restart/Continue round-trip: snapshot the sidecar fields mid-run and continue identically.
    local function snapshot(x)
        local t = { map = copy(x.map), done = copy(x.done), seen = copy(x.seen), played = copy(x.played), hub = copy(x.hub or {}) }
        return t
    end
    local function restore(t)
        local x = { seed = 1, levels = "all", map = copy(t.map), done = copy(t.done), seen = copy(t.seen), played = copy(t.played), won = {}, slot = {}, hub = copy(t.hub) }
        for s, c in pairs(x.map) do x.slot[c] = s end
        return x
    end
    local start = reset(identity_map())
    start = restore(snapshot(start))
    local at = R.enter(start, "IslandFever")
    R.arrive(start, at)
    local n1 = R.leave(start, at, "Prepare2Launch")
    at = n1; R.arrive(start, at); start.hub = { Progression_Stage = 2 }
    local saved = snapshot(start)
    local cont = restore(saved)
    local n2a = R.leave(start, at, "Prepare2Launch_Plane")
    local n2b = R.leave(cont, at, "Prepare2Launch_Plane")
    check(n2a == n2b, "restored run takes a different route")
    check(start.done.Prepare2Launch and cont.done.Prepare2Launch and cont.played.Prepare2Launch, "restored state did not keep progress")
    check(cont.hub.Progression_Stage == 2, "restored hub view lost")
end

print(failures == 0 and "ok" or (failures .. " failed"))
os.exit(failures == 0 and 0 or 1)
