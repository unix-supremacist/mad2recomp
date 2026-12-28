-- Two Players: a second player joins with another character, on the same screen. A local test, not part of a release.
-- The work is native (source/runtime/native_twoplayers.h, characters.second).
local mod = { id = "two_players", name = "Two Players (test)", version = "0.1" }

local FILE = modloader.data_path("two_players.cfg")
local F8 = 0x77
local WHO = { "Alex", "Marty", "Melman", "Gloria" }
local PADS = { [0] = "by itself", "keyboard = player 1, controller = player 2", "two controllers" }
local cfg = { who = 2, pads = 0, leash = 25 }
local held, last, shown_at = false, "", -1e9

local function apply(more)
    local t = { on = true, who = WHO[cfg.who], pads = cfg.pads, leash = cfg.leash }
    for k, v in pairs(more or {}) do t[k] = v end
    characters.second(t)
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
    if not WHO[cfg.who] then cfg.who = 2 end
    if not PADS[cfg.pads] then cfg.pads = 0 end
    apply()
end

function mod.on_unload() characters.second { on = false } end

function mod.on_frame()
    local now = input.key_down(F8)
    if now and not held then apply { call = true } end
    held = now
    local msg = characters.second()
    if msg ~= last then last, shown_at = msg, modloader.time_ms() end
end

function mod.on_hud(hud, w, h)
    if last == "" or modloader.time_ms() - shown_at > 3000 then return end
    local scale = math.max(1, math.floor(h / 540 + 0.5))
    hud.text((w - hud.text_width(last, scale)) // 2, h - 60 * scale, last, 0xFFFFFFFF, scale, true)
end

local function render(ui)
    ui.section("Two Players")
    local msg, who = characters.second()
    ui.label_colored(who and who .. " is the second player" or msg ~= "" and msg or "waiting for a level", 0xFFB0FFB0)
    ui.hint("Both play in one picture and the camera follows the first player. F8 or the button puts the second player next to the first.", 34)
    ui.row(26, 1)
    if ui.button("Second player to the first") then apply { call = true } end
    ui.section("Second character")
    ui.row(26, 4)
    for i, n in ipairs(WHO) do if ui.button(cfg.who == i and "[" .. n .. "]" or n) then cfg.who = i; save(); apply() end end
    ui.section("Controls")
    for i = 0, 2 do
        ui.row(24, 1)
        if ui.button((cfg.pads == i and "[x] " or "[ ] ") .. PADS[i]) then cfg.pads = i; save(); apply() end
    end
    ui.hint("By itself: with one controller the first player has the keyboard, with two each has one.", 18)
    local old = cfg.leash
    cfg.leash = ui.prop_int_row("Bring along from (m, 0 = never)", cfg.leash, 0, 200, 5)
    if cfg.leash ~= old then save(); apply() end
end

mod.page = { title = "Two Players", render = render }
return mod
