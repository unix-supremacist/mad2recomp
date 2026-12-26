-- Character Switcher: play as any character or object of the level, not only the ones the level lets you switch to.
-- A port of mad2charswitch (mad2modloader). The switching itself is native (source/runtime/native_charswitch.h, table `characters`).
local mod = { id = "character_switcher", name = "Character Switcher", version = "1.0" }

local FILE = modloader.data_path("character_switcher.cfg")
local F5, F6, F7, SHIFT = 0x74, 0x75, 0x76, 0x10
local cfg = { all = true, keep_place = true, camera = true, keys = true, frames = 90, message = true }
local ORDER = { "all", "keep_place", "camera", "keys", "frames", "message" }
local PAGE = 14            -- objects shown at a time
local held, first, shown_at, last_msg = {}, 1, -1e9, ""

local function save()
    local f = io.open(FILE, "w")
    if not f then return end
    for _, k in ipairs(ORDER) do f:write(k, "=", type(cfg[k]) == "number" and cfg[k] or cfg[k] and 1 or 0, "\n") end
    f:close()
end

local function apply() characters.options { all = cfg.all, keep_place = cfg.keep_place, camera = cfg.camera, frames = cfg.frames } end

function mod.init()
    local f = io.open(FILE, "r")
    if f then
        for k, v in f:read("a"):gmatch("([%w_]+)=(%d+)") do
            if type(cfg[k]) == "boolean" then cfg[k] = v ~= "0" elseif type(cfg[k]) == "number" then cfg[k] = math.tointeger(tonumber(v)) end
        end
        f:close()
    end
    apply()
end

local function pressed(vk)
    local now = input.key_down(vk)
    local new = now and not held[vk]
    held[vk] = now
    return new
end

function mod.on_frame()
    local a, b, c = pressed(F6), pressed(F7), pressed(F5)
    if cfg.keys then
        if a then characters.next(input.key_down(SHIFT) and -1 or 1) end
        if b then characters.next(-1) end
        if c then characters.respawn() end
    end
    local msg = characters.status()
    if msg ~= last_msg then last_msg, shown_at = msg, modloader.time_ms() end
end

function mod.on_hud(hud, w, h)
    if not cfg.message or last_msg == "" or modloader.time_ms() - shown_at > 3000 then return end
    local scale = math.max(1, math.floor(h / 540 + 0.5))
    hud.text((w - hud.text_width(last_msg, scale)) // 2, h - 40 * scale, last_msg, 0xFFFFFFFF, scale, true)
end

local function render(ui)
    ui.section("Character Switcher")
    ui.hint("F6 next character, F7 or Shift+F6 the one before, F5 puts the player where the camera is (also after the debug free camera).", 34)
    local msg, busy = characters.status()
    ui.label_colored(busy and "switching..." or msg ~= "" and msg or "ready", 0xFFB0FFB0)
    ui.row(26, 3)
    if ui.button("Previous") then characters.next(-1) end
    if ui.button("Next") then characters.next(1) end
    if ui.button("Respawn at camera") then characters.respawn() end

    local list = characters.list()
    ui.section("In this level")
    if #list == 0 then ui.hint("Nothing yet: the list fills about a second after a level has started.", 18) end
    if #list > PAGE then
        ui.row(24, 3)
        if ui.button("< Page") then first = first - PAGE end
        if ui.button("Page >") then first = first + PAGE end
        if first > #list then first = 1 elseif first < 1 then first = (#list - 1) // PAGE * PAGE + 1 end
        ui.label(string.format("%d-%d of %d", first, math.min(first + PAGE - 1, #list), #list))
    else first = 1 end
    for i = first, math.min(first + PAGE - 1, #list) do
        local c = list[i]
        local note = c.playing and "  (you)" or c.failed and "  (did not work)" or ""
        ui.row(24, 1)
        if ui.button(string.format("%s   %s%s", c.name, c.kind == "player" and "[player]" or c.kind == "had" and "[was played]" or c.script, note)) then characters.switch(c.actor) end
    end
    ui.hint("Objects without a player script can be chosen too, but most of them only stand there: use Previous or F7 to go back to a character.", 34)

    ui.section("Settings")
    local old = {}
    for k, v in pairs(cfg) do old[k] = v end
    cfg.all = ui.checkbox_row("List every object with a model", cfg.all)
    cfg.keep_place = ui.checkbox_row("Start where the last one stood", cfg.keep_place)
    cfg.camera = ui.checkbox_row("Take the camera along", cfg.camera)
    cfg.keys = ui.checkbox_row("Keys F5, F6 and F7", cfg.keys)
    cfg.message = ui.checkbox_row("Show messages in the picture", cfg.message)
    cfg.frames = ui.prop_int_row("Give up after (1/60 s)", cfg.frames, 20, 1200, 10)
    for k, v in pairs(cfg) do if old[k] ~= v then save(); apply(); break end end
end

mod.page = { title = "Characters", render = render }
return mod
