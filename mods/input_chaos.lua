-- Input Chaos (recomp Lua mod).
-- Port of mad2inputeffectsmod (10 input effects), mad2chaosmod (weighted
-- random director) and mad2effectshud (bottom-right active-effects HUD).
--
-- Effects are applied through the modloader's generic layered input override
-- API (input.add_override/update_override/remove_override). Overrides affect
-- only the game-facing XInput state; input.gamepad() stays raw so Input
-- Display continues to show what the player is physically pressing.

local mod = { id = "input_chaos", name = "Input Chaos", version = "1.0" }
local Effects = require("effects")
local effects = Effects.new()

local BUTTONS = input.buttons or {
    DPAD_UP = 0x0001, DPAD_DOWN = 0x0002, DPAD_LEFT = 0x0004, DPAD_RIGHT = 0x0008,
    START = 0x0010, BACK = 0x0020, LEFT_THUMB = 0x0040, RIGHT_THUMB = 0x0080,
    LB = 0x0100, RB = 0x0200, A = 0x1000, B = 0x2000, X = 0x4000, Y = 0x8000,
}
local BLOCKS = input.blocks or {
    LEFT_UP = 0x0001, LEFT_DOWN = 0x0002, LEFT_LEFT = 0x0004, LEFT_RIGHT = 0x0008,
    RIGHT_UP = 0x0010, RIGHT_DOWN = 0x0020, RIGHT_LEFT = 0x0040, RIGHT_RIGHT = 0x0080,
}

local WEIGHT_DEFAULTS = {
    JoystickReversal = 10, StickPercentLimit = 10, SwapAB = 10, SwapXY = 10,
    RandomPressStart = 10, RandomPressA = 10, RandomPressB = 10,
    PressY = 10, PressX = 10, StickDirectionDisable = 10,
}
local CFG_PATH = modloader.data_path("input_chaos.cfg")
local PULSE_MS = 150
local STICK_LIMIT_MIN_PCT = 10
local STICK_LIMIT_MAX_PCT = 70

local cfg = {}
local state = { status = "Ready.", chaos_next_at = nil }
local effect_list = {}

local function default_cfg()
    local c = {
        chaos_enabled = false,
        chaos_min_s = 5,
        chaos_max_s = 15,
        show_hud = true,
        hud_scale = 2,
        hud_margin_right = 20,
        hud_margin_bottom = 20,
    }
    for name, w in pairs(WEIGHT_DEFAULTS) do c["w_" .. name] = w end
    return c
end

local function load_cfg()
    cfg = default_cfg()
    local f = io.open(CFG_PATH, "r")
    if not f then return end
    for line in f:lines() do
        local k, v = line:match("^%s*([%w_]+)%s*=%s*(.-)%s*$")
        if k and cfg[k] ~= nil then
            if type(cfg[k]) == "boolean" then
                cfg[k] = (v == "1" or v == "true")
            elseif type(cfg[k]) == "number" then
                local n = tonumber(v)
                if n then cfg[k] = n end
            end
        end
    end
    f:close()
    if cfg.chaos_min_s < 1 then cfg.chaos_min_s = 1 end
    if cfg.chaos_max_s < cfg.chaos_min_s then cfg.chaos_max_s = cfg.chaos_min_s end
    if cfg.hud_scale < 1 then cfg.hud_scale = 1 end
    if cfg.hud_scale > 4 then cfg.hud_scale = 4 end
end

