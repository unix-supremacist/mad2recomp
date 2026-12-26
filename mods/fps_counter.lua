-- FPS counter: frames shown per second, and if wanted the slowest frame, renewed every second.
local mod = { id = "fps_counter", name = "FPS Counter", version = "1.0" }

local CORNERS = { "top left", "top right", "bottom left", "bottom right" }
local cfg = { corner = 2, size = 0, slowest = false } -- size 0: by the height of the picture
local FILE = modloader.data_path("fps_counter.cfg")
local PERIOD = 1000 -- ms

local start, frames, last, worst
local text, slow = nil, nil

local function save()
    local f = io.open(FILE, "w")
    if not f then return end
    f:write(string.format("%d %d %d\n", cfg.corner, cfg.size, cfg.slowest and 1 or 0))
    f:close()
end

function mod.init()
    local f = io.open(FILE, "r")
    if not f then return end
    local c, s, w = f:read("n", "n", "n")
    f:close()
    if c and CORNERS[c] then cfg.corner = math.tointeger(c) or 2 end
    if s and s >= 0 and s <= 6 then cfg.size = math.tointeger(s) or 0 end
    cfg.slowest = w == 1
end

function mod.on_frame()
    local now = modloader.time_ms()
    if not start then
        start, frames, last, worst = now, 0, now, 0
        return
    end
    frames, worst, last = frames + 1, math.max(worst, now - last), now
    if now - start >= PERIOD then
        text = string.format("%.0f FPS", frames * 1000 / (now - start))
        slow = string.format("%d ms", worst)
        start, frames, worst = now, 0, 0
    end
end

function mod.on_hud(hud, w, h)
    if not text then return end
    local scale = cfg.size > 0 and cfg.size or math.max(1, math.floor(h / 450 + 0.5))
    local lines = cfg.slowest and { text, slow } or { text }
    local gap, step = 6 * scale, 14 * scale
    for i, s in ipairs(lines) do
        local x = cfg.corner % 2 == 1 and gap or w - gap - hud.text_width(s, scale)
        local y = cfg.corner <= 2 and gap + (i - 1) * step or h - gap - (#lines - i + 1) * step
        hud.text(x, y, s, 0xFFFFFFFF, scale, true)
    end
end

local function render(ui)
    ui.section("FPS Counter")
    ui.hint("Frames per second, renewed every second. Switch it on and off on the Mods page.", 34)
    local corner = ui.prop_int_row("Corner (1-4)", cfg.corner, 1, 4, 1)
    ui.hint("Now: " .. CORNERS[cfg.corner], 18)
    local size = ui.prop_int_row("Text size (0 = automatic)", cfg.size, 0, 6, 1)
    local slowest = ui.checkbox_row("Show the slowest frame too", cfg.slowest)
    if corner ~= cfg.corner or size ~= cfg.size or slowest ~= cfg.slowest then
        cfg.corner, cfg.size, cfg.slowest = corner, size, slowest
        save()
    end
end

mod.page = { title = "FPS Counter", render = render }
return mod
