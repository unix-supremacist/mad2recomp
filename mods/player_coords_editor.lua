-- Player Coords editor (recomp Lua mod).
-- Replaces the old built-in "Player Coords" menu page. Uses the same
-- ActorInfoLib pointer chain as mad2playercoords:
--   ActorInfoLib.dll!base+0x1A030 -> +0x1C -> +0x20 -> +0x148 -> +0x8 -> +0x160 -> +0x54
-- and edits X/Y/Z floats at +0xD0/+0xD4/+0xD8.
-- (The HUD overlay is the separate player_coords_hud mod.)

local mod = { id = "player_coords_editor", name = "Player Coords Editor", version = "1.0" }

local CHAIN = { 0x1C, 0x20, 0x148, 0x8, 0x160, 0x54 }
local state = { obj = 0, has_pos = false, px = 0, py = 0, pz = 0, logged = 0 }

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
            if state.logged ~= obj then
                state.logged = obj
                log(string.format("player position struct = 0x%08X", obj + 0xD0))
            end
            return
        end
    end
    state.has_pos = false
end

function mod.page_render(ui)
    ui.section("Player position (live X/Y/Z)")
    ui.hint("Edits the live player position directly. The HUD readout is the separate 'Player Coords HUD' mod.", 34)
    if state.obj ~= 0 and state.has_pos then
        ui.row(18, 1)
        ui.label(string.format("Position struct: 0x%08X", state.obj + 0xD0))
        local v = ui.prop_float_row("X", state.px, -1000000.0, 1000000.0, 1.0, 0.5)
        if v ~= state.px then state.px = v; mem.write_float(state.obj + 0xD0, v); log(string.format("player coord X = %.3f", v)) end
        v = ui.prop_float_row("Y", state.py, -1000000.0, 1000000.0, 1.0, 0.5)
        if v ~= state.py then state.py = v; mem.write_float(state.obj + 0xD4, v); log(string.format("player coord Y = %.3f", v)) end
        v = ui.prop_float_row("Z", state.pz, -1000000.0, 1000000.0, 1.0, 0.5)
        if v ~= state.pz then state.pz = v; mem.write_float(state.obj + 0xD8, v); log(string.format("player coord Z = %.3f", v)) end
        ui.hint("Game physics may overwrite this unless the player is paused/idle. Best used to teleport while standing still.", 34)
    else
        ui.hint("Player position not resolved yet (game may still be loading, or on the title screen).", 34)
    end
end

mod.page = { title = "Player Coords", render = mod.page_render }
return mod