local function save_cfg()
    local f = io.open(CFG_PATH, "w")
    if not f then return end
    local keys = {}
    for k in pairs(cfg) do keys[#keys + 1] = k end
    table.sort(keys)
    for _, k in ipairs(keys) do
        local v = cfg[k]
        if type(v) == "boolean" then v = v and "1" or "0" end
        f:write(k .. "=" .. tostring(v) .. "\n")
    end
    f:close()
end

local function set_status(msg)
    state.status = msg
    log("Input Chaos: " .. msg)
end

local function rand_int(lo, hi)
    lo = math.floor(lo)
    hi = math.floor(hi)
    if hi <= lo then return lo end
    return lo + math.random(0, hi - lo)
end

local function replace_layer(e, spec)
    if e.layer then
        input.remove_override(e.layer)
        e.layer = nil
    end
    e.layer = input.add_override(spec)
    return e.layer
end

local function clear_layer(e)
    if e.layer then
        input.remove_override(e.layer)
        e.layer = nil
    end
end

-- ---------------------------------------------------------------------------
-- JoystickReversal: invert 1-2 randomly chosen stick axes.
-- ---------------------------------------------------------------------------
local REVERSAL_AXES = {
    { name = "left X", field = "invert_lx" },
    { name = "left Y", field = "invert_ly" },
    { name = "right X", field = "invert_rx" },
    { name = "right Y", field = "invert_ry" },
}

local function apply_reversal(e, eff_api)
    local eligible = {}
    for _, axis in ipairs(REVERSAL_AXES) do eligible[#eligible + 1] = axis end
    local picked = {}
    local ov = {}
    if #eligible > 0 then
        local pick_count = (#eligible >= 2) and (1 + math.random(0, 1)) or 1
        for i = 1, pick_count do
            local j = math.random(i, #eligible)
            eligible[i], eligible[j] = eligible[j], eligible[i]
        end
        for i = 1, pick_count do
            local axis = eligible[i]
            ov[axis.field] = true
            picked[#picked + 1] = axis.name
        end
    end
    replace_layer(e, ov)
    local name = string.format("Reversed Controls (%s)", #picked > 0 and table.concat(picked, ", ") or "none")
    eff_api.set_display(e.name, name)
    log("JoystickReversal applied (" .. (#picked > 0 and table.concat(picked, ", ") or "none") .. ")")
end

local function clear_reversal(e)
    clear_layer(e)
    log("JoystickReversal cleared")
end

-- ---------------------------------------------------------------------------
-- StickPercentLimit: scale one or both sticks to a random percentage.
-- ---------------------------------------------------------------------------
local function apply_stick_limit(e, eff_api)
    local percent = rand_int(STICK_LIMIT_MIN_PCT, STICK_LIMIT_MAX_PCT)
    local scale = percent / 100.0
    replace_layer(e, { scale_l = scale, scale_r = scale })
    eff_api.set_display(e.name, "Limited Stick Range")
    log(string.format("StickPercentLimit applied (%d%%)", percent))
end

local function clear_stick_limit(e)
    clear_layer(e)
    log("StickPercentLimit cleared")
end

-- ---------------------------------------------------------------------------
-- SwapAB / SwapXY.
-- ---------------------------------------------------------------------------
local function apply_swap_ab(e)
    replace_layer(e, { swap_ab = true })
    log("SwapAB applied")
end

local function clear_swap_ab(e)
    clear_layer(e)
    log("SwapAB cleared")
end

local function apply_swap_xy(e)
    replace_layer(e, { swap_xy = true })
    log("SwapXY applied")
end

local function clear_swap_xy(e)
    clear_layer(e)
    log("SwapXY cleared")
end

-- ---------------------------------------------------------------------------
-- Periodic phantom button presses (RandomPressStart/A/B, PressY, PressX).
-- One frame-driven timer per effect: wait a random interval, hold the button
-- for PULSE_MS via an override layer, release, repeat until cleared.
-- ---------------------------------------------------------------------------
local function make_periodic_press(name, display, button, min_interval_ms, max_interval_ms, weight)
    local function apply(e)
        clear_layer(e)
        e.pending_at = modloader.time_ms() + rand_int(min_interval_ms, max_interval_ms)
        e.pulse_until = nil
        log(string.format("%s applied (interval=[%d,%d]ms)", name, min_interval_ms, max_interval_ms))
    end
    local function clear(e)
        clear_layer(e)
        e.pending_at = nil
        e.pulse_until = nil
        log(name .. " cleared")
    end
    local function tick(e, eff_api, now)
        if not eff_api.is_active(name) then return end
        if e.pulse_until then
            if now >= e.pulse_until then
                clear_layer(e)
                e.pulse_until = nil
                e.pending_at = now + rand_int(min_interval_ms, max_interval_ms)
            end
        elseif e.pending_at and now >= e.pending_at then
            e.layer = input.add_override({ force_hold_buttons = button })
            e.pulse_until = now + PULSE_MS
            e.pending_at = nil
        end
    end
    return {
        name = name, display = display, weight = weight,
        min_ms = 60000, max_ms = 60000,
        apply = apply, clear = clear, tick = tick,
    }
end

-- ---------------------------------------------------------------------------
-- StickDirectionDisable: block one random stick direction.
-- ---------------------------------------------------------------------------
local STICK_DIRECTIONS = {
    { name = "left", blocks = { BLOCKS.LEFT_UP, BLOCKS.LEFT_DOWN, BLOCKS.LEFT_LEFT, BLOCKS.LEFT_RIGHT } },
    { name = "right", blocks = { BLOCKS.RIGHT_UP, BLOCKS.RIGHT_DOWN, BLOCKS.RIGHT_LEFT, BLOCKS.RIGHT_RIGHT } },
}
local DIRECTION_NAMES = { "up", "down", "left", "right" }

local function apply_stick_direction_disable(e, eff_api)
    local stick = STICK_DIRECTIONS[math.random(1, #STICK_DIRECTIONS)]
    local dir_idx = math.random(1, 4)
    local mask = stick.blocks[dir_idx]
    replace_layer(e, { block_stick_directions = mask })
    local dir_name = DIRECTION_NAMES[dir_idx]
    eff_api.set_display(e.name, string.format("Disabled Stick Direction (%s stick, %s)", stick.name, dir_name))
    log(string.format("StickDirectionDisable applied (%s stick, %s)", stick.name, dir_name))
end

local function clear_stick_direction_disable(e)
    clear_layer(e)
    log("StickDirectionDisable cleared")
end

local function weight_of(name)
    local w = math.floor(tonumber(cfg["w_" .. name]) or WEIGHT_DEFAULTS[name] or 10)
    if w < 0 then w = 0 end
    if w > 100 then w = 100 end
    return w
end

local function register_effects()
    effect_list = {}
    local defs = {
        { name = "JoystickReversal", display = "Reversed Controls", min_ms = 10000, max_ms = 20000,
          apply = apply_reversal, clear = clear_reversal },
        { name = "StickPercentLimit", display = "Limited Stick Range", min_ms = 10000, max_ms = 20000,
          apply = apply_stick_limit, clear = clear_stick_limit },
        { name = "SwapAB", display = "Swapped A/B", min_ms = 10000, max_ms = 20000,
          apply = apply_swap_ab, clear = clear_swap_ab },
        { name = "SwapXY", display = "Swapped X/Y", min_ms = 10000, max_ms = 20000,
          apply = apply_swap_xy, clear = clear_swap_xy },
        make_periodic_press("RandomPressStart", "Phantom Start Presses", BUTTONS.START, 2000, 15000, 10),
        make_periodic_press("RandomPressA", "Phantom A Presses", BUTTONS.A, 1000, 5000, 10),
        make_periodic_press("RandomPressB", "Phantom B Presses", BUTTONS.B, 1000, 2000, 10),
        make_periodic_press("PressY", "Phantom Y Presses", BUTTONS.Y, 1000, 1000, 10),
        make_periodic_press("PressX", "Phantom X Presses", BUTTONS.X, 10000, 20000, 10),
        { name = "StickDirectionDisable", display = "Disabled Stick Direction", min_ms = 60000, max_ms = 60000,
          apply = apply_stick_direction_disable, clear = clear_stick_direction_disable },
    }
    for _, d in ipairs(defs) do
        d.weight = weight_of(d.name)
        effects.register(d)
        effect_list[#effect_list + 1] = d
    end
    table.sort(effect_list, function(a, b) return a.name < b.name end)
end

local function chaos_interval_ms()
    local mn = math.max(1, math.floor(cfg.chaos_min_s + 0.5)) * 1000
    local mx = math.max(1, math.floor(cfg.chaos_max_s + 0.5)) * 1000
    if mx < mn then mx = mn end
    return mn + math.random(0, mx - mn)
end

local function trigger_effect(name)
    if not effects.trigger(name) then
        state.status = "Unknown effect: " .. tostring(name)
        return false
    end
    local e = effects.get(name)
    state.status = "Triggered " .. (e.current_display or e.display)
    log("Input Chaos: triggered " .. name)
    return true
end

local function trigger_random(source)
    local name = effects.pick_weighted()
    if not name then
        state.status = "No effect has a positive weight."
        log("Input Chaos: weighted pool is empty (all effects at weight 0)")
        return nil
    end
    trigger_effect(name)
    state.status = string.format("Triggered %s (%s)", effects.get(name).current_display or name, source or "random")
    return name
end

function mod.init()
    load_cfg()
    math.randomseed((os.time() % 1000000) + (modloader.time_ms() % 100000))
    state.status = "Ready."
    state.chaos_next_at = nil
    register_effects()
    log(string.format("Input Chaos loaded: %d effects, chaos %s, intervals %d-%ds",
        #effect_list, cfg.chaos_enabled and "on" or "off",
        math.floor(cfg.chaos_min_s + 0.5), math.floor(cfg.chaos_max_s + 0.5)))
end

function mod.on_frame(dt)
    local now = modloader.time_ms()
    effects.tick(now)
    for _, e in ipairs(effect_list) do
        if e.tick and effects.is_active(e.name) then e.tick(e, effects, now) end
    end
    if cfg.chaos_enabled then
        if not state.chaos_next_at then state.chaos_next_at = now + chaos_interval_ms() end
        if now >= state.chaos_next_at then
            local name = trigger_random("chaos")
            local next_ms = chaos_interval_ms()
            if name then
                log(string.format("Chaos event: triggering '%s' (next interval=%dms)", name, next_ms))
                state.status = "Chaos event: " .. (effects.get(name).current_display or name)
            end
            state.chaos_next_at = now + next_ms
        end
    else
        state.chaos_next_at = nil
    end
end

function mod.on_hud(hud, w, h)
    if not cfg.show_hud then return end
    local active = effects.active()
    if #active == 0 then return end
    local scale = cfg.hud_scale or 2
    local lines = { "Active Effects:" }
    for _, display in ipairs(active) do lines[#lines + 1] = display end
    local maxw = 0
    for _, line in ipairs(lines) do
        local tw = hud.text_width(line, scale)
        if tw > maxw then maxw = tw end
    end
    local line_h = 12 * scale + 4
    local total_h = #lines * line_h - 4
    local x = w - cfg.hud_margin_right - maxw
    local y = h - cfg.hud_margin_bottom - total_h
    if x < 0 then x = 0 end
    if y < 0 then y = 0 end
    for i, line in ipairs(lines) do
        hud.text(x, y + (i - 1) * line_h, line, (i == 1) and 0xFFFFC83C or 0xFFFFFFFF, scale, true)
    end
end

function mod.page_render(ui)
    ui.section("Input Chaos (input effects + chaos mode + active effects HUD)")
    ui.hint("Port of mad2inputeffectsmod, mad2chaosmod and mad2effectshud. Uses the generic input override layers; Input Display still reads raw input.", 34)
    ui.row(18, 1)
    ui.label("Active effects: " .. tostring(#effects.active()))
    ui.row(18, 1)
    ui.label_colored("Status", 0xFFFFD75A)
    ui.label_wrap(state.status, 34, 0xFFFFFFFF)

    ui.space(4)
    ui.section("Chaos Mode")
    ui.hint("Randomly triggers a weighted effect on a timer. Off by default; settings persist in mods/data/input_chaos.cfg.", 34)
    local en = ui.checkbox_row("Chaos mode enabled", cfg.chaos_enabled)
    if en ~= cfg.chaos_enabled then
        cfg.chaos_enabled = en
        if not en then state.chaos_next_at = nil end
        save_cfg()
    end
    local mn = math.floor(cfg.chaos_min_s + 0.5)
    local mx = math.floor(cfg.chaos_max_s + 0.5)
    local v = ui.prop_int_row("Min interval (s)", mn, 1, 300, 1)
    if v ~= mn then
        cfg.chaos_min_s = v
        if cfg.chaos_max_s < v then cfg.chaos_max_s = v end
        save_cfg()
    end
    v = ui.prop_int_row("Max interval (s)", mx, 1, 300, 1)
    if v ~= mx then
        cfg.chaos_max_s = v
        if cfg.chaos_min_s > v then cfg.chaos_min_s = v end
        save_cfg()
    end
    if cfg.chaos_enabled and state.chaos_next_at then
        local left = math.max(0.0, (state.chaos_next_at - modloader.time_ms()) / 1000.0)
        ui.row(18, 1)
        ui.label(string.format("Next chaos event in %.1f s", left))
    end
    if ui.button_row("Trigger a random effect now") then trigger_random("manual") end

    ui.space(4)
    ui.section("Active Effects HUD")
    local sh = ui.checkbox_row("Show HUD overlay", cfg.show_hud)
    if sh ~= cfg.show_hud then cfg.show_hud = sh; save_cfg() end
    local hs = math.floor(cfg.hud_scale + 0.5)
    v = ui.prop_int_row("HUD scale", hs, 1, 4, 1)
    if v ~= hs then cfg.hud_scale = v; save_cfg() end
    local mr = math.floor(cfg.hud_margin_right + 0.5)
    v = ui.prop_int_row("Margin right", mr, 0, 2000, 1)
    if v ~= mr then cfg.hud_margin_right = v; save_cfg() end
    local mb = math.floor(cfg.hud_margin_bottom + 0.5)
    v = ui.prop_int_row("Margin bottom", mb, 0, 2000, 1)
    if v ~= mb then cfg.hud_margin_bottom = v; save_cfg() end

    ui.space(4)
    ui.section("Input Effects (manual trigger)")
    ui.hint("Trigger/clear individual effects; weights control the chaos pool (0 = excluded). Re-triggering replaces the active layer.", 34)
    for _, e in ipairs(effects.list()) do
        local active = effects.is_active(e.name)
        ui.row(18, 1)
        ui.label(e.display .. (active and "  [ACTIVE]" or ""))
        ui.row(24, 2)
        if ui.button("Trigger") then trigger_effect(e.name) end
        if ui.button("Clear") then
            if effects.clear(e.name) then
                state.status = "Cleared " .. e.display
                log("Input Chaos: cleared " .. e.name)
            end
        end
        local curw = weight_of(e.name)
        local nw = ui.prop_int_row("Weight", curw, 0, 100, 1)
        if nw ~= curw then
            cfg["w_" .. e.name] = nw
            e.weight = nw
            save_cfg()
        end
        ui.space(4)
    end
end

mod.page = { title = "Input Chaos", render = mod.page_render }
return mod
