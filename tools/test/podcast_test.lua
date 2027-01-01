-- Headless checks for item 10.4/10.5: shared media status, PodcastBreak chaos effect
-- and the standalone Podcast HUD. No game process or audio device: sound.* and the
-- HUD/UI hosts are small stubs, with a scripted clock.

local root = arg[0]:match("^(.*)/tools/test/[^/]+$") or "."
package.path = root .. "/mods/lib/?.lua;" .. package.path

local failures = 0
local function check(cond, msg)
    if not cond then
        failures = failures + 1
        io.stderr:write("FAIL: " .. tostring(msg) .. "\n")
    end
end
local function eq(a, b, msg)
    check(a == b, (msg or "") .. " (got " .. tostring(a) .. ", want " .. tostring(b) .. ")")
end

local tmp = os.tmpname()
os.remove(tmp)
assert(os.execute("mkdir -p '" .. tmp .. "/data'") == 0 or true)
assert(os.execute("mkdir -p '" .. tmp .. "/mods'") == 0 or true)
local function write_file(path, text)
    local f = assert(io.open(path, "w")); f:write(text); f:close()
end
local function read_file(path)
    local f = io.open(path, "r"); if not f then return nil end
    local s = f:read("*a"); f:close(); return s
end
local function remove_file(path) os.remove(path) end
local function write_cfg(name, text)
    local p = tmp .. "/data/" .. name
    if text then write_file(p, text) else remove_file(p) end
end

-- ---- scripted host ----------------------------------------------------------
local now, play = 0, true
local keys = {}
local logs = {}
local handlers = {}
local folder_entries = {}
local file_calls = {}
local layers, next_layer = {}, 1

