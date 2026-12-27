-- Controller input display HUD (recomp Lua mod).
-- Port of mad2inputdisplay: draws Xbox-layout button icons (assets in
-- mods/assets/input_display/), a dpad direction dot, two stick-position
-- indicators and optional L3/R3 click badges, driven by the runtime's live
-- XInput/virtual-pad state.

local mod = { id = "input_display", name = "Input Display", version = "1.0" }

local DEFAULTS = {
    user_index = 0, margin_x = 20, margin_y = 20,
    dpad_off_x = 2.0, dpad_off_y = 2.0, debug_crosshair = false,
    show_dpad = true, show_start = true, show_a = true, show_b = true,
    show_x = true, show_y = true, show_lb = true,
    show_rb = false, show_lt = false, show_rt = false, show_back = false,
    show_ls_click = false, show_rs_click = false,
}
local settings = require("settings")
local cfg = settings.load("input_display.cfg", DEFAULTS)

local ASSETS = {
    dpad = "assets/input_display/xbox_dpad.bmp",
    start = "assets/input_display/xbox_button_start.bmp",
    a = "assets/input_display/xbox_button_color_a.bmp",
    b = "assets/input_display/xbox_button_color_b.bmp",
    x = "assets/input_display/xbox_button_color_x.bmp",
    y = "assets/input_display/xbox_button_color_y.bmp",
    lb = "assets/input_display/xbox_lb.bmp",
    rb = "assets/input_display/xbox_rb.bmp",
    lt = "assets/input_display/xbox_lt.bmp",
    rt = "assets/input_display/xbox_rt.bmp",
    back = "assets/input_display/xbox_button_back.bmp",
    ls = "assets/input_display/xbox_ls.bmp",
    rs = "assets/input_display/xbox_rs.bmp",
}
local tex = {}

local ACTIVE = 0xFFFFFFFF
local INACTIVE = 0x64646464

local PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT = 0x0001, 0x0002, 0x0004, 0x0008
local PAD_START, PAD_BACK = 0x0010, 0x0020
local PAD_LTHUMB, PAD_RTHUMB = 0x0040, 0x0080
local PAD_LB, PAD_RB = 0x0100, 0x0200
local PAD_A, PAD_B, PAD_X, PAD_Y = 0x1000, 0x2000, 0x4000, 0x8000
local TRIGGER_THRESHOLD = 30

function mod.init()
    for key, path in pairs(ASSETS) do
        local h = gfx.load(path)
        tex[key] = h
        if not h then log("failed to load asset " .. path) end
    end
    log(string.format("loaded %d icon textures", (function() local n = 0; for _, v in pairs(tex) do if v then n = n + 1 end end; return n end)()))
end

local function draw_stick(hud, cx, cy, size, sx, sy)
    local half = size / 2.0
    hud.outline(cx - half, cy - half, size, size, 0xFFFFFFFF)
    local nx = sx / 32768.0
    local ny = sy / 32768.0
    local radius = half - 4.0
    local dx = cx + nx * radius
    local dy = cy - ny * radius
    hud.rect(dx - 3, dy - 3, 6, 6, 0xFF00FF00)
end

