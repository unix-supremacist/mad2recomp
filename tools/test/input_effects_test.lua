-- Headless checks for the Chaos Mode input effects and the shared effect
-- registry aliases.  No game process: modloader/input/fx are small stubs, and
-- raw layer specs are applied by tools/test/input_override_test.c as well.

local root = arg[0]:match("^(.*)/tools/test/[^/]+$") or "."
package.path = root .. "/mods/lib/?.lua;" .. package.path

local failures = 0
local function check(cond, msg)
    if not cond then
        failures = failures + 1
        io.stderr:write("FAIL: " .. tostring(msg) .. "\n")
    end
end
local function eq(a, b, msg)
    check(a == b, (msg or "") .. " (got " .. tostring(a) .. ", want " .. tostring(b) .. ")")
end

local function tempdir()
    local p = os.tmpname()
    os.remove(p)
    assert(os.execute("mkdir -p '" .. p .. "'") == 0 or true)
    return p
end
local tmp = tempdir()
local function write_file(path, text)
    local f = assert(io.open(path, "w"))
    f:write(text)
    f:close()
end
local function read_file(path)
    local f = io.open(path, "r")
    if not f then return nil end
    local s = f:read("*a")
    f:close()
    return s
end

-- ---- effects registry aliases ------------------------------------------------
local Effects = require("effects")
do
    local clock, applied, cleared = 0, {}, {}
    local r = Effects.new(function() return clock end)
    r.register {
        name = "alpha", display = "Alpha", aliases = { "AliasA" }, min_ms = 100, max_ms = 100,
        apply = function(e) applied[#applied + 1] = e.name end,
        clear = function() cleared[#cleared + 1] = true end,
    }
    eq(r.resolve("AliasA"), "alpha", "alias resolves")
    eq(r.get("AliasA"), r.get("alpha"), "get through alias")
    eq(r.trigger("AliasA"), true, "trigger through alias")
    check(r.is_active("alpha") and r.is_active("AliasA"), "active under both names")
    r.set_display("AliasA", "Changed")
    eq(r.get("alpha").current_display, "Changed", "set_display through alias")
    check(not pcall(function() r.register { name = "beta", aliases = { "AliasA" } } end), "duplicate alias rejected")
    check(not pcall(function() r.register { name = "gamma", aliases = { "x", "x" } } end), "duplicate alias within one registration rejected")
    clock = 50
    eq(r.remaining_ms("AliasA"), 50, "remaining through alias")
    clock = 100
    eq(r.tick(), 1, "alias effect expires")
    check(not r.is_active("alpha") and not r.is_active("AliasA"), "expired under both names")
    eq(#applied, 1, "applied once")
    eq(#cleared, 1, "cleared once")
    check(r.unregister("AliasA"), "unregister through alias")
    eq(r.get("alpha"), nil, "unregistered canonical")
    eq(r.resolve("AliasA"), nil, "alias removed with unregister")
    local ok = r.trigger("AliasA")
    eq(ok, false, "missing alias does not trigger")
end

-- ---- chaos harness -----------------------------------------------------------
local now, play = 0, true
local layers, next_handle = {}, 1
local function reset_input()
    layers, next_handle = {}, 1
end
local function active_layers()
    local list = {}
    for h, l in pairs(layers) do list[#list + 1] = { handle = h, spec = l.spec, order = l.order } end
    table.sort(list, function(a, b) return a.order < b.order end)
    return list
end
local function only_layer()
    local list = active_layers()
    eq(#list, 1, "expected one active override layer")
    return list[1] and list[1].spec or {}
end

input = {
    buttons = {
        DPAD_UP = 0x0001, DPAD_DOWN = 0x0002, DPAD_LEFT = 0x0004, DPAD_RIGHT = 0x0008,
        START = 0x0010, BACK = 0x0020, LEFT_THUMB = 0x0040, RIGHT_THUMB = 0x0080,
        LB = 0x0100, RB = 0x0200, A = 0x1000, B = 0x2000, X = 0x4000, Y = 0x8000,
    },
    blocks = {
        LEFT_UP = 0x0001, LEFT_DOWN = 0x0002, LEFT_LEFT = 0x0004, LEFT_RIGHT = 0x0008,
        RIGHT_UP = 0x0010, RIGHT_DOWN = 0x0020, RIGHT_LEFT = 0x0040, RIGHT_RIGHT = 0x0080,
    },
    key_down = function() return false end,
}
local function copy_table(t)
    local c = {}
    for k, v in pairs(t) do
        if type(v) == "table" then c[k] = copy_table(v) else c[k] = v end
    end
    return c
end
function input.add_override(spec)
    assert(type(spec) == "table", "override spec must be a table")
    local h = next_handle
    next_handle = next_handle + 1
    layers[h] = { spec = copy_table(spec), order = h }
    return h
end
function input.remove_override(h)
    if layers[h] == nil then return false end
    layers[h] = nil
    return true
end

fx = { set = function() end }
gfx = { load = function() return nil end }
sound = {
    load = function() return nil end, play = function() return 1 end, duration = function() return 0 end,
    playing = function() return false end, stop = function() return false end, release = function() return false end,
}
cheatvars = { state = function() return 0 end, lend = function() end, who = function() return "" end }
log = function() end
modloader = {
    time_ms = function() return now end,
    in_play = function() return play end,
    data_path = function(name) return tmp .. "/" .. name end,
    mods_dir = function() return root .. "/mods" end,
    events = function() return {} end,
    on = function() end,
    files = function() return {} end,
    time_scale = function() end,
    shuffle_objects = function() end,
    module_base = function() return nil end,
}

local function load_mod(cfg_text)
    local p = tmp .. "/chaos.cfg"
    if cfg_text then write_file(p, cfg_text) else os.remove(p) end
    reset_input()
    now, play = 0, true
    for _, name in ipairs { "effects", "settings", "world_effects", "level", "media_status" } do package.loaded[name] = nil end
    local mod = dofile(root .. "/mods/chaos.lua")
    mod.init()
    mod.on_frame(0)
    return mod
end
local function advance(mod, ms)
    while ms > 0 do
        local step = math.min(100, ms)
        now = now + step
        mod.on_frame(step / 1000)
        ms = ms - step
    end
end

-- Fresh defaults.
local mod = load_mod(nil)
local cfg = mod.config()
local E = mod.effects
math.randomseed(1234567)

-- Existing recomp extras stay available.
for _, name in ipairs { "ButtonSwap", "SwapDpad", "SwapSticks", "StickDrift", "Jitter", "AxisLock", "EightWays", "Lag", "ButtonInvert", "Phantom" } do
    check(E.get(name) ~= nil, "extra effect preserved: " .. name)
end

-- The ten source effect IDs map to canonical effect names and displays.
local source = {
    JoystickReversal = { "Reversed", "Reversed Controls", 10000, 20000 },
    StickPercentLimit = { "StickLimit", "Limited Stick Range", 10000, 20000 },
    SwapAB = { "SwapAB", "Swapped A/B", 10000, 20000 },
    SwapXY = { "SwapXY", "Swapped X/Y", 10000, 20000 },
    RandomPressStart = { "RandomPressStart", "Phantom Start Presses", 60000, 60000 },
    RandomPressA = { "RandomPressA", "Phantom A Presses", 60000, 60000 },
    RandomPressB = { "RandomPressB", "Phantom B Presses", 60000, 60000 },
    PressY = { "PressY", "Phantom Y Presses", 60000, 60000 },
    PressX = { "PressX", "Phantom X Presses", 60000, 60000 },
    StickDirectionDisable = { "NoDirection", "Disabled Stick Direction", 60000, 60000 },
}
for id, row in pairs(source) do
    local canonical, display, lo, hi = row[1], row[2], row[3], row[4]
    eq(E.resolve(id), canonical, "source ID " .. id .. " resolves")
    local e = E.get(id)
    check(e ~= nil, "source effect exists: " .. id)
    if e then
        eq(e.name, canonical, "canonical name for " .. id)
        eq(e.display, display, "display for " .. id)
        eq(e.min_ms, lo, "default min duration for " .. id)
        eq(e.max_ms, hi, "default max duration for " .. id)
        eq(e.weight, 10, "default weight for " .. id)
        eq(cfg["w_" .. canonical], 10, "config default weight for " .. id)
    end
end
eq(cfg.input_broadcast, true, "default broadcast")
eq(cfg.input_player, 0, "default player index")
check(cfg.rev_lx and cfg.rev_ly and cfg.rev_rx and cfg.rev_ry, "all reversal axes eligible by default")
eq(cfg.stick_min_percent, 10, "stick min percent default")
eq(cfg.stick_max_percent, 70, "stick max percent default")
check(cfg.stick_l and cfg.stick_r, "stick limits affect both sticks by default")
eq(cfg.press_start_min_ms, 2000, "press start min interval default")
eq(cfg.press_start_max_ms, 15000, "press start max interval default")
eq(cfg.press_a_min_ms, 1000, "press A min interval default")
eq(cfg.press_a_max_ms, 5000, "press A max interval default")
eq(cfg.press_b_min_ms, 1000, "press B min interval default")
eq(cfg.press_b_max_ms, 2000, "press B max interval default")
eq(cfg.press_y_interval_ms, 1000, "press Y interval default")
eq(cfg.press_x_min_ms, 10000, "press X min interval default")
eq(cfg.press_x_max_ms, 20000, "press X max interval default")
for _, k in ipairs { "press_start_duration_ms", "press_a_duration_ms", "press_b_duration_ms", "press_y_duration_ms", "press_x_duration_ms", "stick_disable_duration_ms" } do
    eq(cfg[k], 60000, "fixed duration default " .. k)
end

-- Reversal: 1-2 eligible axes, source labels, random fresh choice.
do
    local seen_counts = {}
    for i = 1, 100 do
        E.clear_all()
        E.trigger("JoystickReversal")
        local e = E.get("Reversed")
        local labels, flags = {}, {}
        for label, key in string.gmatch(e.current_display, "([%a]+ [XY])") do labels[#labels + 1] = label end
        for _, key in ipairs { "invert_lx", "invert_ly", "invert_rx", "invert_ry" } do if e.pad[key] then flags[#flags + 1] = key end end
        check(#flags >= 1 and #flags <= 2, "reversal picks 1-2 axes")
        eq(#labels, #flags, "reversal display label count matches flags")
        check(e.current_display:match("^Reversed Controls") ~= nil, "reversal display prefix")
        seen_counts[#flags] = true
    end
    check(seen_counts[1] and seen_counts[2], "reversal produces both 1-axis and 2-axis picks")
    E.clear_all()
    eq(E.remaining_ms("Reversed"), nil, "cleared after loop")
end

-- One active layer check with default targeting (all controllers, keyboard reach).
E.clear_all()
now = 0
mod.on_frame(0)
check(E.trigger("SwapAB"), "SwapAB triggers")
mod.on_frame(0)
local spec = only_layer()
eq(spec.swap_ab, true, "SwapAB spec")
eq(spec.player, nil, "default broadcast leaves player unset")
eq(spec.keyboard, nil, "keyboard reach preserved")
eq(E.get("SwapAB").current_display, "Swapped A/B", "SwapAB display")
local rem = E.remaining_ms("SwapAB")
check(rem and rem >= 10000 and rem <= 20000, "SwapAB default duration range")
E.clear("SwapAB")
mod.on_frame(0)
eq(#active_layers(), 0, "clear removes override layer")

-- SwapXY and StickLimit transforms.
E.trigger("SwapXY")
mod.on_frame(0)
spec = only_layer()
eq(spec.swap_xy, true, "SwapXY spec")
eq(E.get("SwapXY").current_display, "Swapped X/Y", "SwapXY display")
E.clear_all()
mod.on_frame(0)
E.trigger("StickPercentLimit")
local sl = E.get("StickLimit")
check(sl.pad.scale_l ~= nil and sl.pad.scale_r ~= nil, "stick limit affects both sticks")
check(math.abs(sl.pad.scale_l - sl.pad.scale_r) < 1e-12, "stick limit uses one percent on both sticks")
local pct = sl.pad.scale_l * 100
check(pct >= 10 - 1e-6 and pct <= 70 + 1e-6 and math.abs(pct - math.floor(pct + 0.5)) < 1e-6, "stick limit percent range/integer")
check(sl.pad.scale_l < 0.99, "stick limit scales down")
mod.on_frame(0)
spec = only_layer()
eq(spec.scale_l, sl.pad.scale_l, "stick limit layer scale_l")
eq(spec.scale_r, sl.pad.scale_r, "stick limit layer scale_r")
eq(sl.current_display, "Limited Stick Range", "stick limit display")
E.clear_all()

-- Disabled stick direction: all 8 left/right stick + cardinal labels and bits.
do
    local want = {
        [input.blocks.LEFT_UP] = "Disabled Stick Direction (left stick, up)",
        [input.blocks.LEFT_DOWN] = "Disabled Stick Direction (left stick, down)",
        [input.blocks.LEFT_LEFT] = "Disabled Stick Direction (left stick, left)",
        [input.blocks.LEFT_RIGHT] = "Disabled Stick Direction (left stick, right)",
        [input.blocks.RIGHT_UP] = "Disabled Stick Direction (right stick, up)",
        [input.blocks.RIGHT_DOWN] = "Disabled Stick Direction (right stick, down)",
        [input.blocks.RIGHT_LEFT] = "Disabled Stick Direction (right stick, left)",
        [input.blocks.RIGHT_RIGHT] = "Disabled Stick Direction (right stick, right)",
    }
    local seen = {}
    for i = 1, 200 do
        E.clear_all()
        check(E.trigger("StickDirectionDisable"), "stick direction alias triggers")
        local e = E.get("NoDirection")
        local bit = e.pad.block_stick_directions
        eq(e.current_display, want[bit], "stick direction label for bit " .. tostring(bit))
        seen[bit] = true
    end
    local n = 0
    for _ in pairs(seen) do n = n + 1 end
    eq(n, 8, "all eight stick directions reachable")
    E.clear_all()
end

-- Custom config: targeting, eligibility, ranges, durations and weights.
local custom = [[
input_broadcast=0
input_player=2
w_Reversed=37
rev_lx=1
rev_ly=0
rev_rx=0
rev_ry=0
rev_min_ms=1200
rev_max_ms=1200
stick_min_percent=25
stick_max_percent=25
stick_l=1
stick_r=0
stick_min_ms=1100
stick_max_ms=1100
swap_ab_min_ms=1300
swap_ab_max_ms=1300
swap_xy_min_ms=1400
swap_xy_max_ms=1400
press_start_min_ms=900
press_start_max_ms=900
press_start_duration_ms=2500
press_a_min_ms=1000
press_a_max_ms=1000
press_a_duration_ms=2500
press_b_min_ms=1100
press_b_max_ms=1100
press_b_duration_ms=2500
press_y_interval_ms=800
press_y_duration_ms=2500
press_x_min_ms=1200
press_x_max_ms=1200
press_x_duration_ms=2500
stick_disable_duration_ms=1150
]]
mod = load_mod(custom)
cfg = mod.config()
E = mod.effects
eq(cfg.input_broadcast, false, "custom broadcast off")
eq(cfg.input_player, 2, "custom player index")
eq(E.get("Reversed").weight, 37, "configured weight reaches descriptor")
eq(E.get("Reversed").min_ms, 1200, "configured reversal min duration")
eq(E.get("Reversed").max_ms, 1200, "configured reversal max duration")
eq(E.get("StickLimit").pad, nil, "no stale pad")
E.trigger("JoystickReversal")
local re = E.get("Reversed")
eq(re.current_display, "Reversed Controls (left X)", "configured eligibility restricts reversal")
eq(re.pad.invert_lx, true, "only left X flag")
eq(re.pad.invert_ly, nil, "left Y not flagged")
eq(re.pad.invert_rx, nil, "right X not flagged")
eq(re.pad.invert_ry, nil, "right Y not flagged")
mod.on_frame(0)
spec = only_layer()
eq(spec.player, 2, "controller targeting honored")
eq(spec.invert_lx, true, "layer gets reversal transform")
eq(E.remaining_ms("Reversed"), 1200, "configured duration used")
advance(mod, 1199)
check(E.is_active("Reversed"), "status active one ms before configured expiry")
advance(mod, 1)
check(not E.is_active("Reversed"), "configured expiry clears effect")
eq(#active_layers(), 0, "configured expiry removes layer")

E.trigger("StickPercentLimit")
local sl2 = E.get("StickLimit")
check(math.abs(sl2.pad.scale_l - 0.25) < 1e-12, "fixed 25 percent scale_l")
eq(sl2.pad.scale_r, nil, "right stick excluded")
mod.on_frame(0)
spec = only_layer()
eq(spec.scale_l, 0.25, "layer fixed scale_l")
eq(spec.scale_r, nil, "layer right scale omitted")
eq(spec.player, 2, "stick limit target")
E.clear_all()

-- Reversal with no eligible axes follows source: none, no crash.
for _, k in ipairs { "rev_lx", "rev_ly", "rev_rx", "rev_ry" } do cfg[k] = false end
E.trigger("JoystickReversal")
eq(E.get("Reversed").current_display, "Reversed Controls (none)", "no eligible axes display")
eq(next(E.get("Reversed").pad), nil, "no eligible axes flags")
E.clear_all()
for _, k in ipairs { "rev_lx", "rev_ly", "rev_rx", "rev_ry" } do cfg[k] = true end

-- Period button presses: interval, 150 ms pulse, target and fixed duration.
local presses = {
    { "RandomPressStart", "Phantom Start Presses", input.buttons.START, 900 },
    { "RandomPressA", "Phantom A Presses", input.buttons.A, 1000 },
    { "RandomPressB", "Phantom B Presses", input.buttons.B, 1100 },
    { "PressY", "Phantom Y Presses", input.buttons.Y, 800 },
    { "PressX", "Phantom X Presses", input.buttons.X, 1200 },
}
for _, row in ipairs(presses) do
    local name, display, button, interval = row[1], row[2], row[3], row[4]
    mod = load_mod(custom)
    E = mod.effects
    math.randomseed(12345)
    eq(E.get(name).min_ms, 2500, name .. " configured duration")
    eq(E.get(name).max_ms, 2500, name .. " configured max duration")
    eq(E.get(name).display, display, name .. " display")
    check(E.trigger(name), name .. " triggers")
    mod.on_frame(0)
    eq(#active_layers(), 0, name .. " waits before first pulse")
    advance(mod, interval - 1)
    eq(#active_layers(), 0, name .. " no pulse before interval")
    advance(mod, 1)
    spec = only_layer()
    eq(spec.force_hold_buttons, button, name .. " pulse button")
    eq(spec.player, 2, name .. " pulse target")
    eq(spec.keyboard, nil, name .. " preserves keyboard reach")
    eq(E.get(name).current_display, display, name .. " active display")
    advance(mod, 149)
    eq(#active_layers(), 1, name .. " pulse held for 150 ms")
    advance(mod, 1)
    eq(#active_layers(), 0, name .. " pulse released after 150 ms")
    local left = 2500 - now
    if left > 0 then advance(mod, left) end
    check(not E.is_active(name), name .. " fixed duration expires")
    eq(#active_layers(), 0, name .. " no layer after expiry")
end

-- The old generic Phantom still exists and is unchanged.
mod = load_mod(nil)
E = mod.effects
E.trigger("Phantom")
mod.on_frame(0)
check(E.get("Phantom").current_display:match("^Phantom Presses: ") ~= nil, "generic Phantom display kept")
E.clear_all()

os.execute("rm -rf '" .. tmp .. "'")
if failures > 0 then
    io.stderr:write(string.format("%d input effects check(s) failed\n", failures))
    os.exit(1)
end
print("input effects checks passed")
