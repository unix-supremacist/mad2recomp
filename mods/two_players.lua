-- More Players: up to four on one screen, in every level where one of the four friends or a penguin walks. The others are the same kind of animal
-- with another body: Alex plays with other lions, Gloria with other hippos, Melman with another giraffe (repeated with a tint when exhausted),
-- Private with Skipper, Kowalski and Rico. Zebras stay alike (Marty's documented exception).
-- The work is native (source/runtime/native_twoplayers.h, characters.players).
local mod = { id = "two_players", name = "More Players", version = "1.0" }

local FILE = modloader.data_path("two_players.cfg")
local F8 = 0x77
local PADS = { [0] = "by itself", "keyboard = player 1, controllers = the others", "controllers only" }
local cfg = { players = 2, pads = 0, leash = 25 }
local held, last, shown_at = false, "", -1e9

local function apply(more)
    local t = { on = true, players = cfg.players, pads = cfg.pads, leash = cfg.leash }
    for k, v in pairs(more or {}) do t[k] = v end
    characters.players(t)
end

local function save()
    local f = io.open(FILE, "w")
    if not f then return end
    for k, v in pairs(cfg) do f:write(k, "=", math.floor(v), "\n") end
    f:close()
end

function mod.init()
    local f = io.open(FILE, "r")
    if f then
        for k, v in f:read("a"):gmatch("(%w+)=(%d+)") do if cfg[k] then cfg[k] = math.tointeger(tonumber(v)) end end
        f:close()
    end
    if cfg.players < 2 or cfg.players > 4 then cfg.players = 2 end
    if not PADS[cfg.pads] then cfg.pads = 0 end
    apply()
end

function mod.on_unload() characters.players { on = false } end

function mod.on_frame()
    local now = input.key_down(F8)
    if now and not held then apply { call = true } end
    held = now
    local msg = characters.players()
    if msg ~= last then last, shown_at = msg, modloader.time_ms() end
end

function mod.on_hud(hud, w, h)
    if last == "" or modloader.time_ms() - shown_at > 3000 then return end
    local scale = math.max(1, math.floor(h / 540 + 0.5))
    hud.text((w - hud.text_width(last, scale)) // 2, h - 60 * scale, last, 0xFFFFFFFF, scale, true)
end

local function render(ui)
    ui.section("More Players")
    local msg, n = characters.players()
    ui.label_colored(n > 1 and n .. " players" or msg ~= "" and msg or "waiting for a level", 0xFFB0FFB0)
    ui.hint("All play in one picture and the camera follows the first player. F8 or the button puts the others next to the first. Health is shared.", 50)
    ui.row(26, 1)
    if ui.button("The others to the first") then apply { call = true } end
    ui.section("Players")
    ui.row(26, 3)
    for i = 2, 4 do if ui.button(cfg.players == i and "[" .. i .. "]" or tostring(i)) then cfg.players = i; save(); apply() end end
    ui.section("Controls")
    for i = 0, 2 do
        ui.row(24, 1)
        if ui.button((cfg.pads == i and "[x] " or "[ ] ") .. PADS[i]) then cfg.pads = i; save(); apply() end
    end
    ui.hint("By itself: with fewer controllers than players the first one has the keyboard.", 18)
    local old = cfg.leash
    cfg.leash = ui.prop_int_row("Bring along from (m, 0 = never)", cfg.leash, 0, 200, 5)
    if cfg.leash ~= old then save(); apply() end
end

mod.page = { title = "Players", render = render }
return mod
