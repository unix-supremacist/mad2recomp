-- IGT / RTA / Playtime timer overlay (recomp Lua mod).
-- Port of mad2igttimer: IGT only accrues while TfbHavokLibrary.dll+0x342140
-- is non-zero (game active, not loading/paused); RTA and Playtime always
-- accrue. Persists to mods/data/igttimer_*.txt every 15 s (+15 s buffer) and
-- resets IGT+RTA (not Playtime) on the configured keyboard key (default F9)
-- or controller combo (default START+BACK).

local mod = { id = "igt_timer", name = "IGT Timer", version = "1.0" }

local DEFAULTS = {
    x = 20, y = 20, scale = 2, reset_vk = 0x78, reset_combo = 0x0030,
    show_igt = true, show_rta = true, show_playtime = true,
}
local settings = require("settings")
local cfg = settings.load("igt_timer.cfg", DEFAULTS)

local FILE_IGT = modloader.data_path("igttimer_igt.txt")
local FILE_RTA = modloader.data_path("igttimer_rta.txt")
local FILE_PLAYTIME = modloader.data_path("igttimer_playtime.txt")

local timer = { igt = 0.0, rta = 0.0, playtime = 0.0, last_ms = nil, last_save_ms = 0, was_key = false, was_combo = false }

local function load_num(path)
    local f = io.open(path, "r")
    if not f then return 0.0 end
    local s = f:read("*a")
    f:close()
    return tonumber(s) or 0.0
end

local function save_num(path, value)
    local f = io.open(path, "w")
    if not f then return end
    f:write(string.format("%f", value))
    f:close()
end

local function reset_now()
    timer.igt = 0.0
    timer.rta = 0.0
    save_num(FILE_IGT, 0.0)
    save_num(FILE_RTA, 0.0)
    log(string.format("Timer reset (IGT & RTA); Playtime unaffected (%.3f)", timer.playtime))
end

function mod.init()
    timer.igt = load_num(FILE_IGT)
    timer.rta = load_num(FILE_RTA)
    timer.playtime = load_num(FILE_PLAYTIME)
    log(string.format("Loaded timer state: IGT=%.3f RTA=%.3f Playtime=%.3f", timer.igt, timer.rta, timer.playtime))
end

function mod.on_frame()
    local now = modloader.time_ms()
    if not timer.last_ms then
        timer.last_ms = now
        timer.last_save_ms = now
        return
    end
    local dt = (now - timer.last_ms) / 1000.0
    timer.last_ms = now

    local active = false
    local base = modloader.module_base("TfbHavokLibrary.dll")
    if base then
        local flag = mem.read_u8(base + 0x342140)
        active = flag ~= nil and flag ~= 0
    end
    if active then timer.igt = timer.igt + dt end
    timer.rta = timer.rta + dt
    timer.playtime = timer.playtime + dt

    if now - timer.last_save_ms > 15000 then
        save_num(FILE_IGT, timer.igt + 15.0)
        save_num(FILE_RTA, timer.rta + 15.0)
        save_num(FILE_PLAYTIME, timer.playtime + 15.0)
        timer.last_save_ms = now
    end

    local key_down = cfg.reset_vk > 0 and input.key_down(cfg.reset_vk) or false
    local combo_down = false
    if cfg.reset_combo ~= 0 then
        local gp = input.gamepad(0)
        if gp and gp.buttons then
            combo_down = (gp.buttons & cfg.reset_combo) == cfg.reset_combo
        end
    end
    if (key_down and not timer.was_key) or (combo_down and not timer.was_combo) then reset_now() end
    timer.was_key = key_down
    timer.was_combo = combo_down
end

local function fmt(label, seconds)
    local h = math.floor(seconds / 3600.0)
    local m = math.floor((seconds % 3600.0) / 60.0)
    local s = math.floor(seconds) % 60
    local ms = math.floor(seconds * 1000.0) % 1000
    return string.format("%s: %02d:%02d:%02d.%03d", label, h, m, s, ms)
end

function mod.on_hud(hud, w, h)
    local lines = {}
    if cfg.show_igt then lines[#lines + 1] = fmt("IGT", timer.igt) end
    if cfg.show_rta then lines[#lines + 1] = fmt("RTA", timer.rta) end
    if cfg.show_playtime then lines[#lines + 1] = fmt("Playtime", timer.playtime) end
    local spacing = 12 * cfg.scale + 6
    for i, line in ipairs(lines) do
        hud.text(cfg.x, cfg.y + (i - 1) * spacing, line, 0xFFFFFFFF, cfg.scale, true)
    end
end

function mod.page_render(ui)
    ui.section("IGT Timer (IGT / RTA / Playtime)")
    ui.hint("IGT counts only while TfbHavokLibrary's game-active flag is set; RTA and Playtime always count. Values are saved to mods/data/ every 15 s.", 48)
    cfg.show_igt = ui.checkbox_row("Show IGT", cfg.show_igt)
    cfg.show_rta = ui.checkbox_row("Show RTA", cfg.show_rta)
    cfg.show_playtime = ui.checkbox_row("Show Playtime", cfg.show_playtime)
    local v = ui.prop_int_row("Overlay X", cfg.x, 0, 2000, 1); if v ~= cfg.x then cfg.x = v end
    v = ui.prop_int_row("Overlay Y", cfg.y, 0, 2000, 1); if v ~= cfg.y then cfg.y = v end
    v = ui.prop_int_row("Font scale", cfg.scale, 1, 5, 1); if v ~= cfg.scale then cfg.scale = v end
    v = ui.prop_int_row("Reset key (VK code)", cfg.reset_vk, 0, 255, 1); if v ~= cfg.reset_vk then cfg.reset_vk = v end
    ui.hint("Default F9 = VK 0x78 (120); 0 disables the keyboard reset key.", 22)
    v = ui.prop_int_row("Reset gamepad combo", cfg.reset_combo, 0, 65535, 1); if v ~= cfg.reset_combo then cfg.reset_combo = v end
    ui.hint("Bitmask; default START+BACK = 0x0030 (48); 0 disables the controller combo.", 22)
    if ui.button_row("Reset IGT + RTA now") then reset_now() end
    ui.space(6)
    ui.row(18, 1); ui.label("IGT:      " .. fmt("", timer.igt):sub(3))
    ui.row(18, 1); ui.label("RTA:      " .. fmt("", timer.rta):sub(3))
    ui.row(18, 1); ui.label("Playtime: " .. fmt("", timer.playtime):sub(3))
    if ui.button_row("Reset timer settings") then
        for k, val in pairs(DEFAULTS) do cfg[k] = val end
    end
    settings.keep(cfg)
end

mod.page = { title = "IGT Timer", render = mod.page_render }
return mod
