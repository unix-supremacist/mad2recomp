-- Speedometer: how fast you are, and your top speed. After setlore's mod of the same name.
local mod = { id = "speedometer", name = "Speedometer", version = "1.1" }
local settings = require("settings")

local CORNERS = { "top left", "top right", "bottom left", "bottom right" }
local UNITS = { { "m/s", 1 }, { "km/h", 3.6 }, { "ft/s", 1 / 0.3048 }, { "mph", 2.236936 } } -- (a position is in meters)
local cfg = settings.load("speedometer.cfg",
    { corner = 4, size = 0, unit = 1, decimals = 1, speed = true, top = true, height = false }) -- size 0: by the height of the picture

local CHAIN = { 0x1C, 0x20, 0x148, 0x8, 0x160, 0x54 } -- from ActorInfoLib to the body of the one you play
local WINDOW = 200 -- ms: the speed is the way of this last stretch
local FASTEST = 200 -- m/s; more is a warp

local way = {} -- the last places: { time, x, y, z, way so far }
local body, shown, rise, best

local function player()
    local base = modloader.module_base("ActorInfoLib.dll")
    local a = base and mem.read_u32(base + 0x1A030)
    for _, off in ipairs(CHAIN) do
        if not a or a < 0x10000 then return nil end
        a = mem.read_u32(a + off)
    end
    return a and a >= 0x10000 and a or nil
end

function mod.on_frame()
    local now, b = modloader.time_ms(), player()
    local x, y, z = b and mem.read_float(b + 0xD0), b and mem.read_float(b + 0xD4), b and mem.read_float(b + 0xD8)
    if not (x and y and z) then body, way, shown, rise = nil, {}, nil, nil return end
    if b ~= body then body, way = b, {} end
    local last = way[#way]
    if last and x == last[2] and y == last[3] and z == last[4] then
        -- the game moves in steps, 30 or 60 a second, and more pictures than steps may be shown: only a longer rest is standing still
        if now - last[1] > 80 then way = { { now, x, y, z, 0 } } shown, rise = 0, 0 end
        return
    end
    local d = last and math.sqrt((x - last[2]) ^ 2 + (z - last[4]) ^ 2) or 0
    if last and (now - last[1] > 250 or d + math.abs(y - last[3]) > FASTEST * math.max(now - last[1], 16) / 1000) then way, last, d = {}, nil, 0 end
    way[#way + 1] = { now, x, y, z, (last and last[5] or 0) + d }
    while #way > 2 and now - way[2][1] >= WINDOW do table.remove(way, 1) end
    local first = way[1]
    if now - first[1] < WINDOW / 2 then shown = shown or 0 return end
    shown = (way[#way][5] - first[5]) * 1000 / (now - first[1])
    rise = (y - first[3]) * 1000 / (now - first[1])
    best = math.max(best or 0, shown)
end

function mod.on_hud(hud, w, h)
    if not shown then return end
    local unit, lines = UNITS[cfg.unit] or UNITS[1], {}
    local function add(name, v, color)
        if v then lines[#lines + 1] = { string.format("%s %." .. cfg.decimals .. "f %s", name, v * unit[2], unit[1]), color } end
    end
    if cfg.speed then add("Speed", shown, 0xFFFFFFFF) end
    if cfg.height then add("Up", rise, 0xFFA0E0FF) end
    if cfg.top then add("Top", best, 0xFFFFD040) end
    local scale = cfg.size > 0 and cfg.size or math.max(1, math.floor(h / 450 + 0.5))
    local gap, step = 6 * scale, 14 * scale
    for i, l in ipairs(lines) do
        local x = cfg.corner % 2 == 1 and gap or w - gap - hud.text_width(l[1], scale)
        local y = cfg.corner <= 2 and gap + (i - 1) * step or h - gap - (#lines - i + 1) * step
        hud.text(x, y, l[1], l[2], scale, true)
    end
end

local function render(ui)
    ui.section("Speedometer")
    if best then ui.label_colored(string.format("Top speed: %.2f m/s", best), 0xFFFFD040) end
    if ui.button_row("Reset top speed") then best = nil end
    cfg.corner = ui.prop_int_row("Corner (1-4)", cfg.corner, 1, 4, 1)
    cfg.unit = ui.prop_int_row("Unit (1-4)", cfg.unit, 1, #UNITS, 1)
    ui.hint("Now: " .. (CORNERS[cfg.corner] or CORNERS[1]) .. ", " .. (UNITS[cfg.unit] or UNITS[1])[1], 18)
    cfg.decimals = ui.prop_int_row("Decimals", cfg.decimals, 0, 3, 1)
    cfg.size = ui.prop_int_row("Text size (0 = automatic)", cfg.size, 0, 6, 1)
    cfg.speed = ui.checkbox_row("Show the speed over the ground", cfg.speed)
    cfg.height = ui.checkbox_row("Show how fast you rise or fall", cfg.height)
    cfg.top = ui.checkbox_row("Show the top speed", cfg.top)
    settings.keep(cfg)
end

mod.page = { title = "Speedometer", render = render }
return mod
