-- Controller Remap: every button, trigger and stick direction can count as any other one. For the controller only (the game's own keys have their
-- place in Options > Controller). It comes before everything else that changes the controls, so Chaos Mode works on top of it.
local mod = { id = "controller_remap", name = "Controller Remap", version = "1.0" }
local settings = require("settings")

local TITLES = {
    A = "A", B = "B", X = "X", Y = "Y", LB = "LB", RB = "RB", LT = "Left trigger", RT = "Right trigger", START = "Start", BACK = "Back / View",
    L3 = "Left stick pressed", R3 = "Right stick pressed", DPAD_UP = "D-pad up", DPAD_DOWN = "D-pad down", DPAD_LEFT = "D-pad left", DPAD_RIGHT = "D-pad right",
    LEFT_UP = "Left stick up", LEFT_DOWN = "Left stick down", LEFT_LEFT = "Left stick left", LEFT_RIGHT = "Left stick right",
    RIGHT_UP = "Right stick up", RIGHT_DOWN = "Right stick down", RIGHT_LEFT = "Right stick left", RIGHT_RIGHT = "Right stick right", NONE = "nothing",
}
local GROUPS = {
    { "Buttons", { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "L3", "R3", "BACK", "START" } },
    { "D-pad", { "DPAD_UP", "DPAD_DOWN", "DPAD_LEFT", "DPAD_RIGHT" } },
    { "Left stick", { "LEFT_UP", "LEFT_DOWN", "LEFT_LEFT", "LEFT_RIGHT" } },
    { "Right stick", { "RIGHT_UP", "RIGHT_DOWN", "RIGHT_LEFT", "RIGHT_RIGHT" } },
}
-- what a control can count as: those the game knows, in the order one steps through them
local TARGETS = { "A", "B", "X", "Y", "LB", "START", "DPAD_UP", "DPAD_DOWN", "DPAD_LEFT", "DPAD_RIGHT", "LEFT_UP", "LEFT_DOWN", "LEFT_LEFT", "LEFT_RIGHT",
    "RIGHT_UP", "RIGHT_DOWN", "RIGHT_LEFT", "RIGHT_RIGHT", "RB", "LT", "RT", "L3", "R3", "BACK", "NONE" }
local place = {}
for i, t in ipairs(TARGETS) do place[t] = i end

local cfg, layer

local function defaults()
    local d = { on = true }
    for _, g in ipairs(GROUPS) do for _, c in ipairs(g[2]) do d[c] = c end end
    return d
end
local function apply()
    local map, n = {}, 0
    if cfg.on then
        for _, g in ipairs(GROUPS) do for _, c in ipairs(g[2]) do if cfg[c] ~= c then map[c] = cfg[c]; n = n + 1 end end end
    end
    local spec = { remap = map, keyboard = false }          -- the layer stays, empty or not: the first one made is the first one done
    if layer then input.update_override(layer, spec) else layer = input.add_override(spec) end
    return n
end

function mod.init()
    cfg = settings.load("controller_remap.cfg", defaults())
    for _, g in ipairs(GROUPS) do for _, c in ipairs(g[2]) do if not place[cfg[c]] then cfg[c] = c end end end
    local n = apply()
    log("Controller Remap: " .. n .. " changed")
end

local function render(ui)
    ui.section("Controller Remap")
    ui.hint("What each part of the controller counts as. The game does not use RB, the triggers and the pressed sticks by itself; Back opens the achievements. This menu is not affected.")
    cfg.on = ui.checkbox_row("On", cfg.on)
    if ui.button_row("Everything back as it was") then settings.reset(cfg) end
    for _, g in ipairs(GROUPS) do
        ui.space(4)
        ui.section(g[1])
        for _, c in ipairs(g[2]) do
            local k = ui.prop_int_row(TITLES[c] .. ": " .. (cfg[c] == c and "as it is" or TITLES[cfg[c]]), place[cfg[c]], 1, #TARGETS, 1)
            cfg[c] = TARGETS[k] or c
        end
    end
    apply()
    settings.keep(cfg)
end

mod.page = { title = "Controller Remap", render = render }
return mod
