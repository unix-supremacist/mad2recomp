-- lua5.4 tools/test/romhack_route_sync_test.lua
-- Loads mods/romhack_loader.lua against mocked host modules and checks that the route policy receives
-- the complete native romhack policy: all six gate thresholds, per-level extra monkeys and coin values,
-- effective 25-coin song price, gate-scaled/Pietro flag, ready gating and cleanup on disable/unload.
package.path = (arg[0]:match("(.*)/tools/test/") or ".") .. "/mods/lib/?.lua;" .. package.path
local route = require("route")
local failures = 0
local function check(cond, msg)
    if not cond then failures = failures + 1; io.stderr:write("FAIL: " .. tostring(msg) .. "\n") end
end

local cfg
package.loaded["settings"] = {
    load = function(name, defaults)
        check(name == "romhack_loader.cfg", "unexpected settings file " .. tostring(name))
        cfg = {}
        for k, v in pairs(defaults) do cfg[k] = v end
        return cfg
    end,
    keep = function() end,
}

local mock = {
    placements_data = {},
    policy_data = { ready = false, price_tiers = { [5] = 5, [10] = 10, [25] = 25, [50] = 50 },
        gate_thresholds = { [10] = 10, [20] = 20, [30] = 30, [40] = 40, [60] = 60, [100] = 100 } },
    reload_result = true,
    packs_data = {},
    calls = {},
}
function mock.log() end
function mock.reload() return mock.reload_result end
function mock.packs() return mock.packs_data end
function mock.set_pack(id, on) mock.calls[#mock.calls + 1] = { "set_pack", id, on } end
function mock.enabled(on) mock.calls[#mock.calls + 1] = { "enabled", on } end
function mock.set_price_policy(on, mult, cap) mock.calls[#mock.calls + 1] = { "price", on, mult, cap } end
function mock.set_gate_policy(on, mult) mock.calls[#mock.calls + 1] = { "gate", on, mult } end
function mock.pack_enabled_pref() return true end
function mock.set_pack_pref() end
function mock.placements() return mock.placements_data end
function mock.policy() return mock.policy_data end
package.loaded["romhack"] = mock
_G.romhack = mock
local called_events = {}
_G.modloader = { on = function(ev) called_events[ev] = true end }

local loader = dofile((arg[0]:match("(.*)/tools/test/") or ".") .. "/mods/romhack_loader.lua")
check(loader.id == "romhack_loader", "loader module did not return its mod table")

-- Initial load: vanilla policy with a ready=false host policy and placements in routed and aliased levels.
mock.placements_data = {
    { level = "Waterhole", kind = "monkey", value = 1, enabled = true },
    { level = "Waterhole", kind = "monkey", value = 1, enabled = true },
    { level = "FixThePlane", kind = "monkey", value = 1, enabled = true },
    { level = "DivingLocation_Waterhole", kind = "monkey", value = 1, enabled = true },
    { level = "IslandFever", kind = "coin", value = 7, enabled = true },
    { level = "IslandFever", kind = "coin", value = 3, enabled = true },
    { level = "golf_3holes", kind = "coin", value = 2, enabled = true },
    { level = "DutyFree", kind = "coin", value = 99, enabled = true },
    { level = "Waterhole", kind = "monkey", value = 1, enabled = false },
}
loader.init()
check(called_events["romhack_collected"], "init did not register the collection event")
check(route.gate_threshold() == 60 and route.gate_threshold(10) == 10, "vanilla gate threshold wrong at init")
check(route.monkeys("Waterhole") == 27, "Waterhole extra monkeys not synced")
check(route.monkeys("FixThePlane") == 1 and route.monkeys("Minigame_Diving_Location_Menu") == 1, "aliased extra monkeys not synced")
check(route.coins("IslandFever") == 110 and route.coins("Golf_minigame") == 2 and route.coins("DutyFree") == 0, "extra coin values not synced")
local p = route.MONKEY_POLICY
check(p and p.price25 == 25 and p.gate_scaled == false, "initial policy price/scale fields wrong")
local idmap = {}; for _, u in ipairs(route.UNITS) do idmap[u[1]] = u[1] end
check(route.check(idmap), "initial synced policy should admit the identity route")

-- Host policy becomes ready with scaled gates and price; on_frame (periodic poll) must resync all fields.
mock.policy_data = {
    ready = true,
    price_tiers = { [5] = 7, [10] = 14, [25] = 31, [50] = 62 },
    gate_thresholds = { [10] = 12, [20] = 25, [30] = 37, [40] = 48, [60] = 71, [100] = 100 },
}
for _ = 1, 30 do loader.on_frame() end
check(route.gate_threshold(10) == 12 and route.gate_threshold(20) == 25 and route.gate_threshold(30) == 37
    and route.gate_threshold(40) == 48 and route.gate_threshold() == 71 and route.gate_threshold(100) == 100,
    "all six effective gate thresholds not synced")
check(route.MONKEY_POLICY.price25 == 31, "effective 25-coin song price not synced")
check(route.MONKEY_POLICY.gate_scaled == false, "gate scaling must stay off while gate_enabled is off")

-- Gate scaling on: route policy must record gate_scaled and be removed while the host policy is not ready.
cfg.gate_enabled = true
cfg.gate_multiplier = 1.5
for _ = 1, 30 do loader.on_frame() end
check(route.MONKEY_POLICY and route.MONKEY_POLICY.gate_scaled == true, "gate scaling flag not synced")
check(route.gate_threshold(60) == 71, "gate threshold lost when scaling turned on")
mock.policy_data.ready = false
for _ = 1, 30 do loader.on_frame() end
check(route.MONKEY_POLICY == nil, "route must use vanilla policy until scaled thresholds are ready")
check(route.gate_threshold() == 60 and route.monkeys("Waterhole") == 25, "unready host did not restore vanilla route policy")
mock.policy_data.ready = true
for _ = 1, 30 do loader.on_frame() end
check(route.gate_threshold() == 71 and route.monkeys("Waterhole") == 27, "ready host did not restore scaled route policy")

-- Price tier change alone is detected by the periodic signature poll.
mock.policy_data.price_tiers[25] = 40
for _ = 1, 30 do loader.on_frame() end
check(route.MONKEY_POLICY.price25 == 40, "changed price tier not resynced")

-- Disabling the loader restores the vanilla route policy; unloading clears it and turns host policies off.
cfg.enabled = false
for _ = 1, 30 do loader.on_frame() end
check(route.MONKEY_POLICY == nil, "disabled loader did not clear route policy")
cfg.enabled = true
for _ = 1, 30 do loader.on_frame() end
check(route.MONKEY_POLICY ~= nil, "re-enabled loader did not resync route policy")
mock.calls = {}
loader.on_unload()
check(route.MONKEY_POLICY == nil, "unload did not clear route policy")
local saw_enabled_off, saw_price_off, saw_gate_off = false, false, false
for _, c in ipairs(mock.calls) do
    if c[1] == "enabled" and c[2] == false then saw_enabled_off = true end
    if c[1] == "price" and c[2] == false then saw_price_off = true end
    if c[1] == "gate" and c[2] == false then saw_gate_off = true end
end
check(saw_enabled_off and saw_price_off and saw_gate_off, "unload did not disable host romhack policies")

print(failures == 0 and "ok" or (failures .. " failed"))
os.exit(failures == 0 and 0 or 1)