function log(msg) logs[#logs + 1] = tostring(msg) end
local function logs_contain(substr)
    for _, l in ipairs(logs) do if l:find(substr, 1, true) then return true end end
    return false
end

sound = { _sounds = {}, _voices = {}, _events = {}, _fail_paths = {}, _fail_play = false, _fail_first = false, _next_h = 0, _next_id = 0 }
function sound.load(path)
    sound._events[#sound._events + 1] = { op = "load", path = path }
    if sound._fail_first then sound._fail_first = false; return nil end
    if sound._fail_paths[path] then return nil end
    for h, s in pairs(sound._sounds) do if s.path == path then return h end end
    sound._next_h = sound._next_h + 1
    sound._sounds[sound._next_h] = { path = path, dur = 2.0 }
    return sound._next_h
end
function sound.duration(h) return sound._sounds[h] and sound._sounds[h].dur or 0 end
function sound.play(h, vol, duck)
    sound._events[#sound._events + 1] = { op = "play", h = h, vol = vol, duck = duck }
    if sound._fail_play or not sound._sounds[h] then return nil end
    local active = 0
    for _, v in pairs(sound._voices) do if v.playing then active = active + 1 end end
    if active >= 11 then return nil end
    sound._next_id = sound._next_id + 1
    sound._voices[sound._next_id] = { h = h, vol = vol, duck = duck == true, playing = true }
    return sound._next_id
end
function sound.playing(id) return sound._voices[id] ~= nil and sound._voices[id].playing == true end
function sound.stop(id)
    sound._events[#sound._events + 1] = { op = "stop", id = id }
    local v = sound._voices[id]
    if v and v.playing then v.playing = false; return true end
    return false
end
function sound.release(h)
    sound._events[#sound._events + 1] = { op = "release", h = h }
    if not sound._sounds[h] then return false end
    for _, v in pairs(sound._voices) do if v.h == h and v.playing then return false end end
    sound._sounds[h] = nil
    return true
end

input = {
    buttons = {
        DPAD_UP = 0x0001, DPAD_DOWN = 0x0002, DPAD_LEFT = 0x0004, DPAD_RIGHT = 0x0008,
        START = 0x0010, BACK = 0x0020, LEFT_THUMB = 0x0040, RIGHT_THUMB = 0x0080,
        LB = 0x0100, RB = 0x0200, A = 0x1000, B = 0x2000, X = 0x4000, Y = 0x8000,
    },
    blocks = {
        LEFT_UP = 0x0001, LEFT_DOWN = 0x0002, LEFT_LEFT = 0x0004, LEFT_RIGHT = 0x0008,
        RIGHT_UP = 0x0010, RIGHT_DOWN = 0x0020, RIGHT_LEFT = 0x0040, RIGHT_RIGHT = 0x0080,
    },
    key_down = function(vk) return keys[vk] == true end,
}
function input.add_override(spec)
    local h = next_layer; next_layer = next_layer + 1
    layers[h] = { spec = spec, order = h }
    return h
end
function input.remove_override(h) layers[h] = nil; return true end

fx = { set = function() end }
gfx = { load = function() return nil end }
cheatvars = { state = function() return 0 end, lend = function() end, who = function() return "" end }
mem = {}
modloader = {
    time_ms = function() return now end,
    in_play = function() return play end,
    data_path = function(name) return tmp .. "/data/" .. name end,
    mods_dir = function() return tmp .. "/mods" end,
    on = function(name, fn) handlers[name] = handlers[name] or {}; handlers[name][#handlers[name] + 1] = fn; return #handlers[name] end,
    events = function() return {} end,
    files = function(folder, recursive)
        file_calls[#file_calls + 1] = { folder = folder, recursive = recursive }
        if type(folder) ~= "string" or folder:find("..", 1, true) then error("modloader.files: bad name") end
        local out, src = {}, folder_entries[folder]
        if src then for i, v in ipairs(src) do out[i] = v end end
        return out
    end,
    time_scale = function() end,
    shuffle_objects = function() end,
    module_base = function() return nil end,
}
local function fire_event(name, ...)
    for _, fn in ipairs(handlers[name] or {}) do fn(...) end
end

local media = require("media_status")

local function reset_sound()
    sound._sounds, sound._voices, sound._events, sound._fail_paths = {}, {}, {}, {}
    sound._fail_play, sound._fail_first = false, false; sound._next_h, sound._next_id = 0, 0
end

local function reset_host()
    now, play = 0, true
    keys = {}
    logs = {}
    handlers = {}
    file_calls = {}
    layers, next_layer = {}, 1
    reset_sound()
    media.reset()
end

local function load_chaos(cfg_text)
    write_cfg("chaos.cfg", cfg_text)
    for _, name in ipairs { "effects", "world_effects", "level" } do package.loaded[name] = nil end
    local mod = dofile(root .. "/mods/chaos.lua")
    mod.init()
    return mod
end

local function load_hud(cfg_text)
    write_cfg("podcast_hud.cfg", cfg_text)
    local mod = dofile(root .. "/mods/podcast_hud.lua")
    mod.init()
    return mod
end

local function make_hud()
    local calls = {}
    local hud = { calls = calls }
    function hud.text(x, y, text, color, scale, outline)
        calls[#calls + 1] = { x = x, y = y, text = text, color = color, scale = scale, outline = outline }
    end
    function hud.text_width(text, scale) return #text * 8 * (scale or 2) end
    function hud.image() end
    function hud.rect() end
    function hud.outline() end
    return hud
end

local function make_ui(opts)
    opts = opts or {}
    local calls = {}
    local ui = { calls = calls }
    local function rec(kind, ...) calls[#calls + 1] = { kind = kind, ... } end
    ui.section = function(t) rec("section", t) end
    ui.hint = function(t) rec("hint", t) end
    ui.space = function(h) rec("space", h) end
    ui.label = function(t) rec("label", t) end
    ui.row = function(h, c) rec("row", h, c) end
    ui.button = function(label) rec("button", label); return opts.click and opts.click[label] == true end
    ui.button_row = function(label) rec("button_row", label); return opts.click and opts.click[label] == true end
    ui.checkbox_row = function(label, value)
        rec("checkbox_row", label, value)
        if opts.checkbox and opts.checkbox[label] ~= nil then return opts.checkbox[label] end
        return value
    end
    ui.prop_int_row = function(label, value, min, max, step)
        rec("prop_int_row", label, value)
        if opts.int and opts.int[label] ~= nil then return opts.int[label] end
        return value
    end
    ui.prop_float_row = function(label, value) return value end
    ui.slider_float_row = function(label, value) return value end
    return ui
end

-- ---- shared media status ----------------------------------------------------
reset_host()
do
    local snaps = {}
    local off = media.subscribe(function(s) snaps[#snaps + 1] = s end)
    local s = media.publish({ podcast = { playing = true, track = "Episode 1" } }, 1000)
    check(s.fresh, "published status is fresh")
    eq(s.podcast.playing, true, "podcast playing flag")
    eq(s.podcast.track, "Episode 1", "podcast track")
    eq(s.music.playing, false, "music slot untouched")
    eq(#snaps, 1, "listener called on change")
    s = media.publish({ podcast = { playing = true, track = "Episode 1" } }, 2000)
    eq(#snaps, 1, "heartbeat with same values does not notify")
    check(media.snapshot(4999, 3000).fresh, "fresh at 2999 ms")
    check(not media.snapshot(5000, 3000).fresh, "stale at 3000 ms")
    local stale = media.snapshot(5000, 3000)
    eq(stale.podcast.playing, false, "stale hides playing")
    eq(stale.podcast.track, "", "stale clears track")
    local copy = media.snapshot(2000)
    copy.podcast.track = "changed"
    eq(media.snapshot(2000).podcast.track, "Episode 1", "snapshot is a copy")
    media.publish({ music = { playing = true, track = "Theme" } }, 3000)
    eq(#snaps, 2, "music change notifies")
    media.clear("podcast", 3100)
    eq(#snaps, 3, "clear notifies")
    local both = media.snapshot(3100)
    eq(both.podcast.playing, false, "podcast cleared")
    eq(both.music.playing, true, "music kept when clearing podcast")
    media.set_podcast(true, "Again", 3200)
    media.set_music(false, "", 3200)
    check(media.snapshot(3200).podcast.playing, "set_podcast works")
    media.clear(nil, 3300)
    eq(#snaps, 6, "clear all notifies")
    eq(media.snapshot(3300).music.playing, false, "clear all hides music")
    off()
    media.publish({ podcast = { playing = true, track = "No listener" } }, 3400)
    eq(#snaps, 6, "unsubscribe stops callbacks")
    local injected = media.inject({ podcast = { playing = true, track = "Injected" } }, 3500)
    eq(injected.podcast.track, "Injected", "inject alias")
    local ok = pcall(media.clear, "bogus", 3600)
    check(not ok, "unknown slot raises")
    media.reset()
    check(not media.snapshot(0).fresh, "reset clears timestamp")
    now = 7000
    media.publish({ podcast = { playing = true, track = "Clock" } })
    check(media.snapshot().fresh, "default clock uses modloader.time_ms")
end

-- ---- effect registry manual/tick/refusal ------------------------------------
reset_host()
do
    local Effects = require("effects")
    local clock = 0
    local r = Effects.new(function() return clock end)
    local applied, cleared, ticks = 0, 0, 0
    local manual_clear = false
    r.register({
        name = "ManualEff", display = "Manual", manual = true,
        apply = function() applied = applied + 1; if clock < 0 then return false end end,
        clear = function() cleared = cleared + 1 end,
        tick = function(e, api) ticks = ticks + 1; if manual_clear then api.clear(e.name) end end,
    })
    check(r.trigger("ManualEff"), "manual effect triggers")
    check(r.is_active("ManualEff"), "manual effect active")
    eq(r.remaining_ms("ManualEff"), nil, "manual effect has no remaining timer")
    clock = 100000
    eq(r.tick(clock), 0, "manual effect does not auto-expire")
    check(r.is_active("ManualEff"), "still active")
    eq(ticks, 1, "tick callback runs while active")
    eq(r.trigger("ManualEff"), true, "manual re-trigger calls apply")
    eq(applied, 2, "apply called again")
    manual_clear = true
    eq(r.tick(clock), 0, "tick self-clear is not counted as expiry")
    check(not r.is_active("ManualEff"), "tick cleared effect")
    eq(cleared, 1, "clear callback once")
    manual_clear = false
    r.register({ name = "Refuse", apply = function() return false end, clear = function() end })
    eq(r.trigger("Refuse"), false, "apply false refuses trigger")
    check(not r.is_active("Refuse"), "refused effect inactive")
end

-- ---- Podcast HUD standalone -------------------------------------------------
reset_host()
do
    local hud_mod = load_hud("enabled=1\nfont_size=24\nx=45\ny=180\n")
    local cfg = hud_mod.config()
    eq(cfg.enabled, true, "hud config enabled")
    eq(cfg.font_size, 24, "hud config font_size")
    eq(cfg.x, 45, "hud config x")
    eq(cfg.y, 180, "hud config y")

    local hud = make_hud()
    now = 1000
    hud_mod.test_inject({ music = { playing = true, track = "Theme" }, podcast = { playing = true, track = "My Episode" } }, 1000)
    hud_mod.on_hud(hud, 1280, 720)
    eq(#hud.calls, 2, "music and podcast lines drawn")
    eq(hud.calls[1].text, "Music: Theme", "music line")
    eq(hud.calls[1].color, 0xFF96DCFF, "music color")
    eq(hud.calls[2].text, "Podcast: My Episode", "podcast line")
    eq(hud.calls[2].color, 0xFFFFC83C, "podcast color")
    eq(hud.calls[1].x, 45, "hud x")
    eq(hud.calls[1].y, 180, "first line y")
    eq(hud.calls[2].y, 210, "second line spacing (scale 2: 12*2+6)")
    eq(hud.calls[1].scale, 2, "font_size 24 -> scale 2")
    eq(hud.calls[1].outline, true, "outline on")

    -- Unknown track and podcast-only.
    hud = make_hud()
    hud_mod.test_inject({ music = { playing = false, track = "Ignored" }, podcast = { playing = true, track = "" } }, 2000)
    now = 2000
    hud_mod.on_hud(hud, 1280, 720)
    eq(#hud.calls, 1, "only podcast line")
    eq(hud.calls[1].text, "Podcast: (unknown)", "empty track placeholder")

    -- Staleness: injected at 2000, fresh through 4999, hidden at 5000.
    hud = make_hud(); now = 4999
    hud_mod.on_hud(hud, 1280, 720)
    eq(#hud.calls, 1, "fresh just before 3 s timeout")
    hud = make_hud(); now = 5000
    hud_mod.on_hud(hud, 1280, 720)
    eq(#hud.calls, 0, "stale status hides HUD")

    -- Disabled hides even fresh status; clear hides immediately.
    cfg.enabled = false
    hud_mod.test_inject({ podcast = { playing = true, track = "Hidden" } }, 6000)
    hud = make_hud(); now = 6000
    hud_mod.on_hud(hud, 1280, 720)
    eq(#hud.calls, 0, "disabled HUD draws nothing")
    cfg.enabled = true
    hud = make_hud()
    hud_mod.on_hud(hud, 1280, 720)
    eq(#hud.calls, 1, "re-enabled HUD draws fresh status")
    hud_mod.test_clear("podcast", 6100)
    hud = make_hud(); now = 6100
    hud_mod.on_hud(hud, 1280, 720)
    eq(#hud.calls, 0, "cleared status hidden")

    -- Settings page: edits persist, reset restores defaults, test clear button works.
    now = 7000
    media.inject({ podcast = { playing = true, track = "Page" } }, 7000)
    local ui = make_ui { int = { ["X position"] = 100, ["Font size"] = 36 } }
    hud_mod.page_render(ui)
    local text = read_file(tmp .. "/data/podcast_hud.cfg")
    check(text and text:find("x=100", 1, true), "page persists x")
    check(text and text:find("font_size=36", 1, true), "page persists font_size")
    check(text and text:find("y=180", 1, true), "page persists y")
    local saw_now = false
    for _, c in ipairs(ui.calls) do
        if c.kind == "label" and c[1]:find("Podcast: Page", 1, true) then saw_now = true end
    end
    check(saw_now, "page shows current status")
    hud = make_hud(); now = 7000
    hud_mod.on_hud(hud, 1280, 720)
    eq(hud.calls[1].x, 100, "page edit x applied")
    eq(hud.calls[1].scale, 3, "font_size 36 -> scale 3")
    ui = make_ui { click = { ["Reset Podcast HUD defaults"] = true } }
    hud_mod.page_render(ui)
    eq(cfg.x, 20, "reset x")
    eq(cfg.font_size, 16, "reset font_size")
    eq(cfg.y, 230, "reset y")
    ui = make_ui { click = { ["Clear test status"] = true } }
    hud_mod.page_render(ui)
    check(not hud_mod.test_snapshot(7000).podcast.playing, "clear test status button")

    -- Custom config file / sanitize.
    hud_mod = load_hud("enabled=0\nfont_size=999\nx=-5\ny=5000\n")
    cfg = hud_mod.config()
    eq(cfg.enabled, false, "disabled config parsed")
    eq(cfg.font_size, 96, "font_size clamped")
    eq(cfg.x, 0, "x clamped")
    eq(cfg.y, 4000, "y clamped")
end

-- ---- Chaos PodcastBreak -----------------------------------------------------
reset_host()
folder_entries.podcast = { "a.wav", "sub/B.Ogg", "notes.txt" }
folder_entries.jumpscares = {}
do
    local mod = load_chaos(nil)
    local E, cfg = mod.effects, mod.config()
    local e = E.get("PodcastBreak")
    check(e ~= nil, "PodcastBreak registered")
    eq(e.display, "Podcast Break", "PodcastBreak display")
    eq(e.weight, 5, "PodcastBreak default weight")
    eq(cfg.w_PodcastBreak, 5, "PodcastBreak config weight")
    check(e.manual, "PodcastBreak is manual (no auto-revert)")
    eq(cfg.cat_podcast, true, "podcast category default on")
    eq(cfg.podcast_folder, "podcast", "podcast folder default")
    eq(cfg.podcast_test_vk, 0x78, "test trigger key default F9")

    -- No clips: ready false, manual trigger refuses cleanly.
    folder_entries.podcast = {}
    check(not e.ready(), "not ready with no clips")
    eq(E.trigger("PodcastBreak"), false, "trigger refused with no clips")
    check(not E.is_active("PodcastBreak"), "stays inactive with no clips")
    check(logs_contain("no .wav/.ogg clips"), "logs missing clips")
    eq(#sound._events, 0, "no sound calls with no clips")
    check(file_calls[#file_calls] and file_calls[#file_calls].recursive == true, "folder scanned recursively")

    -- Empty folder string and bad folder name fail cleanly.
    cfg.podcast_folder = ""
    eq(E.trigger("PodcastBreak"), false, "empty folder refused")
    check(logs_contain("podcast_folder empty"), "logs empty folder")
    cfg.podcast_folder = "bad..folder"
    eq(E.trigger("PodcastBreak"), false, "bad folder refused")
    check(logs_contain("cannot list"), "logs bad folder")
    cfg.podcast_folder = "podcast"

    -- Trigger a real (stubbed) clip.
    reset_host()
    folder_entries.podcast = { "a.wav", "sub/B.Ogg", "notes.txt" }
    local mod2 = load_chaos(nil)
    local E2, cfg2 = mod2.effects, mod2.config()
    cfg2.on = false
    mod2.on_frame(0)
    check(E2.get("PodcastBreak").ready(), "ready with clips")
    check(E2.trigger("PodcastBreak"), "trigger succeeds")
    check(E2.is_active("PodcastBreak"), "active")
    eq(E2.remaining_ms("PodcastBreak"), nil, "no timer remaining")
    local load_ev, play_ev
    for _, ev in ipairs(sound._events) do if ev.op == "load" then load_ev = ev elseif ev.op == "play" then play_ev = ev end end
    check(load_ev ~= nil and play_ev ~= nil, "loaded and played")
    local path = load_ev.path
    check(path == "data/podcast/a.wav" or path == "data/podcast/sub/B.Ogg", "relative clip load path: " .. tostring(path))
    local expect_track = path:find("a%.wav$") and "a" or "B"
    eq(play_ev.vol, 1.0, "play volume")
    eq(play_ev.duck, true, "play ducks background audio")
    local id = play_ev and sound._next_id
    local voice = sound._voices[id]
    check(voice and voice.playing and voice.duck, "ducking voice active")
    local snap = media.snapshot(0)
    eq(snap.podcast.playing, true, "status shows podcast")
    eq(snap.podcast.track, expect_track, "status shows track stem")
    check(logs_contain("PodcastBreak playing " .. expect_track), "logs playback")

    -- Chaos HUD lists the manual effect without crashing on remaining_ms=nil.
    local hud = make_hud()
    mod2.on_hud(hud, 1280, 720)
    local found = false
    for _, c in ipairs(hud.calls) do if c.text == "Podcast Break" then found = true end end
    check(found, "chaos HUD draws Podcast Break without seconds")

    -- Heartbeat keeps status fresh while active.
    now = 2500
    mod2.on_frame(0)
    check(media.snapshot(5000).fresh, "heartbeat refreshes status age")
    check(media.snapshot(5000).podcast.playing, "heartbeat keeps slot playing")
    check(not media.snapshot(5500).fresh, "stale after 3 s without heartbeat")

    -- Re-trigger ignored while active (no second playback).
    local plays = 0
    for _, ev in ipairs(sound._events) do if ev.op == "play" then plays = plays + 1 end end
    eq(E2.trigger("PodcastBreak"), false, "re-trigger ignored")
    local plays2 = 0
    for _, ev in ipairs(sound._events) do if ev.op == "play" then plays2 = plays2 + 1 end end
    eq(plays2, plays, "no second play on re-trigger")
    check(logs_contain("already active"), "logs ignored re-trigger")

    -- Clip finishes -> effect self-clears, releases the cached sound and clears status.
    sound._voices[id].playing = false
    local before = #sound._events
    mod2.on_frame(0)
    check(not E2.is_active("PodcastBreak"), "finished clip self-clears")
    check(not media.snapshot(now).podcast.playing, "finished clip clears status")
    check(logs_contain("PodcastBreak finished"), "logs self-clear")
    local stopped, released = false, false
    for i = before + 1, #sound._events do
        if sound._events[i].op == "stop" then stopped = true end
        if sound._events[i].op == "release" then released = true end
    end
    check(released, "finished clip releases handle")
    -- stop is harmless when already finished (may or may not be sent, but cleanup tries).

    -- External clear stops playback and clears status.
    check(E2.trigger("PodcastBreak"), "second trigger succeeds")
    local play2 = nil
    for i = #sound._events, 1, -1 do if sound._events[i].op == "play" then play2 = sound._events[i]; break end end
    local id2 = sound._next_id
    check(play2 and sound._voices[id2].playing, "second clip playing")
    eq(E2.clear("PodcastBreak"), true, "clear active effect")
    check(not E2.is_active("PodcastBreak"), "cleared inactive")
    check(not sound._voices[id2].playing, "clear stops voice")
    check(not media.snapshot(now).podcast.playing, "clear hides status")
    check(next(sound._sounds) == nil, "clear releases sound cache")

    -- Level change handler clears and stops the podcast.
    check(E2.trigger("PodcastBreak"), "third trigger succeeds")
    check(E2.is_active("PodcastBreak"), "third trigger active")
    fire_event("file_open", "C:/TFB/Content/Streams/win/Waterhole.bld")
    check(not E2.is_active("PodcastBreak"), "level change clears effect")
    check(not media.snapshot(now).podcast.playing, "level change hides status")
    check(next(sound._sounds) == nil, "level change releases sound")

    -- Unload clears too.
    check(E2.trigger("PodcastBreak"), "fourth trigger succeeds")
    mod2.on_unload()
    check(not E2.is_active("PodcastBreak"), "unload clears effect")
    check(not media.snapshot(now).podcast.playing, "unload hides status")
end

-- ---- folder normalization, corrupt clip fallback, busy/failed playback ----
reset_host()
folder_entries.podcast = { "bad.wav", "good.wav" }
do
    local mod = load_chaos("podcast_folder=podcast/\nw_PodcastBreak=7\n")
    local E, cfg = mod.effects, mod.config()
    cfg.on = false
    mod.on_frame(0)
    eq(E.get("PodcastBreak").weight, 7, "configured weight reaches descriptor")
    sound._fail_first = true
    check(E.trigger("PodcastBreak"), "corrupt clip falls back to a playable clip")
    local loads = {}
    for _, ev in ipairs(sound._events) do if ev.op == "load" then loads[#loads + 1] = ev.path end end
    eq(#loads, 2, "first unreadable clip attempted, then fallback")
    check(loads[1] ~= loads[2], "fallback picked a different clip")
    check(loads[2] == "data/podcast/bad.wav" or loads[2] == "data/podcast/good.wav", "fallback clip path")
    check(logs_contain("cannot read " .. loads[1]), "logs unreadable clip")
    E.clear_all()

    -- All clips fail to decode -> clean refusal.
    reset_sound(); sound._fail_paths["data/podcast/bad.wav"] = true; sound._fail_paths["data/podcast/good.wav"] = true
    eq(E.trigger("PodcastBreak"), false, "all clips corrupt -> refusal")
    check(not E.is_active("PodcastBreak"), "inactive after all corrupt")
    check(logs_contain("no playable clip found"), "logs no playable clip")

    -- Voice pool full / play refused -> release and clean refusal.
    reset_sound()
    sound._fail_play = true
    eq(E.trigger("PodcastBreak"), false, "play failure -> refusal")
    check(not E.is_active("PodcastBreak"), "inactive after play failure")
    check(next(sound._sounds) == nil, "failed playback releases loaded handle")
    sound._fail_play = false

    -- Absolute folder config.
    reset_host()
    local abs = tmp .. "/podcasts"
    folder_entries[abs] = { "episode.wav" }
    folder_entries.podcast = {}
    local mod2 = load_chaos("podcast_folder=" .. abs .. "\n")
    local cfg2 = mod2.config(); cfg2.on = false; mod2.on_frame(0)
    check(mod2.effects.trigger("PodcastBreak"), "absolute folder trigger")
    local abs_load = nil
    for i = #sound._events, 1, -1 do if sound._events[i].op == "load" then abs_load = sound._events[i].path; break end end
    eq(abs_load, abs .. "/episode.wav", "absolute clip path")
    eq(media.snapshot(now).podcast.track, "episode", "absolute clip track")
    mod2.effects.clear_all()
end

-- ---- hotkey edge trigger and config disable --------------------------------
reset_host()
folder_entries.podcast = { "clip.wav" }
do
    local mod = load_chaos(nil)
    local E, cfg = mod.effects, mod.config()
    cfg.on = false
    mod.on_frame(0)
    keys[0x78] = true
    mod.on_frame(0)
    check(E.is_active("PodcastBreak"), "F9 test key triggers in play")
    E.clear("PodcastBreak")
    local plays = 0
    for _, ev in ipairs(sound._events) do if ev.op == "play" then plays = plays + 1 end end
    mod.on_frame(0)          -- still held: no retrigger
    check(not E.is_active("PodcastBreak"), "held key does not retrigger")
    keys[0x78] = false
    mod.on_frame(0)
    keys[0x78] = true
    mod.on_frame(0)
    check(E.is_active("PodcastBreak"), "released and pressed again triggers")
    E.clear("PodcastBreak")

    -- Not in play: no trigger.
    play = false
    keys[0x78] = false; mod.on_frame(0); keys[0x78] = true; mod.on_frame(0)
    check(not E.is_active("PodcastBreak"), "test key ignored outside play")
    play = true
    keys[0x78] = false; mod.on_frame(0)

    -- Config 0 disables the key.
    cfg.podcast_test_vk = 0
    keys[0x78] = true; mod.on_frame(0)
    check(not E.is_active("PodcastBreak"), "VK 0 disables test key")
    keys[0x78] = false; mod.on_frame(0)

    -- Page renders podcast options without error.
    cfg.podcast_test_vk = 0x78
    local ui = make_ui()
    mod.page_render(ui)
    local saw_folder, saw_key = false, false
    for _, c in ipairs(ui.calls) do
        if c.kind == "hint" and tostring(c[1]):find("Clips:", 1, true) then saw_folder = true end
        if c.kind == "prop_int_row" and c[1]:find("Test trigger key", 1, true) then saw_key = true end
    end
    check(saw_folder, "page shows podcast clip hint")
    check(saw_key, "page shows test trigger key option")
end

-- ---- media status callbacks + HUD fed by PodcastBreak ----------------------
reset_host()
folder_entries.podcast = { "episode.wav" }
do
    local mod = load_chaos(nil)
    local hud_mod = load_hud(nil)
    local E, cfg = mod.effects, mod.config()
    cfg.on = false
    mod.on_frame(0)
    local snapshots = {}
    local off = media.subscribe(function(s) snapshots[#snapshots + 1] = s end)
    eq(E.trigger("PodcastBreak"), true, "integration trigger")
    eq(#snapshots, 1, "start status callback")
    eq(snapshots[1].podcast.playing, true, "callback playing true")
    eq(snapshots[1].podcast.track, "episode", "callback track")
    local hud = make_hud(); now = 0
    mod.on_frame(0)
    hud_mod.on_hud(hud, 1280, 720)
    eq(#hud.calls, 1, "HUD line from PodcastBreak")
    eq(hud.calls[1].text, "Podcast: episode", "HUD feed from chaos")
    eq(hud.calls[1].x, 20, "HUD default x")
    eq(hud.calls[1].y, 230, "HUD default y")
    eq(hud.calls[1].color, 0xFFFFC83C, "podcast color")
    eq(hud.calls[1].scale, 1, "font_size 16 -> scale 1")
    now = 1000
    mod.on_frame(0)                   -- heartbeat
    now = 3999
    hud = make_hud()
    hud_mod.on_hud(hud, 1280, 720)
    eq(#hud.calls, 1, "HUD still visible with heartbeat age 2999")
    -- Finish clip.
    local id = nil
    for _, ev in ipairs(sound._events) do if ev.op == "play" then id = sound._next_id end end
    sound._voices[id].playing = false
    now = 4000
    mod.on_frame(0)
    check(not E.is_active("PodcastBreak"), "integration finish clears")
    eq(#snapshots, 2, "finish status callback")
    eq(snapshots[2].podcast.playing, false, "callback playing false on finish")
    hud = make_hud()
    hud_mod.on_hud(hud, 1280, 720)
    eq(#hud.calls, 0, "HUD hides after finish")
    off()
end

os.execute("rm -rf '" .. tmp .. "'")
if failures > 0 then
    io.stderr:write(failures .. " podcast/HUD check(s) failed\n")
    os.exit(1)
end
print("podcast and HUD checks passed")
