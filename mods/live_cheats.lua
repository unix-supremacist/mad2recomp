-- Live cheat editor: both the new recomp cheat variables (global.bld ValueInfos)
-- and the original 18 in-memory live cheats from mad2debugmenu.

local mod = { id = "live_cheats", name = "Live Cheats", version = "1.0" }

local RECOMP_DESC = {
    ["Cheat_Debug_FixThePlane"] = "FixThePlane debug input (unlock stage/level select bits)",
    ["Cheat_Debug_VolcanoRave"] = "VolcanoRave debug input (tutorial/song skips, reset gate)",
    ["Cheat_Debug_Checkpoint"] = "Checkpoint select in the debug menu",
    ["Cheat_Debug_Upwarp"] = "PS2-style walk-off-edge upwarp (+150, keep momentum)",
    ["Cheat_Debug_MinigameFix"] = "Force Minigame Launch Mode off outside real minigames",
    ["Cheat_Golf_Hole10"] = "Golf Hole 10 (Minigolf course unlock)",
    ["Cheat_Golf_Hole11"] = "Golf Hole 11 (Minigolf course unlock)",
    ["Cheat_Golf_Hole12"] = "Golf Hole 12 / Ball Stop (Minigolf course unlock)",
    ["Cheat_MirrorMode"] = "Mirror Mode: mirrors 3D gameplay world and steering, leaves HUD readable",
}

local LIVE = {
    { "Infinite Sprint", -0x08 }, { "Super Mangos", -0x60 }, { "Head of the Game", -0x34 },
    { "Penguin Projectile", 0x24 }, { "Unlock Levels", 0x50 }, { "Buddy Pointer", 0xA8 },
    { "Debug Mode", 0xD4 }, { "Fast Mango", 0x100 }, { "Giant Frogs", 0x12C },
    { "Super Butt Bounce", 0x158 }, { "Pepper at Will", 0x184 }, { "Swim Backwards", 0x1B0 },
    { "Invulnerable Alex", 0x1DC }, { "Invulnerable Gloria", 0x208 }, { "Invulnerable Marty", 0x234 },
    { "Invis New York", 0x260 }, { "Golf Bonus Hole", 0xEEC }, { "Stop Ball", 0xFC8 },
}

local state = { logged = 0 }

local function live_cheat_struct()
    local base = modloader.module_base("AlchemyCommonLib.dll")
    if not base then return 0 end
    local a = mem.read_u32(base + 0x535DC)
    if not a then return 0 end
    local offs = { 0x38, 0x1C, 0x14, 0x240, 0xA0, 0x164 }
    for _, off in ipairs(offs) do
        if a < 0x10000 then return 0 end
        a = mem.read_u32(a + off)
        if not a then return 0 end
    end
    if a < 0x10000 then return 0 end
    return a
end

function mod.page_render(ui)
    ui.section("Recomp cheats (global.bld variables from patches/new-cheats)")
    ui.hint("0 = Locked, 1 = Off, 2 = On. Saved per profile in save_gameN.cheats.", 34)
    for _, name in ipairs(cheatvars.names()) do
        local val = cheatvars.get(name)
        if val ~= nil then
            local newv = ui.prop_int_row(name, val, 0, 2, 1)
            if newv ~= val then
                local n = cheatvars.set(name, newv)
                log(string.format("%s = %d (%d object(s))", name, newv, n))
            end
        else
            ui.row(24, 2)
            ui.label(name)
            ui.label_colored("not found yet", 0xFFB47878)
        end
        ui.hint(RECOMP_DESC[name] or "", 22)
    end

    ui.space(6)
    ui.section("Live cheats (in-memory table from mad2debugmenu)")
    local addr = live_cheat_struct()
    if addr ~= 0 and state.logged ~= addr then
        state.logged = addr
        log(string.format("live cheat struct = 0x%08X", addr))
    end
    if addr == 0 then
        ui.hint("Cheat struct not resolved yet (game may still be loading, or this build differs).", 34)
        return
    end
    ui.row(18, 1)
    ui.label(string.format("Cheat struct: 0x%08X", addr))
    ui.hint("0 = Lock, 1 = Unlock, 2 = Enable", 22)
    for _, c in ipairs(LIVE) do
        local name, off = c[1], c[2]
        local fld = addr + off
        local val = mem.read_u32(fld)
        if val ~= nil and val <= 2 then
            local newv = ui.prop_int_row(name, val, 0, 2, 1)
            if newv ~= val then
                mem.write_u32(fld, newv)
                log(string.format("live cheat '%s' = %d (offset %+d)", name, newv, off))
            end
        else
            ui.row(24, 2)
            ui.label(name)
            ui.label_colored("unavailable", 0xFFB47878)
        end
    end
end

mod.page = { title = "Live Cheats", render = mod.page_render }
return mod
