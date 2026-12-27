-- Player coordinates HUD overlay (recomp Lua mod).
-- Port of mad2playercoords: shows live X/Y/Z text at a configurable position,
-- using the same ActorInfoLib pointer chain as the editor mod:
--   ActorInfoLib.dll!base+0x1A030 -> +0x1C -> +0x20 -> +0x148 -> +0x8 -> +0x160 -> +0x54
-- and floats at +0xD0/+0xD4/+0xD8.

local mod = { id = "player_coords_hud", name = "Player Coords HUD", version = "1.0" }

local DEFAULTS = { show_hud = true, x = 20, y = 140, scale = 2, show_x = true, show_y = true, show_z = true }
local settings = require("settings")
local cfg = settings.load("player_coords_hud.cfg", DEFAULTS)

local CHAIN = { 0x1C, 0x20, 0x148, 0x8, 0x160, 0x54 }
local state = { obj = 0, has_pos = false, px = 0, py = 0, pz = 0 }

local function resolve()
    local base = modloader.module_base("ActorInfoLib.dll")
    if not base then return 0 end
    local a = mem.read_u32(base + 0x1A030)
    if not a then return 0 end
    for _, off in ipairs(CHAIN) do
        if a < 0x10000 then return 0 end
        a = mem.read_u32(a + off)
        if not a then return 0 end
    end
    if a < 0x1000 then return 0 end
    return a
end

function mod.on_frame(dt)
    local obj = resolve()
    state.obj = obj
    if obj ~= 0 then
        local x = mem.read_float(obj + 0xD0)
        local y = mem.read_float(obj + 0xD4)
        local z = mem.read_float(obj + 0xD8)
        if x and y and z then
            state.px, state.py, state.pz = x, y, z
            state.has_pos = true
            return
        end
    end
    state.has_pos = false
end

function mod.on_hud(hud, w, h)
    if not cfg.show_hud then return end
    local lines = {}
    if cfg.show_x then lines[#lines + 1] = state.has_pos and string.format("X: %.3f", state.px) or "X: --" end
    if cfg.show_y then lines[#lines + 1] = state.has_pos and string.format("Y: %.3f", state.py) or "Y: --" end
    if cfg.show_z then lines[#lines + 1] = state.has_pos and string.format("Z: %.3f", state.pz) or "Z: --" end
    local spacing = 12 * cfg.scale + 6
    for i, line in ipairs(lines) do
        hud.text(cfg.x, cfg.y + (i - 1) * spacing, line, 0xFFFFFFFF, cfg.scale, true)
    end
end

function mod.page_render(ui)
    ui.section("Player Coords HUD (mad2playercoords style)")
    ui.hint("Draws the live player position at the top-left by default. Editing coordinates is in the separate 'Player Coords' mod.", 34)
    cfg.show_hud = ui.checkbox_row("Show HUD overlay", cfg.show_hud)
    if cfg.show_hud then
        local v = ui.prop_int_row("Overlay X", cfg.x, 0, 2000, 1); if v ~= cfg.x then cfg.x = v end
        v = ui.prop_int_row("Overlay Y", cfg.y, 0, 2000, 1); if v ~= cfg.y then cfg.y = v end
        v = ui.prop_int_row("Font scale", cfg.scale, 1, 5, 1); if v ~= cfg.scale then cfg.scale = v end
        cfg.show_x = ui.checkbox_row("Show X coordinate", cfg.show_x)
        cfg.show_y = ui.checkbox_row("Show Y coordinate", cfg.show_y)
        cfg.show_z = ui.checkbox_row("Show Z coordinate", cfg.show_z)
    end
    ui.space(6)
    ui.row(18, 1)
    ui.label(state.has_pos and string.format("Live position: %.3f, %.3f, %.3f", state.px, state.py, state.pz) or "Live position: not resolved yet")
    if ui.button_row("Reset HUD defaults") then
        for k, val in pairs(DEFAULTS) do cfg[k] = val end
        log("player coords HUD defaults restored")
    end
    settings.keep(cfg)
end

mod.page = { title = "Player Coords HUD", render = mod.page_render }
return mod