function mod.on_hud(hud, viewport_w, viewport_h)
    local gp = input.gamepad(cfg.user_index)
    if not gp then return end
    local buttons = gp.buttons or 0
    local function down(bit) return (buttons & bit) ~= 0 end

    local function img(key, x, y, w, h, on)
        local t = tex[key]
        if not t then return end
        hud.image(t, x, y, w, h, on and ACTIVE or INACTIVE)
    end

    local hud_w = 300.0
    local hud_h = 170.0
    local hud_x = cfg.margin_x
    local hud_y = viewport_h - hud_h - cfg.margin_y
    local _ = hud_w

    local any_dpad = down(PAD_UP) or down(PAD_DOWN) or down(PAD_LEFT) or down(PAD_RIGHT)
    if cfg.show_dpad then img("dpad", hud_x + 70, hud_y + 20, 36, 36, any_dpad) end
    if cfg.show_start then img("start", hud_x + 130, hud_y + 26, 24, 24, down(PAD_START)) end
    if cfg.show_x then img("x", hud_x + 175, hud_y + 26, 24, 24, down(PAD_X)) end
    if cfg.show_y then img("y", hud_x + 200, hud_y + 2, 24, 24, down(PAD_Y)) end
    if cfg.show_a then img("a", hud_x + 200, hud_y + 50, 24, 24, down(PAD_A)) end
    if cfg.show_b then img("b", hud_x + 225, hud_y + 26, 24, 24, down(PAD_B)) end
    if cfg.show_lb then img("lb", hud_x + 20, hud_y + 26, 36, 24, down(PAD_LB)) end
    if cfg.show_rb then img("rb", hud_x + 255, hud_y + 26, 36, 24, down(PAD_RB)) end
    if cfg.show_lt then img("lt", hud_x + 20, hud_y - 30, 36, 24, (gp.left_trigger or 0) > TRIGGER_THRESHOLD) end
    if cfg.show_back then img("back", hud_x + 130, hud_y - 30, 24, 24, down(PAD_BACK)) end
    if cfg.show_rt then img("rt", hud_x + 255, hud_y - 30, 36, 24, (gp.right_trigger or 0) > TRIGGER_THRESHOLD) end

    local dpad_cx, dpad_cy = hud_x + 88.0, hud_y + 38.0
    if cfg.show_dpad and cfg.debug_crosshair then
        hud.rect(dpad_cx - 1, dpad_cy - 8, 2, 16, 0xFFFF0000)
        hud.rect(dpad_cx - 8, dpad_cy - 1, 16, 2, 0xFFFF0000)
    end
    if cfg.show_dpad and any_dpad then
        local dot_x = dpad_cx + cfg.dpad_off_x
        local dot_y = dpad_cy + cfg.dpad_off_y
        if down(PAD_UP) then dot_y = dot_y - 10 end
        if down(PAD_DOWN) then dot_y = dot_y + 10 end
        if down(PAD_LEFT) then dot_x = dot_x - 10 end
        if down(PAD_RIGHT) then dot_x = dot_x + 10 end
        hud.rect(dot_x - 3, dot_y - 3, 6, 6, 0xFF00FF00)
    end

    draw_stick(hud, hud_x + 55, hud_y + 130, 50, gp.thumb_lx or 0, gp.thumb_ly or 0)
    draw_stick(hud, hud_x + 185, hud_y + 130, 50, gp.thumb_rx or 0, gp.thumb_ry or 0)
    if cfg.show_ls_click then
        hud.rect(hud_x + 55 + 25 - 4, hud_y + 130 - 25 - 4, 8, 8, down(PAD_LTHUMB) and 0xFF00FF00 or INACTIVE)
    end
    if cfg.show_rs_click then
        hud.rect(hud_x + 185 + 25 - 4, hud_y + 130 - 25 - 4, 8, 8, down(PAD_RTHUMB) and 0xFF00FF00 or INACTIVE)
    end
end

function mod.page_render(ui)
    ui.section("Input Display (Xbox layout HUD)")
    ui.hint("Draws the controller state at the bottom-left using assets in mods/assets/input_display/. Includes physical pads, virtual pad, keyboard-as-pad and test scripts.", 48)
    local v = ui.prop_int_row("Controller index", cfg.user_index, 0, 3, 1); if v ~= cfg.user_index then cfg.user_index = v end
    v = ui.prop_int_row("Margin X", cfg.margin_x, 0, 2000, 1); if v ~= cfg.margin_x then cfg.margin_x = v end
    v = ui.prop_int_row("Margin Y", cfg.margin_y, 0, 2000, 1); if v ~= cfg.margin_y then cfg.margin_y = v end
    local f = ui.prop_float_row("Dpad dot offset X", cfg.dpad_off_x, -20.0, 20.0, 0.1, 0.5); if f ~= cfg.dpad_off_x then cfg.dpad_off_x = f end
    f = ui.prop_float_row("Dpad dot offset Y", cfg.dpad_off_y, -20.0, 20.0, 0.1, 0.5); if f ~= cfg.dpad_off_y then cfg.dpad_off_y = f end
    cfg.debug_crosshair = ui.checkbox_row("Debug dpad crosshair", cfg.debug_crosshair)

    ui.space(6)
    ui.section("Icons (default set)")
    cfg.show_dpad = ui.checkbox_row("Show dpad", cfg.show_dpad)
    cfg.show_start = ui.checkbox_row("Show Start", cfg.show_start)
    cfg.show_a = ui.checkbox_row("Show A", cfg.show_a)
    cfg.show_b = ui.checkbox_row("Show B", cfg.show_b)
    cfg.show_x = ui.checkbox_row("Show X", cfg.show_x)
    cfg.show_y = ui.checkbox_row("Show Y", cfg.show_y)
    cfg.show_lb = ui.checkbox_row("Show LB", cfg.show_lb)

    ui.space(6)
    ui.section("Icons (expanded set, default off)")
    cfg.show_rb = ui.checkbox_row("Show RB", cfg.show_rb)
    cfg.show_lt = ui.checkbox_row("Show LT", cfg.show_lt)
    cfg.show_rt = ui.checkbox_row("Show RT", cfg.show_rt)
    cfg.show_back = ui.checkbox_row("Show Back", cfg.show_back)
    cfg.show_ls_click = ui.checkbox_row("Show L3 click badge", cfg.show_ls_click)
    cfg.show_rs_click = ui.checkbox_row("Show R3 click badge", cfg.show_rs_click)

    if ui.button_row("Reset Input Display defaults") then
        for k, val in pairs(DEFAULTS) do cfg[k] = val end
    end
    settings.keep(cfg)
end

mod.page = { title = "Input Display", render = mod.page_render }
return mod
