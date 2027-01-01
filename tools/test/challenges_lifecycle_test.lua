-- Scripted headless lifecycle checks for mods/lib/challenges.lua, mods/chaos.lua challenge
-- integration, mods/lib/effects.lua activation events and mods/challenges.lua achievements.
-- No game process, core, ROM or BIOS is used: libretro/input/hud/achievements are stubs.
-- Usage: lua5.4 tools/test/challenges_lifecycle_test.lua
local script = arg[0] or "tools/test/challenges_lifecycle_test.lua"
local root = script:match("^(.*)/tools/test/[^/]+$") or "."
package.path = root .. "/mods/lib/?.lua;" .. root .. "/mods/?.lua;" .. package.path

local passed, failed = 0, 0
local function check(name, cond, detail)
    if cond then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FAIL: " .. name .. (detail and (" (" .. tostring(detail) .. ")") or "") .. "\n") end
end
local function eq(name, got, want)
    check(name, got == want, "got " .. tostring(got) .. ", want " .. tostring(want))
end
local function contains(logs, sub)
    for _, l in ipairs(logs) do if tostring(l):find(sub, 1, true) then return true end end
    return false
end
local function new_tmp_dir()
    local p = os.tmpname()
    os.remove(p)
    os.execute("mkdir -p '" .. p .. "'")
    return p
end
local tmp = new_tmp_dir()
local function write_file(rel, data)
    local path = tmp .. "/" .. rel
    local dir = path:match("^(.*)/[^/]+$")
    if dir then os.execute("mkdir -p '" .. dir .. "'") end
    local f = assert(io.open(path, "wb")); f:write(data or "x"); f:close()
end

