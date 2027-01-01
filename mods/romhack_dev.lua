-- Romhack Dev: authoring mod, off by default unless the user switches it on.
-- Adds monkeys/coins at the player's position to a placement pack under
-- mods/data/romhack/, undoes the last placement and reloads the pack.
-- It only writes .pack files; it never edits level files, saves or assets.

local R = require("romhack")
local settings = require("settings")
local mod = { id = "romhack_dev", name = "Romhack Dev", version = "1.0" }

local cfg = settings.load("romhack_dev.cfg", {
    active_pack = "test",
    add_monkey_vk = 0x79,   -- F10
    add_coin_vk = 0x7A,     -- F11
    undo_vk = 0x7B,         -- F12
    y_offset = 0.0,
})

local last_id, last_pack, status = nil, nil, "ready"
local prev = {}

local function say(msg)
    status = msg
    R.log("%s", msg)
end

local function load_active(create)
    local p, err = R.load_pack(cfg.active_pack)
    if not p and create then
        if not tostring(cfg.active_pack):match("^[%w_%-]+$") then return nil, "invalid pack id" end
        p = R.new_pack(cfg.active_pack, cfg.active_pack)
    end
    return p, err
end

local function capture(kind)
    if not modloader.in_play() then say("not in play"); return end
    local lvl, x, y, z = romhack.player()
    if not lvl or lvl == "" or not x or x ~= x or y ~= y or z ~= z or math.abs(x) > 1e7 or math.abs(y) > 1e7 or math.abs(z) > 1e7 then
        say("no valid player position"); return
    end
    local p, err = load_active(true)
    if not p then say("pack: " .. tostring(err)); return end
    local e, aerr = R.add_entry(p, lvl, kind, x, y + (tonumber(cfg.y_offset) or 0), z, 0, 1)
    if not e then say("add failed: " .. tostring(aerr)); return end
    local ok, werr = R.save_pack(p)
    if not ok then say("write failed: " .. tostring(werr)); return end
    local rok, rerr = R.reload()
    if not rok then say("saved, reload error: " .. tostring(rerr)); return end
    last_id, last_pack = e.id, p.id
    say(string.format("added %s at %.2f %.2f %.2f", e.id, e.x, e.y, e.z))
end

local function undo()
    if not last_id or not last_pack then say("nothing to undo in this session"); return end
    local p, err = R.load_pack(last_pack)
    if not p then say("pack: " .. tostring(err)); return end
    local e = R.remove_entry(p, last_id)
    if not e then say("last placement not found"); return end
    local ok, werr = R.save_pack(p)
    if not ok then say("write failed: " .. tostring(werr)); return end
    R.reload()
    say("removed " .. last_id .. " (id retired)")
    last_id = nil
end

local function pack_ids()
    local t = {}
    for _, p in ipairs(romhack.packs()) do t[#t + 1] = p.id end
    return t
end

local function on_key(vk, fn)
    if vk and vk > 0 then
        local now = input.key_down(vk)
        if now and not prev[vk] then fn() end
        prev[vk] = now
    end
end

function mod.init()
    R.reload()
    R.log("dev ready; active pack %s", tostring(cfg.active_pack))
end

function mod.on_frame()
    on_key(cfg.add_monkey_vk, function() capture("monkey") end)
    on_key(cfg.add_coin_vk, function() capture("coin") end)
    on_key(cfg.undo_vk, undo)
end

local function render(ui)
    local s = romhack.state()
    local counts = romhack.counts()
    local lvl, x, y, z = romhack.player()
    ui.section("Romhack Dev")
    ui.label_colored("Active pack: " .. tostring(cfg.active_pack), 0xFFB0FFB0)
    ui.label(string.format("Level: %s   extra counts: monkeys %d/%d coins %d/%d",
        lvl or "-", counts.monkeys_collected, counts.monkeys_total, counts.coins_collected, counts.coins_total))
    if lvl and x then
        ui.label(string.format("Player: %.2f %.2f %.2f", x, y, z))
    else
        ui.label("Player: (not in play)")
    end
    if s.last_error and s.last_error ~= "" then ui.label_colored("Error: " .. s.last_error, 0xFFFF8080) end
    ui.hint(tostring(status), 22)
    ui.section("Capture")
    if ui.button_row("Add monkey at player") then capture("monkey") end
    if ui.button_row("Add coin at player") then capture("coin") end
    if ui.button_row("Undo last added (retire id)") then undo() end
    cfg.y_offset = ui.prop_float_row("Vertical offset (m)", cfg.y_offset, -5, 5, 0.05)
    ui.section("Pack")
    local ids = pack_ids()
    ui.row(24, #ids > 0 and #ids or 1)
    if #ids == 0 then ui.label("no packs yet; adding creates " .. tostring(cfg.active_pack)) end
    for _, id in ipairs(ids) do
        if ui.button((id == cfg.active_pack and "[" or "") .. id .. (id == cfg.active_pack and "]" or "")) then
            cfg.active_pack = id
            say("active pack " .. id)
        end
    end
    if ui.button_row("Reload packs") then
        local ok, err = R.reload()
        say(ok and "packs reloaded" or ("reload error: " .. tostring(err)))
    end
    ui.hint(string.format("Hotkeys: F10 add monkey (VK 0x%X), F11 add coin (VK 0x%X), F12 undo (VK 0x%X); configurable in romhack_dev.cfg.",
        cfg.add_monkey_vk, cfg.add_coin_vk, cfg.undo_vk), 34)
    settings.keep(cfg)
end

mod.page = { title = "Romhack Dev", render = render }
return mod