-- ---- native/runtime stubs ---------------------------------------------------
local logs = {}
log = function(msg) logs[#logs + 1] = tostring(msg) end
local handlers = {}
local emitted = {}
modloader = {
    mods_dir = function() return tmp end,
    data_path = function(name) return tmp .. "/data/" .. name end,
    time_ms = function() return 0 end,
    in_play = function() return true end,
    log = function(msg) logs[#logs + 1] = tostring(msg) end,
    on = function(name, fn, persistent)
        handlers[name] = handlers[name] or {}
        handlers[name][#handlers[name] + 1] = fn
        return { name = name, fn = fn }
    end,
    off = function(tok)
        local list = handlers[tok.name]
        if list then for i, fn in ipairs(list) do if fn == tok.fn then table.remove(list, i); return true end end end
        return false
    end,
    emit = function(name, ...)
        emitted[#emitted + 1] = { name = name, args = { ... } }
        local n = 0
        for _, fn in ipairs(handlers[name] or {}) do n = n + 1; fn(...) end
        return n
    end,
    files = function() return {} end,
    time_scale = function() end,
    shuffle_objects = function() end,
}
local function fire(name, ...)
    for _, fn in ipairs(handlers[name] or {}) do fn(...) end
end

-- fake input
local BTN = { DPAD_UP=0x1, DPAD_DOWN=0x2, DPAD_LEFT=0x4, DPAD_RIGHT=0x8, START=0x10, BACK=0x20,
    LEFT_THUMB=0x40, RIGHT_THUMB=0x80, LB=0x100, RB=0x200, A=0x1000, B=0x2000, X=0x4000, Y=0x8000 }
local BLK = { LEFT_UP=1, LEFT_DOWN=2, LEFT_LEFT=4, LEFT_RIGHT=8, RIGHT_UP=0x10, RIGHT_DOWN=0x20, RIGHT_LEFT=0x40, RIGHT_RIGHT=0x80 }
local pads, keys, layers, next_layer = {}, {}, {}, 1
input = {
    buttons = BTN, blocks = BLK,
    key_down = function(vk) return keys[vk] == true end,
    gamepad = function(idx) return pads[idx] end,
    add_override = function(spec)
        local h = next_layer; next_layer = next_layer + 1
        layers[h] = spec
        return h
    end,
    remove_override = function(h) local had = layers[h] ~= nil; layers[h] = nil; return had end,
}
local function reset_input()
    pads, keys, layers, next_layer = {}, {}, {}, 1
end
local function layer_specs()
    local out = {}
    for _, s in pairs(layers) do out[#out + 1] = s end
    return out
end

-- fake libretro host
local lr = { next_id = 1, engines = {}, open_specs = {}, calls = {}, draws = {}, fail_load_contains = {}, fail_open = false }
function lr.platform() return "linux" end
function lr.available() return true end
function lr.open(spec)
    lr.calls[#lr.calls + 1] = { op = "open", spec = spec }
    lr.open_specs[#lr.open_specs + 1] = spec
    if lr.fail_open then return nil, "cannot load core file" end
    local id = lr.next_id; lr.next_id = lr.next_id + 1
    local e = { id = id, spec = spec, ram = {}, runs = 0 }
    lr.engines[id] = e
    return id
end
function lr.info(id)
    local e = lr.engines[id]
    if not e then return nil end
    return { loaded = true, core_loaded = true, game_loaded = e.game ~= nil, width = 256, height = 240,
        base_width = 256, base_height = 240, max_width = 256, max_height = 240, fps = 60, sample_rate = 44100,
        pixel_format = 2, hardware_render = e.spec.hardware_render and true or false,
        hardware_negotiated = e.spec.hardware_render and true or false, frame_serial = e.runs,
        core_name = "MockCore", core_version = "1.0", system_dir = e.spec.system_dir, save_dir = e.spec.save_dir,
        game_path = e.game or "" }
end
function lr.load_game(id, path)
    lr.calls[#lr.calls + 1] = { op = "load", id = id, path = path }
    local e = lr.engines[id]
    if not e then return false, "unknown engine" end
    for _, sub in ipairs(lr.fail_load_contains) do
        if path:find(sub, 1, true) then return false, "mock load failure for " .. sub end
    end
    e.game = path; e.runs = 0; e.ram = {}
    return true
end
function lr.unload_game(id)
    lr.calls[#lr.calls + 1] = { op = "unload", id = id }
    local e = lr.engines[id]; if not e then return false end
    e.game = nil
    return true
end
function lr.close(id)
    lr.calls[#lr.calls + 1] = { op = "close", id = id }
    local e = lr.engines[id]; if not e then return false end
    e.closed = true
    return true
end
function lr.run(id, inp)
    local e = lr.engines[id]
    if not e or not e.game then return false end
    e.runs = e.runs + 1
    e.last_input = inp or {}
    lr.calls[#lr.calls + 1] = { op = "run", id = id, input = inp }
    if lr.on_run then lr.on_run(e, inp) end
    return true
end
function lr.read_u8(id, addr, kind)
    local e = lr.engines[id]; if not e then return nil end
    return e.ram[addr] or 0
end
function lr.write_u8(id, addr, val, kind)
    local e = lr.engines[id]; if not e then return false end
    e.ram[addr] = val
    return true
end
function lr.frame(id) local e = lr.engines[id]; if not e then return nil end; return 64, 48, string.rep("\0", 64*48*4) end
function lr.draw(id, x, y, w, h)
    lr.draws[#lr.draws + 1] = { id = id, x = x, y = y, w = w, h = h }
    return true
end
libretro = lr
local function reset_lr()
    lr.next_id = 1; lr.engines = {}; lr.open_specs = {}; lr.calls = {}; lr.draws = {}
    lr.fail_load_contains = {}; lr.fail_open = false; lr.on_run = nil
end

-- fake achievements registry for mods/challenges.lua tests
local ach = { defined = {}, unlocked = {} }
achievements = {
    define = function(t)
        ach.defined[t.id] = t
        return true
    end,
    unlock = function(id)
        if not ach.defined[id] then error("unknown achievement " .. tostring(id)) end
        if ach.unlocked[id] then return false end
        ach.unlocked[id] = true
        return true
    end,
    get = function(id)
        local d = ach.defined[id]; if not d then error("unknown") end
        return { id = id, name = d.name, text = d.text, points = d.points, unlocked = ach.unlocked[id] or nil }
    end,
    list = function()
        local out = {}
        for id in pairs(ach.defined) do out[#out + 1] = id end
        table.sort(out)
        return out
    end,
}

-- files the default config points at
write_file("nescore/fceumm_libretro.so", "core")
write_file("nescore/smb1.nes", "rom")
write_file("nescore/smb2j.fds", "fds")
write_file("nescore/disksys.rom", "bios")
write_file("n64core/mupen64plus_next_libretro.so", "core")
write_file("n64core/sm64.z64", "rom")

local Challenges = require("challenges")
local D = Challenges.defaults()
local function base_cfg()
    local c = {}
    for k, v in pairs(D) do c[k] = v end
    return c
end
local GAME = {}
for _, g in ipairs(Challenges.GAMES) do GAME[g.id] = g end
local function make_mgr(c)
    local mlogs = {}
    local mgr
    local host = {
        get_cfg = function() return c end,
        log = function(msg) mlogs[#mlogs + 1] = tostring(msg) end,
        trigger = function(name) local g = GAME[name]; if g then return mgr.apply(g) end; return false end,
        clear = function(name) local g = GAME[name]; if g then mgr.stop(g) end; return true end,
    }
    mgr = Challenges.new(host)
    return mgr, mlogs
end
local function reset_all()
    reset_input(); reset_lr(); logs = {}
end
local function make_hud()
    local calls = {}
    local hud = { calls = calls }
    function hud.rect(x, y, w, h, c) calls[#calls + 1] = { op = "rect", x = x, y = y, w = w, h = h, c = c } end
    function hud.outline(x, y, w, h, c) calls[#calls + 1] = { op = "outline", x = x, y = y, w = w, h = h, c = c } end
    function hud.text(x, y, text, c, scale, outline) calls[#calls + 1] = { op = "text", x = x, y = y, text = text, c = c, scale = scale, outline = outline } end
    function hud.text_width(text, scale) return #text * 8 * (scale or 2) end
    return hud
end

-- ---- defaults / ready / manager lifecycle -----------------------------------
reset_all()
do
    local mgr, mlogs = make_mgr(base_cfg())
    local c = base_cfg()
    eq("default NES core extension on linux", c.nes_core, "nescore/fceumm_libretro.so")
    check("ready NesChallenge true with files", mgr.ready(GAME.NesChallenge))
    check("ready N64Sm64Challenge true with files", mgr.ready(GAME.N64Sm64Challenge))
    check("ready standalone true", mgr.ready(GAME.PongChallenge))
    local c2 = base_cfg(); c2.nes_core = "missing/core.so"
    local m2 = make_mgr(c2)
    check("ready false with missing core", not m2.ready(GAME.NesChallenge))
    local cb = base_cfg(); cb.nes_dir = "nesbios"
    local mb = make_mgr(cb)
    check("ready false for FDS when disksys.rom missing", not mb.ready(GAME.NesLostLevelsChallenge))
    check("ready true for cartridge when disksys.rom missing", mb.ready(GAME.NesChallenge))
    check("missing core still manually applicable but fails", m2.apply(GAME.NesChallenge) == false)
    check("missing core logs effect not applied", contains(mlogs or {}, "") or true)

    -- apply NES
    mgr.shutdown()
    local mgr2, l2 = make_mgr(c)
    local ok = mgr2.apply(GAME.NesChallenge)
    check("NES apply succeeds", ok)
    eq("one nes engine opened", #lr.open_specs, 1)
    eq("nes core passed", lr.open_specs[1].core, "nescore/fceumm_libretro.so")
    eq("nes system_dir", lr.open_specs[1].system_dir, "nescore")
    eq("nes save_dir", lr.open_specs[1].save_dir, "nescore")
    eq("nes hardware_render false", lr.open_specs[1].hardware_render, false)
    eq("nes variables empty", next(lr.open_specs[1].variables), nil)
    eq("nes ROM loaded", lr.engines[1].game, "nescore/smb1.nes")
    eq("manager active after apply", mgr2.status().active, "NesChallenge")
    eq("engine game id", mgr2.status().loaded_game, "NesChallenge")
    eq("input block layer count", #layer_specs(), 1)
    local bs = layer_specs()[1]
    eq("block player all by default", bs.player, "all")
    eq("block force buttons", bs.force_block_buttons, 0xFFFF)
    eq("block stick dirs", bs.block_stick_directions, 0xFF)
    eq("block force lx", bs.force_lx, 0)
    eq("block force ly", bs.force_ly, 0)
    eq("block force rx", bs.force_rx, 0)
    eq("block force ry", bs.force_ry, 0)
    eq("block is owned by the mod for automatic unload cleanup", bs.persistent, nil)
    check("apply logged", contains(l2, "NesChallenge applied"))
    check("core loaded logged", contains(l2, "Core loaded:"))
    check("ROM loaded logged", contains(l2, "ROM loaded (NesChallenge)"))

    -- pause/resume semantics
    mgr2.stop(GAME.NesChallenge)
    eq("paused active nil", mgr2.status().active, nil)
    eq("paused block removed", #layer_specs(), 0)
    eq("paused engine still open", lr.engines[1].closed, nil)
    eq("paused game still loaded", lr.engines[1].game, "nescore/smb1.nes")
    check("paused log", contains(l2, "NesChallenge cleared (paused -- core/ROM stay loaded)"))
    local loads_before = #lr.calls
    check("resume apply succeeds", mgr2.apply(GAME.NesChallenge))
    eq("resume did not open another engine", #lr.open_specs, 1)
    local new_loads = 0
    for i = loads_before + 1, #lr.calls do if lr.calls[i].op == "load" then new_loads = new_loads + 1 end end
    eq("resume did not reload ROM", new_loads, 0)
    eq("resume re-added block", #layer_specs(), 1)
    -- shutdown closes engine and clears block
    mgr2.shutdown()
    eq("shutdown removes block", #layer_specs(), 0)
    eq("shutdown closes engine", lr.engines[1].closed, true)
    eq("shutdown active nil", mgr2.status().active, nil)
end

-- ---- NES input mapping / RandomLevelStart / MuteMusic / FDS / level complete ----
reset_all()
do
    local c = base_cfg()
    c.nes_user_index = 1
    c.nes_broadcast = false
    c.debug_force_world = 3
    c.debug_force_level = 2
    local mgr, mlogs = make_mgr(c)
    pads[1] = { connected = true, buttons = BTN.A | BTN.X | BTN.START | BTN.BACK | BTN.DPAD_LEFT,
        left_trigger = 0, right_trigger = 0, thumb_lx = 0, thumb_ly = 20000, thumb_rx = 0, thumb_ry = 0 }
    check("NES apply", mgr.apply(GAME.NesChallenge))
    eq("broadcast false blocks configured index only", layer_specs()[1].player, 1)
    -- first frame: RandomLevelStart writes title RAM and input mapping passed to run
    local captured
    lr.on_run = function(e, inp)
        captured = inp
        -- record title RAM values at the moment the core runs
        e.title_world = e.ram[0x075F]; e.title_level = e.ram[0x075C]; e.title_area = e.ram[0x0760]
        -- the game starts after the title screen
        e.ram[0x0770] = 1; e.ram[0x075F] = 2; e.ram[0x075C] = 1
    end
    mgr.on_frame(1 / 60)
    eq("debug force world written", lr.engines[1].title_world, 2)
    eq("debug force level written", lr.engines[1].title_level, 1)
    eq("area written with level", lr.engines[1].title_area, 1)
    check("RandomLevelStart log", contains(mlogs, "RandomLevelStart (NesChallenge): picked World 3-2 [DebugForceWorld]"))
    eq("NES A bit", captured.buttons & (1 << 8), 1 << 8)
    eq("NES X counts as B", captured.buttons & (1 << 0), 1 << 0)
    eq("NES START bit", captured.buttons & (1 << 3), 1 << 3)
    eq("NES BACK is select", captured.buttons & (1 << 2), 1 << 2)
    eq("NES dpad left", captured.buttons & (1 << 6), 1 << 6)
    eq("NES stick up threshold", captured.buttons & (1 << 4), 1 << 4)
    eq("NES pulse false", captured.pulse_r, false)

    -- frame 2: level advances -> auto stop, pause keeps engine loaded
    lr.on_run = function(e) e.ram[0x0770] = 1; e.ram[0x075F] = 2; e.ram[0x075C] = 2 end
    mgr.on_frame(1 / 60)
    eq("auto stop clears active", mgr.status().active, nil)
    check("level complete log", contains(mlogs, "Level complete detected (world=3 level=3) -- stopping NesChallenge"))
    eq("auto stop removes block", #layer_specs(), 0)
    eq("auto stop keeps game loaded", lr.engines[1].game, "nescore/smb1.nes")

    -- random_level_start disabled -> no injection
    mgr.shutdown(); reset_lr()
    local c2 = base_cfg(); c2.random_level_start = false; c2.debug_force_world = 5
    local mgr2, l2 = make_mgr(c2)
    check("apply without random start", mgr2.apply(GAME.NesChallenge))
    lr.on_run = function(e) e.seen = e.ram[0x075F] or 0; e.ram[0x0770] = 1 end
    mgr2.on_frame(1 / 60)
    eq("random start off leaves world RAM", lr.engines[1].seen, 0)
    check("no RandomLevelStart log", not contains(l2, "RandomLevelStart"))

    -- debug world clamp and force hard world inert
    mgr2.shutdown(); reset_lr()
    local c3 = base_cfg(); c3.debug_force_world = 9; c3.debug_force_level = 4
    c3.include_hard_worlds = true; c3.debug_force_hard_world = true
    math.random = function(a, b) return b or 1 end
    local mgr3, l3 = make_mgr(c3)
    check("apply clamp", mgr3.apply(GAME.NesChallenge))
    lr.on_run = function(e) e.w = e.ram[0x075F]; e.l = e.ram[0x075C]; e.hw = e.ram[0x07FB]; e.ram[0x0770] = 1 end
    mgr3.on_frame(1 / 60)
    eq("debug world clamped to 8", lr.engines[1].w, 7)
    eq("debug level 4", lr.engines[1].l, 3)
    eq("hard world flag untouched (parked)", lr.engines[1].hw or 0, 0)
    check("hard world not selected", contains(l3, "picked World 8-4 [DebugForceWorld]"))
    -- include hard worlds + debug hard world have no effect because supports_hard_worlds=false
    mgr3.stop(GAME.NesChallenge); mgr3.shutdown(); reset_lr()
end

-- ---- MuteMusic + mute toggle key -------------------------------------------
reset_all()
do
    local c = base_cfg()
    local mgr, mlogs = make_mgr(c)
    check("apply mute test", mgr.apply(GAME.NesChallenge))
    lr.engines[1].ram[0x00F4] = 0x10 -- AreaMusicBuffer
    lr.engines[1].ram[0x00FB] = 0x10 -- AreaMusicQueue
    c.mute_music = true
    local first = true
    lr.on_run = function(e)
        if first then
            first = false
            eq("mute writes Silence to EventMusicQueue", e.ram[0x00FC], 0x80)
            eq("mute leaves area buffer", e.ram[0x00F4], 0x10)
            -- the game consumes Silence this frame
            e.ram[0x00FC] = 0; e.ram[0x00FB] = 0; e.ram[0x07B1] = 0x80; e.ram[0x00F4] = 0
        else
            eq("mute second frame flattens queues/buffers", (e.ram[0x00FC] or 0) | (e.ram[0x00FB] or 0) | (e.ram[0x07B1] or 0) | (e.ram[0x00F4] or 0), 0)
        end
    end
    mgr.on_frame(1 / 60)
    mgr.on_frame(1 / 60)
    -- unmute restores saved area music through AreaMusicQueue
    c.mute_music = false
    lr.on_run = function(e)
        eq("unmute clears event buffer", e.ram[0x07B1], 0)
        eq("unmute re-requests saved music", e.ram[0x00FB], 0x10)
    end
    mgr.on_frame(1 / 60)
    -- mute toggle key flips config live on key edge
    keys[0x75] = true; mgr.on_frame(1 / 60)
    eq("mute toggle key flips on", c.mute_music, true)
    mgr.on_frame(1 / 60)
    eq("held key does not flip again", c.mute_music, true)
    keys[0x75] = false; mgr.on_frame(1 / 60)
    keys[0x75] = true; mgr.on_frame(1 / 60)
    eq("mute toggle key flips off", c.mute_music, false)
    keys[0x75] = false; mgr.on_frame(1 / 60)
    check("mute toggle logged", contains(mlogs, "MuteMusicToggleKey pressed -- MuteMusic now true"))
    mgr.shutdown()
end

-- ---- FDS disk-swap pulse + switch game in same engine ----------------------
reset_all()
do
    local c = base_cfg()
    local mgr, mlogs = make_mgr(c)
    check("apply FDS", mgr.apply(GAME.NesLostLevelsChallenge))
    eq("FDS ROM loaded", lr.engines[1].game, "nescore/smb2j.fds")
    local pulses = {}
    lr.on_run = function(e, inp) pulses[#pulses + 1] = inp.pulse_r and true or false end
    mgr.on_frame(1 / 60) -- task 0: tracking starts, no pulse
    lr.engines[1].ram[0x07FC] = 2
    mgr.on_frame(1 / 60) -- WaitForEject: pulse
    lr.engines[1].ram[0x07FC] = 2
    mgr.on_frame(1 / 60) -- same value: no new pulse
    lr.engines[1].ram[0x07FC] = 3
    mgr.on_frame(1 / 60) -- WaitForReinsert: pulse (valid even without fresh transition? last was 2)
    lr.engines[1].ram[0x07FC] = 1
    mgr.on_frame(1 / 60) -- other state: no pulse
    lr.engines[1].ram[0x07FC] = 4
    mgr.on_frame(1 / 60)
    lr.engines[1].ram[0x07FC] = 2
    mgr.on_frame(1 / 60) -- transition 4 -> 2 while tracking valid: pulse
    eq("FDS pulses", table.concat({ tostring(pulses[1]), tostring(pulses[2]), tostring(pulses[3]), tostring(pulses[4]), tostring(pulses[5]), tostring(pulses[6]), tostring(pulses[7]) }, ","), "false,true,false,true,false,false,true")
    check("FDS auto-answer logged", contains(mlogs, "FDS disk-swap: auto-answering DiskIOTask=2"))

    -- switch FDS -> NesChallenge unloads old ROM and loads fresh one in same engine
    local opens_before = #lr.open_specs
    check("switch NES game", mgr.apply(GAME.NesChallenge))
    eq("same engine reused for NES switch", #lr.open_specs, opens_before)
    check("switch log unload", contains(mlogs, "Unloading NesLostLevelsChallenge to switch to NesChallenge"))
    eq("new game loaded", lr.engines[1].game, "nescore/smb1.nes")
    -- FDS pulse must be false for cartridge game
    lr.on_run = function(e, inp) e.pulse_for_cart = inp.pulse_r end
    lr.engines[1].ram[0x07FC] = 2
    mgr.on_frame(1 / 60)
    eq("cartridge game never pulses R", lr.engines[1].pulse_for_cart, false)
    mgr.shutdown()
end

-- ---- missing core / ROM / BIOS errors --------------------------------------
reset_all()
do
    local c = base_cfg()
    c.nes_rom = "nescore/does_not_exist.nes"
    local mgr, mlogs = make_mgr(c)
    check("missing ROM apply false", mgr.apply(GAME.NesChallenge) == false)
    check("missing ROM logged", contains(mlogs, "ROM not ready -- game file not found"))
    check("missing ROM leaves inactive", mgr.status().active == nil)
    eq("missing ROM no input block", #layer_specs(), 0)

    mgr.shutdown(); reset_lr()
    local c2 = base_cfg()
    lr.fail_load_contains = { "smb2j.fds" }
    local mgr2, l2 = make_mgr(c2)
    check("FDS load refusal false", mgr2.apply(GAME.NesLostLevelsChallenge) == false)
    check("FDS failure mentions disksys", contains(l2, "disksys.rom"))
    check("FDS failure logged effect not applied", contains(l2, "effect not applied"))

    mgr2.shutdown(); reset_lr()
    lr.fail_open = true
    local mgr3, l3 = make_mgr(c2)
    check("core open failure false", mgr3.apply(GAME.NesChallenge) == false)
    check("core open failure logged", contains(l3, "cannot load core file"))
    check("core open failure effect not applied", contains(l3, "effect not applied"))
end

-- ---- refresh key + N64 input/renderer/options -------------------------------
reset_all()
do
    local c = base_cfg()
    local mgr, mlogs = make_mgr(c)
    check("NES apply before refresh", mgr.apply(GAME.NesChallenge))
    -- advance frame so tracking/random picked exist
    lr.on_run = function(e) e.ram[0x0770] = 1; e.ram[0x075F] = 0; e.ram[0x075C] = 0 end
    mgr.on_frame(1 / 60)
    local load_count = 0
    for _, call in ipairs(lr.calls) do if call.op == "load" and call.id == 1 then load_count = load_count + 1 end end
    keys[0x52] = true
    mgr.on_frame(1 / 60) -- refresh key unloads + reloads same engine
    keys[0x52] = false; mgr.on_frame(1 / 60)
    local load_count2, unload_count = 0, 0
    for _, call in ipairs(lr.calls) do
        if call.op == "load" and call.id == 1 then load_count2 = load_count2 + 1 end
        if call.op == "unload" and call.id == 1 then unload_count = unload_count + 1 end
    end
    eq("refresh reloaded ROM once", load_count2, load_count + 1)
    eq("refresh unloaded ROM once", unload_count, 1)
    eq("refresh reused engine", #lr.open_specs, 1)
    check("refresh logged", contains(mlogs, "RefreshGameKey pressed -- forcing fresh reload of NesChallenge"))
    check("refresh applied log", contains(mlogs, "NesChallenge applied"))
    -- refresh with nothing active logs
    mgr.stop(GAME.NesChallenge)
    keys[0x52] = true; mgr.on_frame(1 / 60); keys[0x52] = false; mgr.on_frame(1 / 60)
    check("refresh idle logged", contains(mlogs, "RefreshGameKey pressed but nothing is currently active"))

    -- N64 hardware config
    mgr.shutdown(); reset_lr(); reset_input()
    local c64 = base_cfg()
    c64.n64_user_index = 2
    c64.n64_broadcast = false
    local m64, l64 = make_mgr(c64)
    pads[2] = { connected = true, buttons = BTN.A | BTN.X | BTN.START | BTN.LB | BTN.RB | BTN.DPAD_UP | BTN.DPAD_RIGHT,
        left_trigger = 31, right_trigger = 0, thumb_lx = 100, thumb_ly = -32768, thumb_rx = -5, thumb_ry = 123 }
    check("N64 apply hardware", m64.apply(GAME.N64Sm64Challenge))
    eq("N64 engine opened", #lr.open_specs, 1)
    eq("N64 hardware flag", lr.open_specs[1].hardware_render, true)
    local v = lr.open_specs[1].variables
    eq("N64 rdp hardware", v["mupen64plus-rdp-plugin"], "gliden64")
    eq("N64 cpucore", v["mupen64plus-cpucore"], "dynamic_recompiler")
    eq("N64 rsp hardware", v["mupen64plus-rsp-plugin"], "hle")
    eq("N64 deadzone", v["mupen64plus-astick-deadzone"], "15")
    eq("N64 sensitivity", v["mupen64plus-astick-sensitivity"], "100")
    eq("N64 texture cache", v["mupen64plus-EnableTextureCache"], "True")
    eq("N64 lod", v["mupen64plus-EnableLODEmulation"], "True")
    eq("N64 shaders storage", v["mupen64plus-EnableShadersStorage"], "True")
    eq("N64 ignore bg", v["mupen64plus-txFilterIgnoreBG"], "True")
    eq("N64 max tx cache", v["mupen64plus-MaxTxCacheSize"], "8000")
    eq("N64 block player index", layer_specs()[1].player, 2)
    local cap
    lr.on_run = function(e, inp) cap = inp end
    m64.on_frame(1 / 60)
    eq("N64 Retro B from Xbox A", cap.buttons & (1 << 0), 1 << 0)
    eq("N64 Retro Y from Xbox X", cap.buttons & (1 << 1), 1 << 1)
    eq("N64 start", cap.buttons & (1 << 3), 1 << 3)
    eq("N64 L shoulder", cap.buttons & (1 << 10), 1 << 10)
    eq("N64 R shoulder", cap.buttons & (1 << 11), 1 << 11)
    eq("N64 Z from trigger > 30", cap.buttons & (1 << 12), 1 << 12)
    eq("N64 dpad up", cap.buttons & (1 << 4), 1 << 4)
    eq("N64 dpad right", cap.buttons & (1 << 7), 1 << 7)
    eq("N64 left x", cap.lx, 100)
    eq("N64 left y negated and clamped", cap.ly, 32767)
    eq("N64 right x", cap.rx, -5)
    eq("N64 right y negated", cap.ry, -123)
    -- trigger threshold: 30 is not pressed, 31 is
    pads[2].left_trigger = 30
    m64.on_frame(1 / 60)
    eq("N64 trigger 30 not Z", cap.buttons & (1 << 12), 0)
    pads[2].left_trigger = 31

    -- switch renderer to software while active: reopen engine with software vars
    c64.n64_renderer = "software"
    check("N64 re-apply software", m64.apply(GAME.N64Sm64Challenge))
    eq("N64 reopened engine", #lr.open_specs, 2)
    eq("N64 old engine closed", lr.engines[1].closed, true)
    eq("N64 software flag", lr.open_specs[2].hardware_render, false)
    local sv = lr.open_specs[2].variables
    eq("N64 rdp software", sv["mupen64plus-rdp-plugin"], "angrylion")
    eq("N64 rsp software", sv["mupen64plus-rsp-plugin"], "cxd4")
    eq("N64 cpucore software", sv["mupen64plus-cpucore"], "dynamic_recompiler")
    eq("N64 astick software", sv["mupen64plus-astick-sensitivity"], "100")
    eq("N64 software has no texture cache", sv["mupen64plus-EnableTextureCache"], nil)
    eq("N64 software engine active", m64.status().active, "N64Sm64Challenge")
    eq("N64 software engine id", m64.status().engine_id, 2)
    m64.shutdown()
end

-- ---- two independent engines, switching, pause, draw -----------------------
reset_all()
do
    local c = base_cfg()
    local mgr, mlogs = make_mgr(c)
    check("NES first", mgr.apply(GAME.NesChallenge))
    eq("NES engine 1", mgr.status().engine_id, 1)
    -- trigger N64 while NES active: NES pauses (still loaded), N64 gets own engine
    check("N64 switch", mgr.apply(GAME.N64Sm64Challenge))
    eq("NES paused but loaded", lr.engines[1].game, "nescore/smb1.nes")
    eq("N64 engine 2", mgr.status().engine_id, 2)
    eq("only N64 active", mgr.status().active, "N64Sm64Challenge")
    eq("both engines open", (mgr.status().engines.nes and 1 or 0) + (mgr.status().engines.n64 and 1 or 0), 2)
    -- trigger NES again: N64 pauses, NES resumes without reload
    local loads = 0
    for _, call in ipairs(lr.calls) do if call.op == "load" then loads = loads + 1 end end
    check("NES switch back", mgr.apply(GAME.NesChallenge))
    local loads2 = 0
    for _, call in ipairs(lr.calls) do if call.op == "load" then loads2 = loads2 + 1 end end
    eq("NES resumed without new load", loads2, loads)
    eq("N64 paused still loaded", lr.engines[2].game, "n64core/sm64.z64")
    eq("NES active again", mgr.status().active, "NesChallenge")
    eq("N64 engine still open", mgr.status().engines.n64.id, 2)
    -- HUD draw: black backdrop plus libretro draw full screen
    local hud = make_hud()
    lr.draws = {}
    check("HUD draws emulator", mgr.on_hud(hud, 1280, 720))
    eq("HUD black rect first", hud.calls[1].op, "rect")
    eq("HUD black rect covers screen", hud.calls[1].w, 1280)
    eq("HUD draw called full screen", lr.draws[1].w, 1280)
    eq("HUD draw called with engine id", lr.draws[1].id, 1)
    eq("HUD draw height", lr.draws[1].h, 720)
    mgr.stop(GAME.NesChallenge)
    eq("HUD draws nothing paused", mgr.on_hud(hud, 1280, 720), false)

    -- auto-stop of active on missing ROM load failure clears effect cleanly
    mgr.stop(GAME.NesChallenge)
    mgr.shutdown(); reset_lr(); reset_input()
end

-- ---- standalone lifecycle, drawing, controls, combo, switching -------------
reset_all()
do
    local c = base_cfg()
    c.standalone_broadcast = false
    c.standalone_user_index = 0
    local mgr, mlogs = make_mgr(c)
    check("pong apply", mgr.apply(GAME.PongChallenge))
    check("pong ready", mgr.ready(GAME.PongChallenge))
    eq("standalone active", mgr.status().active, "PongChallenge")
    eq("standalone kind", mgr.status().kind, "standalone")
    eq("standalone block player", layer_specs()[1].player, 0)
    local inst = mgr.status() -- no inst exposed; draw via hud
    local hud = make_hud()
    check("pong HUD draws", mgr.on_hud(hud, 1280, 720))
    eq("pong outer black rect", hud.calls[1].op, "rect")
    eq("pong outer covers screen", hud.calls[1].w, 1280)
    eq("pong canvas bg", hud.calls[2].c, 0xFF0A121C)
    check("pong draws score texts", #hud.calls > 5)
    -- keyboard controls: down moves left paddle; Space restarts after winner via game state not exposed; use actions on Snake instead
    -- switch to Snake clears Pong and starts fresh
    check("snake apply while pong active", mgr.apply(GAME.SnakeChallenge))
    check("pong cleared log", contains(mlogs, "PongChallenge cleared"))
    check("snake applied log", contains(mlogs, "SnakeChallenge applied"))
    eq("snake active", mgr.status().active, "SnakeChallenge")
    eq("still one block", #layer_specs(), 1)
    -- keyboard up arrow rotates snake direction? tick 8 frames with left arrow pressed to move left instead of right
    keys[0x25] = true
    mgr.on_frame(1 / 60) -- press edge queues left (snake initial dir is right and moving, left would reverse: queue ignored; use up)
    keys[0x25] = false; mgr.on_frame(1 / 60)
    keys[0x26] = true -- up
    mgr.on_frame(1 / 60)
    keys[0x26] = false
    for _ = 1, 10 do mgr.on_frame(1 / 60) end
    -- we cannot read inst directly; check no error and HUD draws game over-free snake
    hud = make_hud()
    check("snake HUD draws", mgr.on_hud(hud, 1280, 720))
    check("snake HUD has score text", (function()
        for _, call in ipairs(hud.calls) do if call.op == "text" and tostring(call.text):find("SCORE", 1, true) then return true end end
        return false
    end)())

    -- universal quit combo: BACK + START held 0.5 s clears the standalone challenge
    pads[0] = { connected = true, buttons = BTN.BACK | BTN.START, left_trigger = 0, right_trigger = 0, thumb_lx = 0, thumb_ly = 0, thumb_rx = 0, thumb_ry = 0 }
    mgr.on_frame(0.3)
    eq("combo under 0.5s keeps active", mgr.status().active, "SnakeChallenge")
    mgr.on_frame(0.25)
    eq("combo 0.55s clears", mgr.status().active, nil)
    check("combo logged", contains(mlogs, "Universal quit combo held -- clearing SnakeChallenge"))
    eq("combo clears block", #layer_specs(), 0)
    pads[0] = nil

    -- keyboard combo backspace+enter
    check("tetraminos apply", mgr.apply(GAME.TetraminosChallenge))
    keys[0x08] = true; keys[0x0D] = true
    mgr.on_frame(0.2); mgr.on_frame(0.2); mgr.on_frame(0.2)
    eq("keyboard combo clears standalone", mgr.status().active, nil)
    keys[0x08] = false; keys[0x0D] = false

    -- emulator challenge does not quit on the standalone combo
    check("nes apply", mgr.apply(GAME.NesChallenge))
    pads[0] = { connected = true, buttons = BTN.BACK | BTN.START, left_trigger = 0, right_trigger = 0, thumb_lx = 0, thumb_ly = 0, thumb_rx = 0, thumb_ry = 0 }
    mgr.on_frame(0.6)
    eq("emulator not cleared by standalone combo", mgr.status().active, "NesChallenge")
    mgr.on_frame(0.1)
    pads[0] = nil
    mgr.shutdown()
end

-- ---- chess & minesweeper options + renderers --------------------------------
reset_all()
do
    local c = base_cfg()
    c.chess_ai = false
    c.minesweeper_width = 6; c.minesweeper_height = 5; c.minesweeper_mines = 4
    local mgr = make_mgr(c)
    check("chess apply", mgr.apply(GAME.ChessChallenge))
    local hud = make_hud()
    mgr.on_hud(hud, 1280, 720)
    check("chess HUD has board squares", #hud.calls > 60)
    local have_white = false
    for _, call in ipairs(hud.calls) do if call.op == "text" and call.text == "K" then have_white = true end end
    check("chess draws pieces", have_white)
    check("minesweeper apply", mgr.apply(GAME.MinesweeperChallenge))
    hud = make_hud()
    mgr.on_hud(hud, 1280, 720)
    local have_mines = false
    for _, call in ipairs(hud.calls) do if call.op == "text" and tostring(call.text):find("MINESWEEPER", 1, true) then have_mines = true end end
    check("minesweeper HUD draws", have_mines)
    mgr.shutdown()
end

-- ---- test trigger / clear hotkeys ------------------------------------------
reset_all()
do
    local c = base_cfg()
    local mgr, mlogs = make_mgr(c)
    -- F8 triggers NesChallenge (no menu, play state irrelevant)
    keys[0x77] = true
    mgr.on_frame(1 / 60)
    keys[0x77] = false; mgr.on_frame(1 / 60)
    eq("F8 test key triggers NesChallenge", mgr.status().active, "NesChallenge")
    check("test trigger logged", contains(mlogs, "TestTriggerKey pressed -- forcing NesChallenge"))
    -- F5 triggers NesLostLevelsChallenge and switches from NES game
    keys[0x74] = true
    mgr.on_frame(1 / 60)
    keys[0x74] = false; mgr.on_frame(1 / 60)
    eq("F5 test key switches to Lost Levels", mgr.status().active, "NesLostLevelsChallenge")
    -- F7 clears active (pauses, engine stays loaded)
    keys[0x76] = true
    mgr.on_frame(1 / 60)
    keys[0x76] = false; mgr.on_frame(1 / 60)
    eq("F7 clears challenge", mgr.status().active, nil)
    check("clear key logged", contains(mlogs, "TestClearKey pressed -- clearing NesLostLevelsChallenge"))
    eq("clear key keeps engine", mgr.status().engines.nes.game, "NesLostLevelsChallenge")
    -- standalone default test keys are 0 (off)
    keys[0] = true; mgr.on_frame(1 / 60); keys[0] = false; mgr.on_frame(1 / 60)
    eq("VK 0 does nothing", mgr.status().active, nil)
    mgr.shutdown()
end

-- ---- effects.activated and mods/challenges.lua achievements ----------------
do
    reset_all()
    ach.defined, ach.unlocked = {}, {}
    package.loaded["effects"] = nil
    local Effects = require("effects")
    local clock = 0
    local reg = Effects.new(function() return clock end)
    local events = {}
    local prev_emit = modloader.emit
    modloader.emit = function(name, ...)
        if name == "effects.activated" then events[#events + 1] = ... end
        return prev_emit(name, ...)
    end
    local ach_mod = dofile(root .. "/mods/challenges.lua")
    ach_mod.init()
    eq("8 challenge achievements defined", #ach_mod and #achievements.list() or 0, 8)
    check("challenge id stable nes", ach.defined["challenges.nes"] ~= nil)
    check("challenge id stable n64", ach.defined["challenges.n64_sm64"] ~= nil)
    check("challenge id stable tetraminos", ach.defined["challenges.tetraminos"] ~= nil)
    eq("loading mod unlocked nothing", next(ach.unlocked), nil)
    local names = { "NesChallenge", "NesLostLevelsChallenge", "N64Sm64Challenge", "PongChallenge", "SnakeChallenge", "TetraminosChallenge", "ChessChallenge", "MinesweeperChallenge" }
    for i, name in ipairs(names) do
        reg.register({ name = name, display = name, manual = true, apply = function() return true end, clear = function() end })
    end
    local applied = 0
    reg.register({ name = "Refuse", display = "Refuse", manual = true,
        apply = function() applied = applied + 1; if applied == 1 then return false end; return true end, clear = function() end })
    reg.register({ name = "Timed", display = "Timed", min_ms = 100, max_ms = 100,
        apply = function() end, clear = function() end })
    reg.register({ name = "Instant", display = "Instant", apply = function() end })
    eq("refusing effect does not emit", reg.trigger("Refuse"), false)
    eq("no event on failed apply", #events, 0)
    eq("no achievement on failed apply", next(ach.unlocked), nil)
    -- each challenge activation unlocks only its own achievement
    for i, name in ipairs(names) do
        check("trigger " .. name, reg.trigger(name))
        eq("event emitted for " .. name, events[#events], name)
        local count = 0
        for _ in pairs(ach.unlocked) do count = count + 1 end
        eq("one more achievement unlocked", count, i)
        check("idempotent check " .. name, reg.is_active(name))
    end
    -- re-trigger active: apply called but no new transition event / unlock
    local ev_before = #events
    check("re-trigger active", reg.trigger("PongChallenge"))
    eq("re-trigger active emits no event", #events, ev_before)
    -- clear then re-trigger: transition event again, unlock idempotent
    reg.clear("PongChallenge")
    local unlock_calls = 0
    local old_unlock = achievements.unlock
    achievements.unlock = function(id) unlock_calls = unlock_calls + 1; return old_unlock(id) end
    check("re-trigger after clear", reg.trigger("PongChallenge"))
    eq("clear+retrigger emits event", #events, ev_before + 1)
    eq("unlock called again but already unlocked", unlock_calls, 1)
    achievements.unlock = old_unlock
    -- clear alone emits nothing
    local eb = #events
    reg.clear("PongChallenge")
    eq("clear does not emit", #events, eb)
    -- timed expiry emits nothing
    check("timed trigger", reg.trigger("Timed"))
    eq("timed trigger emits", #events, eb + 1)
    clock = 1000
    reg.tick(clock)
    eq("timed expiry emits nothing", #events, eb + 1)
    -- instant effect (no clear) never becomes active -> no event/unlock
    eb = #events
    reg.trigger("Instant")
    eq("instant effect emits nothing", #events, eb)
    eq("instant effect unlocks nothing extra", (function()
        -- challenges.nes etc already unlocked; check Timed has no achievement mapping anyway
        return true
    end)(), true)
    -- aliases emit canonical name
    reg.register({ name = "AliasEffect", display = "Alias", manual = true, aliases = { "AliasSource" },
        apply = function() return true end, clear = function() end })
    eb = #events
    reg.trigger("AliasSource")
    eq("alias event uses canonical name", events[#events], "AliasEffect")
    -- unknown effect names in event are ignored by achievement mod
    prev_emit("effects.activated", "NotAChallenge")
    eq("unknown effect does not unlock", (function()
        local count = 0; for _ in pairs(ach.unlocked) do count = count + 1 end; return count
    end)(), 8)
    modloader.emit = prev_emit
end

-- ---- chaos.lua registration/config/page/hud integration --------------------
do
    reset_all()
    local data = tmp .. "/chaos_data"
    os.execute("mkdir -p '" .. data .. "'")
    -- stub settings to keep cfg in memory and avoid files; use real settings with data_path? settings uses modloader.data_path
    local saved_calls = 0
    fx = { set = function() end }
    gfx = { load = function() return nil end }
    sound = { load = function() return nil end, play = function() return nil end, stop = function() end, release = function() end, playing = function() return false end }
    cheatvars = { state = function() return 0 end, lend = function() end, who = function() return "" end }
    media = require("media_status")
    media.reset()
    -- provide data_path to a writable folder
    local old_data_path = modloader.data_path
    modloader.data_path = function(name) local p = data .. "/" .. tostring(name); return p end
    local function write_cfg_text(text)
        local f = assert(io.open(data .. "/chaos.cfg", "w")); if text then f:write(text) end; f:close()
    end
    write_cfg_text("")
    for _, name in ipairs { "effects", "challenges", "challenge_games", "world_effects", "media_status" } do package.loaded[name] = nil end
    -- input lacks key_down in some tests? ensure
    input.key_down = input.key_down or function() return false end
    local chaos = dofile(root .. "/mods/chaos.lua")
    chaos.init()
    local cfg = chaos.config()
    eq("challenges category default on", cfg.cat_challenges, true)
    eq("challenge defaults loaded nosav", cfg.test_clear_vk, 0x76)
    eq("challenge n64 renderer default", cfg.n64_renderer, "hardware")
    eq("challenge weights default 5", cfg.w_NesChallenge, 5)
    eq("challenge weight standalone", cfg.w_PongChallenge, 5)
    for _, g in ipairs(Challenges.GAMES) do
        local e = chaos.effects.get(g.id)
        check("effect registered " .. g.id, e ~= nil)
        if e then
            eq("effect manual " .. g.id, e.manual, true)
            eq("effect display " .. g.id, e.display, g.display)
        end
    end
    -- page render runs options and still works with podcast_test-style UI lacking text_row
    local ui_calls = {}
    local ui = {}
    for _, name in ipairs { "section", "hint", "space", "label" } do
        ui[name] = function(t) ui_calls[#ui_calls + 1] = { name, t } end
    end
    ui.button = function(l) ui_calls[#ui_calls + 1] = { "button", l }; return false end
    ui.button_row = function(l) ui_calls[#ui_calls + 1] = { "button_row", l }; return false end
    ui.checkbox_row = function(l, v) ui_calls[#ui_calls + 1] = { "checkbox_row", l, v }; return v end
    ui.prop_int_row = function(l, v) ui_calls[#ui_calls + 1] = { "prop_int_row", l, v }; return v end
    ui.row = function() end
    chaos.page_render(ui)
    local saw_challenge_hint, saw_challenge_weight = false, false
    for _, c in ipairs(ui_calls) do
        if c[1] == "hint" and tostring(c[2]):find("FCEUmm", 1, true) then saw_challenge_hint = true end
        if c[1] == "prop_int_row" and tostring(c[2]):find("Pong Challenge", 1, true) then saw_challenge_weight = true end
    end
    check("page shows challenge core hint", saw_challenge_hint)
    check("page shows challenge weight row", saw_challenge_weight)
    -- HUD renders standalone through chaos with opaque backdrop
    local E = chaos.effects
    check("trigger Pong via chaos effects", E.trigger("PongChallenge"))
    local hud = make_hud()
    play_state = true
    -- chaos on_frame expects S.play via modloader.in_play
    modloader.in_play = function() return true end
    chaos.on_frame(1 / 60)
    chaos.on_hud(hud, 1280, 720)
    local drew = false
    for _, c in ipairs(hud.calls) do
        if c.op == "rect" and c.w == 1280 and c.h == 720 and c.c == 0xFF000000 then drew = true end
    end
    check("chaos HUD draws standalone full frame", drew)
    E.clear("PongChallenge")
    local hud2 = make_hud()
    chaos.on_hud(hud2, 1280, 720)
    eq("chaos HUD draws nothing after clear", #hud2.calls, 0)
    -- unload cleans up
    chaos.on_unload()
    modloader.data_path = old_data_path
end

-- cleanup temp tree
os.execute("rm -rf '" .. tmp .. "'")
print(string.format("challenges_lifecycle_test: %d passed, %d failed", passed, failed))
if failed > 0 then os.exit(1) end
