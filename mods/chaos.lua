-- Chaos Mode: every few seconds something happens to the picture, the controls or the world, for a while. Only while a level is played:
-- in menus, pauses and scenes the clock stands still, the picture is normal and the buttons do what they should.
-- After mad2chaosmod, mad2graphicseffectmod, mad2inputeffectsmod, mad2gameeffectsmod and mad2effectshud (Input Chaos and Game Effects until
-- 1.0 beta 2 rc6). Every effect is one entry below: fx(e, t) returns a picture filter (table fx, docs/MODS.md), pad(e) what happens to the
-- controller (input.add_override), start(e) and stop(e) do anything else, ready() says whether it can happen now.
local mod = { id = "chaos", name = "Chaos Mode", version = "1.0" }
local Effects, settings, world, media = require("effects"), require("settings"), require("world_effects"), require("media_status")
local ChallengeMgr = require("challenges")

local S = { clock = 0, was = 0, wait = nil, play = false, status = "off", pics = {}, names = {}, wavs = {}, any = {}, nth = 0, podcast_key_was = false }
local effects = Effects.new(function() return S.clock end)
local list = {}
local cfg
local B = input.buttons
local pi, sin, cos, rnd = math.pi, math.sin, math.cos, math.random

local function between(a, b) return a + (b - a) * rnd() end
local function sign() return rnd(2) == 1 and 1 or -1 end
local function one(t) return t[rnd(#t)] end
local function clampint(v, lo, hi)
    v = math.floor(tonumber(v) or lo)
    if v < lo then return lo end
    if v > hi then return hi end
    return v
end

local CATEGORIES = {
    { key = "picture", title = "Picture" }, { key = "controls", title = "Controls" }, { key = "world", title = "World" },
    { key = "shuffle", title = "Shuffles" }, { key = "scare", title = "Jumpscares" },
    { key = "podcast", title = "Podcast" },
    { key = "challenges", title = "Challenges" },
}
local function add(cat, name, display, e)
    e.cat, e.name, e.display, e.weight = cat, name, display, e.weight or 10
    e.min_ms, e.max_ms = e.min_ms or 8000, e.max_ms or 20000
    list[#list + 1] = e
end

-- Stable external/source effect IDs for items whose recomp canonical or display name differs (mad2twitchcontrols mappings).
local SOURCE_ALIASES = {
    Invert = { "InvertColors" }, NoColor = { "EliminateChannel" }, Pixels = { "Pixelate" },
    Mirror = { "InvertX" }, UpsideDown = { "InvertY" }, Split = { "SplitChannels" },
    MixColors = { "MixupRgb" }, Tunnel = { "Vignette" }, Waves = { "SineDisplace" },
    Thermal = { "ThermalInversion" }, InsideOut = { "InvertedCulling" }, Lines = { "CRTScanlines" },
    Double = { "DoubleVision" }, Tiles = { "TextureTileGrid" },
}

-- Picture ---------------------------------------------------------------------------------------------------------------------------------
-- view: angle, size, moved x and y, stretched x and y, 1 = black around it (0 = mirrored)
local function view(a, z, x, y, w, h, black) return { "view", a or 0, z or 1, x or 0, y or 0, w or 1, h or 1, black or 0 } end
local function picture(name, display, fx, start) add("picture", name, display, { fx = fx, start = start }) end

picture("Invert", "Negative", function() return { "invert", 1 } end)
picture("Rotate", "Spinning", function(e, t) return view(e.v * t, 1, 0, 0, 1, 1, 1) end, function(e) e.v = math.rad(between(20, 90)) * sign() end)
picture("Zoom", "Closer and Closer", function(e, t) return view(0, math.min(4, 1 + e.v * t)) end, function(e) e.v = between(.15, .5) end)
picture("Pulse", "Heartbeat", function(e, t) return view(0, 1.15 + e.v * sin(2 * pi * e.f * t)) end, function(e) e.v, e.f = between(.1, .3), between(.3, 1) end)
picture("NoColor", "One Color Missing", function(e) return { "tint", e.c[1], e.c[2], e.c[3], 1, 0, 0, 0, 1 } end, function(e, api)
    local k = rnd(3); e.c = { k == 1 and 0 or 1, k == 2 and 0 or 1, k == 3 and 0 or 1 }; api.set_display(e.name, "No " .. ({ "Red", "Green", "Blue" })[k]) end)
picture("Pixels", "Big Pixels", function(e) return { "pixels", e.v } end, function(e) e.v = rnd(8, 18) end)
picture("Mirror", "Mirrored Picture", function() return view(0, 1, 0, 0, -1, 1) end)
picture("UpsideDown", "Upside Down", function() return view(0, 1, 0, 0, 1, -1) end)
picture("Split", "Split Colors", function(e) return { "split", table.unpack(e.v) } end, function(e) e.v = {}; for i = 1, 6 do e.v[i] = between(12, 30) * sign() end end)
picture("DeepFry", "Deep Fried", function() return { "tint", 1, .5, .13, 1.45, 0, 0, 0, 1 } end)
picture("Gameboy", "Four Shades of Green", function() return { { "tint", .5, .7, .1, 1, .06, .12, .05, 0 }, { "steps", 5 }, { "pixels", 4 } } end)
picture("MixColors", "Mixed Up Colors", function(e) return { "mix", e.v[1], e.v[2], e.v[3], 0, e.v[4], e.v[5], e.v[6] } end, function(e)
    e.v = one { { 0, 1, 0, 1, 0, 0 }, { 0, 0, 1, 0, 1, 0 }, { 1, 0, 0, 0, 0, 1 }, { 0, 1, 0, 0, 0, 1 }, { 0, 0, 1, 1, 0, 0 } } end)
picture("Tunnel", "Tunnel Vision", function(_, t) return { "vignette", 1, .12 + .1 * sin(t * 1.7) } end)
picture("Waves", "Under Water", function(e, t) return { "waves", .018, 14, t * 3 } end)
picture("Melt", "Melting", function(_, t) return { "melt", t } end)
picture("Kaleidoscope", "Kaleidoscope", function(_, t) return { "kaleidoscope", .15 * t } end)
picture("Echo", "Ghosts", function() return { "echo", .14 } end)
picture("LowFps", "Low Framerate", function(e, t) if t < e.due then return { "hold" } end; e.due = t + 1 / e.v; return nil end, function(e, api)
    e.v, e.due = one { 1, 2, 3, 5, 8, 10, 15 }, 0; api.set_display(e.name, string.format("Low Framerate (%d FPS)", e.v)) end)
picture("Thermal", "Heat Camera", function(_, t) local k = math.floor(t / 3) % 3; return { { "invert", 1 }, { "tint", k == 0 and 1.2 or .1, k == 1 and 1.2 or .1, k == 2 and 1.2 or .1, 1, 0, 0, 0, 0 } } end)
picture("Lines", "Old Television", function(_, t) return { { "split", 3, 0, 0, 0, -3, 0 }, { "lines", .5 * t, 135, .5 }, { "vignette", .5, .6 } } end)
picture("Double", "Seeing Double", function(_, t) return { "twice", .03 + .02 * sin(t), .015 * cos(.7 * t), .5 } end)
picture("DutchRoll", "Seasick", function(e, t) local a = e.a * sin(2 * pi * e.f * t); return view(a, 1 + .55 * math.abs(sin(a))) end, function(e) e.a, e.f = math.rad(between(25, 35)), between(.15, .35) end)
picture("Tiles", "Tiles", function(e) return { "tiles", e.v } end, function(e, api) e.v = rnd(2, 4); api.set_display(e.name, string.format("%dx%d Tiles", e.v, e.v)) end)
picture("Letterbox", "Widescreen", function(e, t) return { "bars", e.v * math.min(1, t * 1.5) } end, function(e) e.v = between(.22, .34) end)
picture("Phone", "Phone Video", function(_, t) return { "bars", 0, .34 * math.min(1, t * 1.5) } end)
picture("ColorShift", "Color Shift", function(_, t) return { "tint", 1, 1, 1, 1, .28 * sin(t), .28 * sin(t + 2.1), .28 * sin(t + 4.2), 1 } end)
picture("Eyelids", "Sleepy", function(e, t)
    if t > e.at + .5 then e.at = t + between(1.2, 3.5) end
    return { "eyelids", math.min(1, .75 + .1 * sin(t)) * math.min(1, math.abs(t - e.at - .2) / .22) } end, function(e) e.at = 1 end)
picture("Tiny", "Tiny Screen", function(_, t) return { "small", .3 + .25 * sin(t * .5), .3 + .25 * cos(t * .37), .4, .4, 0 } end)
picture("PictureInPicture", "Picture in Picture", function(e, t) return { "small", e.x, e.y, .34, .34, 1 } end, function(e) e.x, e.y = one { .03, .63 }, one { .03, .63 } end)
picture("Stretch", "Wrong Aspect", function(e) return view(0, 1, 0, 0, e.v and 2 or 1, e.v and 1 or 2) end, function(e) e.v = rnd(2) == 1 end)
picture("Lens", "Fish Eye", function(e) return { "lens", e.v } end, function(e, api) e.v = one { 1.5, -1.6 }; api.set_display(e.name, e.v > 0 and "Fish Eye" or "Dented") end)
picture("Sketch", "Drawn on Paper", function(e) return { "sketch", e.v } end, function(e) e.v = rnd(0, 1) end)
picture("Grey", "Silent Movie", function(_, t) return { { "tint", 1, .93, .8, 1.05 + .05 * sin(t * 31), 0, 0, 0, 0 }, { "vignette", .8, .5 } } end)
picture("Dark", "Lights Out", function(_, t) return { { "tint", .5, .5, .55, .55, 0, 0, 0, .6 }, { "vignette", 1, .1 } } end)
picture("Chop", "Cut in Half", function(e, t) return { "chop", .28 * sin(2 * pi * t / e.v) } end, function(e) e.v = between(4, 9) end)
picture("Whirl", "Down the Drain", function(e, t) return { "whirl", e.v * sin(t * .6), 1.7 } end, function(e) e.v = between(3, 6) * sign() end)
picture("InsideOut", "Inside-Out World", function() return { "inside_out" } end)
picture("Shake", "Earthquake", function() return view(0, 1.05, between(-.018, .018), between(-.018, .018)) end)

-- Controls --------------------------------------------------------------------------------------------------------------------------------
local function controls(name, display, start, more)
    local e = { min_ms = 10000, max_ms = 20000, start = start }
    for k, v in pairs(more or {}) do e[k] = v end
    add("controls", name, display, e)
end
local NAMES = { { "A", B.A }, { "B", B.B }, { "X", B.X }, { "Y", B.Y }, { "LB", B.LB }, { "Start", B.START } }
local function dealt(t) local r = {}; for i, v in ipairs(t) do r[i] = v end; for i = #r, 2, -1 do local j = rnd(i); r[i], r[j] = r[j], r[i] end; return r end

controls("Reversed", "Reversed Controls", function(e, api)
    local options = {
        { cfg.rev_lx ~= false, "invert_lx", "left X" },
        { cfg.rev_ly ~= false, "invert_ly", "left Y" },
        { cfg.rev_rx ~= false, "invert_rx", "right X" },
        { cfg.rev_ry ~= false, "invert_ry", "right Y" },
    }
    local eligible = {}
    for _, o in ipairs(options) do if o[1] then eligible[#eligible + 1] = o end end
    local count = #eligible >= 2 and rnd(1, 2) or (#eligible > 0 and 1 or 0)
    local pad, labels = {}, {}
    for i = 1, count do
        local j = rnd(i, #eligible)
        eligible[i], eligible[j] = eligible[j], eligible[i]
        local o = eligible[i]
        pad[o[2]] = true
        labels[i] = o[3]
    end
    e.pad = pad
    api.set_display(e.name, "Reversed Controls (" .. (#labels > 0 and table.concat(labels, ", ") or "none") .. ")")
end, { aliases = { "JoystickReversal" }, duration_keys = { "rev_min_ms", "rev_max_ms" } })
controls("StickLimit", "Limited Stick Range", function(e)
    local lo = clampint(cfg.stick_min_percent, 0, 100)
    local hi = clampint(cfg.stick_max_percent, lo, 100)
    local scale = rnd(lo, hi) / 100
    local pad = {}
    if cfg.stick_l ~= false then pad.scale_l = scale end
    if cfg.stick_r ~= false then pad.scale_r = scale end
    e.pad = pad
end, { aliases = { "StickPercentLimit" }, duration_keys = { "stick_min_ms", "stick_max_ms" } })
controls("ButtonSwap", "Swapped Buttons", function(e, api)
    local d, map, text = dealt(NAMES), {}, {}
    if rnd(3) == 3 then          -- a round of three
        for i = 1, 3 do map[d[i][2]] = d[i % 3 + 1][2]; text[i] = d[i][1] end
        api.set_display(e.name, "Buttons: " .. table.concat(text, " > ") .. " > " .. text[1])
    else
        for i = 1, rnd(2) do local a, b = d[2 * i - 1], d[2 * i]; map[a[2]], map[b[2]] = b[2], a[2]; text[i] = a[1] .. " and " .. b[1] end
        api.set_display(e.name, "Swapped: " .. table.concat(text, ", "))
    end
    e.pad = { map_buttons = map } end)
controls("SwapAB", "Swapped A/B", function(e) e.pad = { swap_ab = true } end, { duration_keys = { "swap_ab_min_ms", "swap_ab_max_ms" } })
controls("SwapXY", "Swapped X/Y", function(e) e.pad = { swap_xy = true } end, { duration_keys = { "swap_xy_min_ms", "swap_xy_max_ms" } })
controls("SwapDpad", "D-Pad and Buttons Swapped", function(e)
    e.pad = { map_buttons = { [B.A] = B.DPAD_DOWN, [B.DPAD_DOWN] = B.A, [B.B] = B.DPAD_RIGHT, [B.DPAD_RIGHT] = B.B, [B.X] = B.DPAD_LEFT, [B.DPAD_LEFT] = B.X, [B.Y] = B.DPAD_UP, [B.DPAD_UP] = B.Y } } end)
controls("SwapSticks", "Swapped Sticks", function(e) e.pad = { swap_sticks = true } end)
controls("StickDrift", "Stick Drift", function(e) local a, v = between(0, 2 * pi), between(.2, .6) * 32767; e.pad = { bias_lx = math.floor(cos(a) * v), bias_ly = math.floor(sin(a) * v) } end)
controls("Jitter", "Shaky Hands", function(e) e.pad = { bias_lx = 1 } end, { every = function(e)
    e.pad = { bias_lx = rnd(-9000, 9000), bias_ly = rnd(-9000, 9000), bias_rx = rnd(-5000, 5000), bias_ry = rnd(-5000, 5000) }; return true end })
controls("NoDirection", "Disabled Stick Direction", function(e, api)
    local K = input.blocks
    local sticks = {
        { "left", { { K.LEFT_UP, "up" }, { K.LEFT_DOWN, "down" }, { K.LEFT_LEFT, "left" }, { K.LEFT_RIGHT, "right" } } },
        { "right", { { K.RIGHT_UP, "up" }, { K.RIGHT_DOWN, "down" }, { K.RIGHT_LEFT, "left" }, { K.RIGHT_RIGHT, "right" } } },
    }
    local s, d = rnd(2), rnd(4)
    local pick = sticks[s][2][d]
    e.pad = { block_stick_directions = pick[1] }
    api.set_display(e.name, "Disabled Stick Direction (" .. sticks[s][1] .. " stick, " .. pick[2] .. ")")
end, { aliases = { "StickDirectionDisable" }, duration_keys = { "stick_disable_duration_ms", "stick_disable_duration_ms" } })
controls("AxisLock", "On Rails", function(e, api)
    local K, k = input.blocks, rnd(2)
    e.pad = { block_stick_directions = k == 1 and K.LEFT_UP | K.LEFT_DOWN or K.LEFT_LEFT | K.LEFT_RIGHT }
    api.set_display(e.name, k == 1 and "On Rails: Only Sideways" or "On Rails: Only Up and Down") end)
controls("EightWays", "Eight Ways, Full Speed", function(e) e.pad = { snap_sticks = true } end)
controls("Lag", "Input Lag", function(e, api) local v = rnd(3, 8) * 100; e.pad = { lag_ms = v }; api.set_display(e.name, string.format("Input Lag (%d ms)", v)) end)
controls("ButtonInvert", "Inverted Button", function(e, api) local b = NAMES[rnd(5)]; e.pad = { invert_buttons = b[2] }; api.set_display(e.name, "Inverted Button: " .. b[1]) end)
controls("Phantom", "Phantom Presses", function(e, api) local b = NAMES[rnd(5)]; e.b, e.next, e.pad = b[2], S.clock + 1000, nil; api.set_display(e.name, "Phantom Presses: " .. b[1]) end,
    { max_ms = 30000, every = function(e)
        if e.off and S.clock >= e.off then e.off, e.pad, e.next = nil, nil, S.clock + rnd(700, 4000); return true end
        if not e.off and S.clock >= e.next then e.off, e.pad = S.clock + 150, { force_hold_buttons = e.b }; return true end end })

local function press_interval(e)
    local lo = clampint(cfg[e.interval_min_key], 100, 3600000)
    local hi = clampint(cfg[e.interval_max_key], lo, 3600000)
    return rnd(lo, hi)
end
local function periodic_press(name, display, button, min_key, max_key, duration_key)
    controls(name, display, function(e)
        e.pulse_until, e.pad = nil, nil
        e.next_due = S.clock + press_interval(e)
    end, {
        button = button, interval_min_key = min_key, interval_max_key = max_key,
        duration_keys = { duration_key, duration_key },
        every = function(e)
            if e.pulse_until then
                if S.clock >= e.pulse_until then
                    e.pulse_until, e.pad = nil, nil
                    e.next_due = S.clock + press_interval(e)
                    return true
                end
                return false
            end
            if e.next_due == nil then e.next_due = S.clock + press_interval(e) end
            if S.clock >= e.next_due then
                e.pulse_until, e.pad = S.clock + 150, { force_hold_buttons = e.button }
                return true
            end
            return false
        end,
        stop = function(e) e.pulse_until, e.pad, e.next_due = nil, nil, nil end,
    })
end
periodic_press("RandomPressStart", "Phantom Start Presses", B.START, "press_start_min_ms", "press_start_max_ms", "press_start_duration_ms")
periodic_press("RandomPressA", "Phantom A Presses", B.A, "press_a_min_ms", "press_a_max_ms", "press_a_duration_ms")
periodic_press("RandomPressB", "Phantom B Presses", B.B, "press_b_min_ms", "press_b_max_ms", "press_b_duration_ms")
periodic_press("PressY", "Phantom Y Presses", B.Y, "press_y_interval_ms", "press_y_interval_ms", "press_y_duration_ms")
periodic_press("PressX", "Phantom X Presses", B.X, "press_x_min_ms", "press_x_max_ms", "press_x_duration_ms")

-- World -----------------------------------------------------------------------------------------------------------------------------------
add("world", "SlowMotion", "Slow Motion", { start = function() S.scale = .5 end, stop = function() S.scale = 1 end, min_ms = 6000, max_ms = 12000 })
add("world", "FastForward", "Fast Forward", { start = function() S.scale = 1.7 end, stop = function() S.scale = 1 end, min_ms = 10000 })
add("world", "Teleport", "Teleported", { start = function() world.teleport() end, ready = world.teleport_ready, show = 3000, weight = 6 })
add("world", "Mangoes", "Another Number of Mangoes", { start = function() world.mangoes() end, ready = world.mangoes_ready, show = 3000, weight = 6 })
add("world", "Objects", "Things Changed Places", { start = function() modloader.shuffle_objects() end, show = 3000, weight = 4 })

-- Shuffles: done by the shuffle mods. One that is switched on deals anew, for good; without it a copy of it works for the time of the effect ----
local own = {}
local function shuffle(name, display, key, file)
    add("shuffle", name, display, { min_ms = 15000, max_ms = 30000, weight = 6, start = function(e)
        local d = Effects.dealers[key]
        if d and d.ready() then d.deal(); return end
        if not d and own[key] == nil then
            local ok, m = pcall(dofile, (modloader.data_path(""):gsub("data[/\\]*$", "")) .. file)
            own[key] = ok and type(m) == "table" and m or false
            if own[key] then m.init(); m.hosted() else log("Chaos Mode: " .. file .. " is not there") end
            d = Effects.dealers[key]
        end
        if d then e.with = d.mod; d.mod.for_a_while(true) end
    end, stop = function(e) if e.with then e.with.for_a_while(false); e.with = nil end end })
end
-- Cheats: some are switched on, some of the player's own off. Only lent (cheatvars.lend): nothing is unlocked or saved.
local CHEATS = {          -- variable, name, whose (nil = everybody's), not together with
    { "Cheat_CoinMagnet", "Coin Magnet", nil, "Cheat_CoinRepulser" }, { "Cheat_CoinRepulser", "Coin Repulser", nil, "Cheat_CoinMagnet" },
    { "Cheat_MonkeyMagnet", "Monkey Magnet", nil, "Cheat_MonkeyRepulser" }, { "Cheat_MonkeyRepulser", "Monkey Repulser", nil, "Cheat_MonkeyMagnet" },
    { "Cheat_FruitMagnet", "Fruit Magnet", nil, "Cheat_FruitRepulser" }, { "Cheat_FruitRepulser", "Fruit Repulser", nil, "Cheat_FruitMagnet" },
    { "Cheat_MirrorMode", "Mirror Mode" }, { "Cheat_Debug_Upwarp", "Upwarp" }, { "DF_Giant_Frogs", "Giant Frogs" },
    { "DF_Invincible_Alex", "Alex Invulnerable", "Alex" }, { "DF_Alex_Fast_Mango", "Fast Mangoes", "Alex" }, { "Cheat_GiantMangoes", "Super Mangoes", "Alex" },
    { "Cheat_Penguin_Mangoes", "Penguin Projectiles", "Alex", "Cheat_MortMangoes" }, { "Cheat_MortMangoes", "Mort Projectiles", "Alex", "Cheat_Penguin_Mangoes" }, { "Cheat_Mad1Moves_Alex", "First Game Alex", "Alex" }, { "Cheat_AlexClaws", "Alex's Claws", "Alex" },
    { "DF_Invincible_Marty", "Marty Invulnerable", "Marty" }, { "Cheat_Marty_SprintJuice", "Infinite Sprint", "Marty" }, { "Cheat_MartyKick", "Marty's Kick", "Marty" }, { "Cheat_Mad1Moves_Marty", "First Game Marty", "Marty" },
    { "DF_Invincible_Gloria", "Gloria Invulnerable", "Gloria" }, { "DF_Gloria_Pepper_Charge", "Pepper at Will", "Gloria" }, { "DF_Gloria_swims_backwards", "Swim Backwards", "Gloria" },
    { "DF_Gloria_Buttbounce", "Super Butt Bounce", "Gloria" }, { "Cheat_Mad1Moves_Gloria", "First Game Gloria", "Gloria" }, { "Cheat_Mad1Moves_Melman", "First Game Melman", "Melman" },
    { "DF_Invincible_Melman", "Melman Invulnerable", "Melman" }, { "DF_Invincible_Mort", "Mort Invulnerable", "Mort" },
    { "Cheat_UnlimitedMangoes", "Unlimited Mangoes", "Alex" },
}
local function cheats_now()          -- those that can be told here, by chance in order: off ones, on ones
    local who, off, on = cheatvars.who(), {}, {}
    for _, c in ipairs(dealt(CHEATS)) do
        local v = cheatvars.state(c[1])
        if v and v <= 2 and (not c[3] or who:find(c[3], 1, true)) then local t = v == 2 and on or off; t[#t + 1] = c end
    end
    return off, on
end
add("shuffle", "Cheats", "Cheat Shuffle", { min_ms = 15000, max_ms = 30000, weight = 8, ready = function() return #cheats_now() >= 3 end, start = function(e, api)
    local off, on = cheats_now(); local lend, text, n, most = {}, {}, 0, rnd(2, 3)
    local kept = {}
    for i, c in ipairs(on) do if i <= 2 and rnd(2) == 1 then lend[c[1]] = false; text[#text + 1] = "no " .. c[2] else kept[c[1]] = true end end
    for _, c in ipairs(off) do
        if n < most and not (c[4] and (lend[c[4]] or kept[c[4]])) then lend[c[1]] = true; n = n + 1; table.insert(text, n, c[2]) end
    end
    cheatvars.lend(lend); api.set_display(e.name, "Cheats: " .. table.concat(text, ", ")) end, stop = function() cheatvars.lend() end })
shuffle("Textures", "New Textures", "textures", "texture_shuffle.lua")
shuffle("Texts", "New Texts and Sounds", "texts", "text_sound_shuffle.lua")

-- Jumpscares: pictures of your own from mods/data/jumpscares (.bmp) -------------------------------------------------------------------------
add("scare", "Jumpscare", "!", { start = function(e) e.pic = one(S.pics); local w = S.wavs[e.pic] or #S.any > 0 and one(S.any); if w then sound.play(w) end end, stop = function(e) e.pic = nil end, ready = function() return #S.pics > 0 end, min_ms = 500, max_ms = 1500, weight = 8 })

-- Podcast: a spoken clip of your own from mods/data/podcast (.wav 8/16-bit PCM or .ogg Vorbis, subfolders too), ducks the
-- game's audio and stops by itself when the clip ends. No clips are bundled; without one nothing happens and the reason is logged.
local podcast = { id = nil, handle = nil, track = nil }
local podcast_status = { folder = nil, count = 0, error = nil }
local function is_abs_path(p) return p:sub(1, 1) == "/" or p:match("^%a:[/\\]") ~= nil end
local function podcast_folder()
    if type(cfg.podcast_folder) ~= "string" then return nil end
    local folder = cfg.podcast_folder:match("^%s*(.-)%s*$"):gsub("\\", "/"):gsub("/+$", "")
    if folder == "" then return nil end
    return folder
end
local function scan_podcast()
    local folder = podcast_folder()
    if not folder then podcast_status.folder, podcast_status.count, podcast_status.error = nil, 0, nil; return {}, nil end
    local ok, files = pcall(modloader.files, folder, true)
    if not ok then
        podcast_status.folder, podcast_status.count, podcast_status.error = folder, 0, tostring(files)
        log("Chaos Mode: PodcastBreak: cannot list " .. folder .. ": " .. tostring(files)); return {}, folder
    end
    local out = {}
    for _, name in ipairs(type(files) == "table" and files or {}) do
        if type(name) == "string" then
            local ext = name:match("%.([%w]+)$")
            if ext and (ext:lower() == "wav" or ext:lower() == "ogg") then out[#out + 1] = name end
        end
    end
    table.sort(out)
    podcast_status.folder, podcast_status.count, podcast_status.error = folder, #out, nil
    return out, folder
end
local function podcast_load_path(rel)
    local folder = podcast_folder()
    if not folder then return nil end
    if is_abs_path(folder) then return folder .. "/" .. rel end
    return "data/" .. folder .. "/" .. rel          -- sound.load resolves against the mods directory
end
local function podcast_track_name(rel)
    local base = rel:match("([^/\\]+)$") or rel
    return base:gsub("%.[%w]+$", "")
end
local function podcast_cleanup()
    local id, h = podcast.id, podcast.handle
    podcast.id, podcast.handle, podcast.track = nil, nil, nil
    if id then pcall(sound.stop, id) end
    if h then pcall(sound.release, h) end
    media.clear("podcast")
end
add("podcast", "PodcastBreak", "Podcast Break", {
    weight = 5, manual = true,
    ready = function() local files = scan_podcast(); return #files > 0 end,
    start = function(e, api)
        if api.is_active(e.name) then log("Chaos Mode: PodcastBreak already active -- ignoring re-trigger"); return false end
        local files, folder = scan_podcast()
        if #files == 0 then
            log("Chaos Mode: PodcastBreak: no .wav/.ogg clips in " .. tostring(folder or "<podcast_folder empty>"))
            return false
        end
        for i = #files, 2, -1 do local j = rnd(i); files[i], files[j] = files[j], files[i] end
        local id, h, track, logged = nil, nil, nil, 0
        for _, rel in ipairs(files) do
            local path = podcast_load_path(rel)
            if path then
                local ok, loaded = pcall(sound.load, path)
                if ok and loaded then
                    local okp, voice = pcall(sound.play, loaded, 1.0, true)
                    if okp and voice then id, h, track = voice, loaded, podcast_track_name(rel); break end
                    pcall(sound.release, loaded)
                elseif logged < 4 then
                    log("Chaos Mode: PodcastBreak: cannot read " .. path .. " (WAV 8/16-bit PCM or Ogg Vorbis needed)")
                    logged = logged + 1
                end
            end
        end
        if not id then log("Chaos Mode: PodcastBreak: no playable clip found in " .. tostring(folder or "?")); return false end
        podcast.id, podcast.handle, podcast.track = id, h, track
        media.publish({ podcast = { playing = true, track = track } })
        log("Chaos Mode: PodcastBreak playing " .. track)
    end,
    stop = function() podcast_cleanup() end,
    tick = function(e, api)
        if podcast.id and not (sound.playing and sound.playing(podcast.id)) then
            log("Chaos Mode: PodcastBreak finished")
            api.clear(e.name)
        end
    end,
})

---------------------------------------------------------------------------------------------------------------------------------------------
local function weight_of(e) return math.max(0, math.min(100, math.floor(cfg["w_" .. e.name]))) end
local function possible(e) return cfg["cat_" .. e.cat] and weight_of(e) > 0 and not effects.is_active(e.name) and (not e.ready or e.ready()) end

local function drop_pad(e) if e.layer then input.remove_override(e.layer); e.layer = nil end end
local function trigger(e)
    if not effects.trigger(e.name) then return end
    S.status = e.current_display
    log("Chaos: " .. e.current_display)
end
local function next_one()
    if cfg.in_order then
        for _ = 1, #list do S.nth = S.nth % #list + 1; if possible(list[S.nth]) then return list[S.nth] end end
        return nil
    end
    local sum, pool = 0, {}
    for _, e in ipairs(list) do if possible(e) then sum = sum + weight_of(e); pool[#pool + 1] = e end end
    local v = rnd() * sum
    for _, e in ipairs(pool) do v = v - weight_of(e); if v <= 0 then return e end end
    return pool[#pool]
end
local function pause_ms() return between(cfg.min_s, math.max(cfg.min_s, cfg.max_s)) * 1000 end

-- Emulator and standalone challenges (mods/lib/challenges.lua): registered as ordinary manual
-- chaos effects in the new "challenges" category. Their start/stop functions own the emulator
-- engines, full-frame picture, raw input and controller block; every activation goes through the
-- shared trigger()/effects.trigger path above, so "effects.activated" reports the transition.
local challenges = ChallengeMgr.new({
    get_cfg = function() return cfg end,
    log = function(msg) log("Chaos Mode: " .. tostring(msg)) end,
    trigger = function(name)
        local e = effects.get(name)
        if e then trigger(e); return true end
        return false
    end,
    clear = function(name) return effects.clear(name) end,
})
challenges.register(add)

local SOURCE_DEFAULTS = {
    input_broadcast = true, input_player = 0,
    rev_lx = true, rev_ly = true, rev_rx = true, rev_ry = true,
    rev_min_ms = 10000, rev_max_ms = 20000,
    stick_min_percent = 10, stick_max_percent = 70, stick_l = true, stick_r = true,
    stick_min_ms = 10000, stick_max_ms = 20000,
    swap_ab_min_ms = 10000, swap_ab_max_ms = 20000,
    swap_xy_min_ms = 10000, swap_xy_max_ms = 20000,
    press_start_min_ms = 2000, press_start_max_ms = 15000, press_start_duration_ms = 60000,
    press_a_min_ms = 1000, press_a_max_ms = 5000, press_a_duration_ms = 60000,
    press_b_min_ms = 1000, press_b_max_ms = 2000, press_b_duration_ms = 60000,
    press_y_interval_ms = 1000, press_y_duration_ms = 60000,
    press_x_min_ms = 10000, press_x_max_ms = 20000, press_x_duration_ms = 60000,
    stick_disable_duration_ms = 60000,
}
local MS_PAIRS = {
    { "rev_min_ms", "rev_max_ms" }, { "stick_min_ms", "stick_max_ms" },
    { "swap_ab_min_ms", "swap_ab_max_ms" }, { "swap_xy_min_ms", "swap_xy_max_ms" },
    { "press_start_min_ms", "press_start_max_ms" }, { "press_a_min_ms", "press_a_max_ms" },
    { "press_b_min_ms", "press_b_max_ms" }, { "press_x_min_ms", "press_x_max_ms" },
}
local MS_FIXED = {
    "press_start_duration_ms", "press_a_duration_ms", "press_b_duration_ms",
    "press_y_duration_ms", "press_x_duration_ms", "press_y_interval_ms", "stick_disable_duration_ms",
}
local function sanitize_input_cfg()
    cfg.input_player = clampint(cfg.input_player, 0, 3)
    cfg.stick_min_percent = clampint(cfg.stick_min_percent, 0, 100)
    cfg.stick_max_percent = clampint(cfg.stick_max_percent, cfg.stick_min_percent, 100)
    for _, p in ipairs(MS_PAIRS) do
        local lo = clampint(cfg[p[1]], 100, 3600000)
        local hi = clampint(cfg[p[2]], lo, 3600000)
        cfg[p[1]], cfg[p[2]] = lo, hi
    end
    for _, k in ipairs(MS_FIXED) do cfg[k] = clampint(cfg[k], 100, 3600000) end
    for _, e in ipairs(list) do
        e.weight = math.max(0, math.min(100, math.floor(tonumber(cfg["w_" .. e.name]) or e.weight)))
        if e.duration_keys then e.min_ms, e.max_ms = cfg[e.duration_keys[1]], cfg[e.duration_keys[2]] end
    end
    cfg.podcast_test_vk = clampint(cfg.podcast_test_vk, 0, 255)
    challenges.sanitize(cfg)
end

function mod.init()
    local def = { on = true, min_s = 5, max_s = 15, most = 4, in_order = false, hud = true, corner = 3, size = 2, seconds = true,
        podcast_folder = "podcast", podcast_test_vk = 0x78 }
    for _, c in ipairs(CATEGORIES) do def["cat_" .. c.key] = true end
    for k, v in pairs(SOURCE_DEFAULTS) do def[k] = v end
    challenges.add_defaults(def)
    for _, e in ipairs(list) do
        def["w_" .. e.name] = e.weight
        local start, stop = e.start, e.stop
        e.apply = function(me, api)
            drop_pad(me); me.t0 = S.clock; me.pad = nil
            if start then local r = start(me, api); if r == false then return false end end
            me.dirty = true
        end
        e.clear = function(me) drop_pad(me); me.pad = nil; if stop then stop(me) end end
        if e.show then e.min_ms, e.max_ms = e.show, e.show end          -- done at once, the name stays for a moment
        local extra = SOURCE_ALIASES[e.name]
        if extra then
            local have = {}
            for _, a in ipairs(e.aliases or {}) do have[a] = true end
            e.aliases = e.aliases or {}
            for _, a in ipairs(extra) do
                if a ~= e.name and not have[a] then e.aliases[#e.aliases + 1] = a; have[a] = true end
            end
        end
        effects.register(e)
    end
    modloader.on("effects.trigger", function(id, source)
        if type(id) ~= "string" or id == "" then return end
        local e = effects.get(id)
        if not e then
            log("Chaos: external trigger" .. (source and (" (" .. tostring(source) .. ")") or "") .. ": unknown effect '" .. tostring(id) .. "'")
            return
        end
        trigger(e)
    end)
    cfg = settings.load("chaos.cfg", def)
    sanitize_input_cfg()
    math.randomseed(os.time(), modloader.time_ms())
    world.init()
    for _, c in ipairs(CHEATS) do cheatvars.state(c[1]) end          -- looked for from now on
    for _, f in ipairs(modloader.files("jumpscares")) do
        if f:lower():match("%.bmp$") and #S.pics < 12 then local h = gfx.load(modloader.data_path("jumpscares/" .. f)); if h then S.pics[#S.pics + 1] = h; S.names[f:lower():sub(1, -5)] = h end end
    end
    for _, f in ipairs(modloader.files("jumpscares")) do          -- x.wav belongs to x.bmp; one without a picture of its name goes with any that has no sound
        if f:lower():match("%.wav$") then
            local w, pic = sound.load(modloader.data_path("jumpscares/" .. f)), S.names[f:lower():sub(1, -5)]
            if w and pic then S.wavs[pic] = w elseif w then S.any[#S.any + 1] = w else log("Chaos Mode: cannot read " .. f .. " (a .wav with 8 or 16 bits is needed)") end
        end
    end
    modloader.on("file_open", function(path)          -- another level: nothing of this one goes on
        if type(path) == "string" and path:lower():match("%.bld$") and not path:lower():match("global%.bld$") then effects.clear_all(); S.wait = nil end
    end)
    local podcast_files, podcast_dir = scan_podcast()
    log(string.format("Chaos Mode: %d effects, %d jumpscare pictures, %d podcast clip(s) in %s", #list, #S.pics, #podcast_files, tostring(podcast_dir or "<none>")))
end

function mod.on_frame(dt)
    local now = modloader.time_ms()
    local step = math.max(0, math.min(100, now - S.was)); S.was = now
    local play = modloader.in_play()
    if play then S.clock = S.clock + step end
    effects.tick(S.clock); world.tick(now)
    challenges.on_frame(dt)
    local challenge_active = challenges.has_active()
    for _, m in pairs(own) do if m then m.on_frame() end end
    if effects.is_active("PodcastBreak") and podcast.id then
        media.publish({ podcast = { playing = true, track = podcast.track } })          -- heartbeat while a clip plays
    end
    local key = cfg.podcast_test_vk > 0 and input.key_down and input.key_down(cfg.podcast_test_vk) or false
    if key and not S.podcast_key_was and play then
        local e = effects.get("PodcastBreak")
        if e then trigger(e) end
    end
    S.podcast_key_was = key
    if play and cfg.on and not challenge_active then
        S.wait = (S.wait or pause_ms()) - step
        if S.wait <= 0 then S.wait = pause_ms(); if #effects.active() < cfg.most then local e = next_one(); if e then trigger(e) end end end
    end
    local pic = {}
    for _, e in ipairs(list) do
        local on = play and effects.is_active(e.name)
        if on and e.fx then
            local r = e.fx(e, (S.clock - e.t0) / 1000)
            if r and type(r[1]) == "table" then for _, x in ipairs(r) do pic[#pic + 1] = x end elseif r then pic[#pic + 1] = r end
        end
        if on and e.every and e.every(e) then e.dirty = true end
        if e.layer and (not on or e.dirty or challenge_active) then drop_pad(e) end
        if on and e.pad and not e.layer and not challenge_active then
            local spec = e.pad
            if e.cat == "controls" and not cfg.input_broadcast and spec.player == nil then
                spec = {}
                for k, v in pairs(e.pad) do spec[k] = v end
                spec.player = clampint(cfg.input_player, 0, 3)
            end
            e.layer = input.add_override(spec)
        end
        e.dirty = false
    end
    fx.set(pic)
    local scale = play and S.scale or 1
    if scale ~= S.scaled then modloader.time_scale(scale); S.scaled = scale end
    S.play = play
end

function mod.on_unload()
    effects.clear_all()
    challenges.shutdown()
    S.podcast_key_was = false
end

local CORNERS = { "Top left", "Top right", "Bottom left", "Bottom right" }
function mod.on_hud(hud, w, h)
    local challenge_drawn = challenges.on_hud(hud, w, h)
    if not S.play then return end
    local e = effects.get("Jumpscare")
    if not challenge_drawn and e.pic and effects.is_active("Jumpscare") then hud.image(e.pic, 0, 0, w, h) end
    if not cfg.hud then return end
    local s = cfg.size * math.max(1, h / 1080); s = math.max(1, math.floor(s + .5))
    local lines, line = {}, 11 * s + 2
    for _, x in ipairs(list) do
        if effects.is_active(x.name) and x.cat ~= "scare" then
            local left = cfg.seconds and not x.show and effects.remaining_ms(x.name)
            lines[#lines + 1] = x.current_display .. (left and string.format("  %d", math.ceil(left / 1000)) or "")
        end
    end
    local y = cfg.corner > 2 and h - 24 - #lines * line or 24
    for i, l in ipairs(lines) do
        hud.text(cfg.corner % 2 == 1 and 24 or w - 24 - hud.text_width(l, s), y + (i - 1) * line, l, 0xFFFFC83C, s, true)
    end
end

local function render_input_options(ui)
    ui.space(6)
    ui.label("Input effects: source settings (times in milliseconds)")
    cfg.input_broadcast = ui.checkbox_row("Apply input effects to all controllers", cfg.input_broadcast)
    if not cfg.input_broadcast then
        cfg.input_player = ui.prop_int_row("Controller XInput index (0-3)", cfg.input_player, 0, 3, 1)
    end
    ui.label("Reversed Controls: eligible axes")
    cfg.rev_lx = ui.checkbox_row("Left stick X", cfg.rev_lx)
    cfg.rev_ly = ui.checkbox_row("Left stick Y", cfg.rev_ly)
    cfg.rev_rx = ui.checkbox_row("Right stick X", cfg.rev_rx)
    cfg.rev_ry = ui.checkbox_row("Right stick Y", cfg.rev_ry)
    cfg.rev_min_ms = ui.prop_int_row("Reversed minimum duration (ms)", cfg.rev_min_ms, 100, 3600000, 500)
    cfg.rev_max_ms = ui.prop_int_row("Reversed maximum duration (ms)", cfg.rev_max_ms, 100, 3600000, 500)

    ui.space(4)
    ui.label("Limited Stick Range")
    cfg.stick_min_percent = ui.prop_int_row("Minimum percent", cfg.stick_min_percent, 0, 100, 1)
    cfg.stick_max_percent = ui.prop_int_row("Maximum percent", cfg.stick_max_percent, 0, 100, 1)
    cfg.stick_l = ui.checkbox_row("Affect left stick", cfg.stick_l)
    cfg.stick_r = ui.checkbox_row("Affect right stick", cfg.stick_r)
    cfg.stick_min_ms = ui.prop_int_row("Minimum duration (ms)", cfg.stick_min_ms, 100, 3600000, 500)
    cfg.stick_max_ms = ui.prop_int_row("Maximum duration (ms)", cfg.stick_max_ms, 100, 3600000, 500)

    ui.space(4)
    ui.label("Swapped A/B and Swapped X/Y")
    cfg.swap_ab_min_ms = ui.prop_int_row("Swapped A/B minimum duration (ms)", cfg.swap_ab_min_ms, 100, 3600000, 500)
    cfg.swap_ab_max_ms = ui.prop_int_row("Swapped A/B maximum duration (ms)", cfg.swap_ab_max_ms, 100, 3600000, 500)
    cfg.swap_xy_min_ms = ui.prop_int_row("Swapped X/Y minimum duration (ms)", cfg.swap_xy_min_ms, 100, 3600000, 500)
    cfg.swap_xy_max_ms = ui.prop_int_row("Swapped X/Y maximum duration (ms)", cfg.swap_xy_max_ms, 100, 3600000, 500)

    ui.space(4)
    ui.label("Phantom button presses (150 ms pulses)")
    cfg.press_start_min_ms = ui.prop_int_row("Start minimum interval (ms)", cfg.press_start_min_ms, 100, 3600000, 100)
    cfg.press_start_max_ms = ui.prop_int_row("Start maximum interval (ms)", cfg.press_start_max_ms, 100, 3600000, 100)
    cfg.press_start_duration_ms = ui.prop_int_row("Start duration (ms)", cfg.press_start_duration_ms, 100, 3600000, 500)
    cfg.press_a_min_ms = ui.prop_int_row("A minimum interval (ms)", cfg.press_a_min_ms, 100, 3600000, 100)
    cfg.press_a_max_ms = ui.prop_int_row("A maximum interval (ms)", cfg.press_a_max_ms, 100, 3600000, 100)
    cfg.press_a_duration_ms = ui.prop_int_row("A duration (ms)", cfg.press_a_duration_ms, 100, 3600000, 500)
    cfg.press_b_min_ms = ui.prop_int_row("B minimum interval (ms)", cfg.press_b_min_ms, 100, 3600000, 100)
    cfg.press_b_max_ms = ui.prop_int_row("B maximum interval (ms)", cfg.press_b_max_ms, 100, 3600000, 100)
    cfg.press_b_duration_ms = ui.prop_int_row("B duration (ms)", cfg.press_b_duration_ms, 100, 3600000, 500)
    cfg.press_y_interval_ms = ui.prop_int_row("Y interval (ms)", cfg.press_y_interval_ms, 100, 3600000, 100)
    cfg.press_y_duration_ms = ui.prop_int_row("Y duration (ms)", cfg.press_y_duration_ms, 100, 3600000, 500)
    cfg.press_x_min_ms = ui.prop_int_row("X minimum interval (ms)", cfg.press_x_min_ms, 100, 3600000, 100)
    cfg.press_x_max_ms = ui.prop_int_row("X maximum interval (ms)", cfg.press_x_max_ms, 100, 3600000, 100)
    cfg.press_x_duration_ms = ui.prop_int_row("X duration (ms)", cfg.press_x_duration_ms, 100, 3600000, 500)

    ui.space(4)
    cfg.stick_disable_duration_ms = ui.prop_int_row("Disabled Stick Direction duration (ms)", cfg.stick_disable_duration_ms, 100, 3600000, 500)
end

function mod.page_render(ui)
    ui.section("Chaos Mode")
    ui.hint("Every few seconds something happens to the picture, the controls or the world. Nothing happens in menus, pauses and scenes.")
    cfg.on = ui.checkbox_row("Things happen by themselves", cfg.on)
    cfg.min_s = ui.prop_int_row("At least so many seconds between two", cfg.min_s, 1, 300, 1)
    cfg.max_s = math.max(cfg.min_s, ui.prop_int_row("At most", cfg.max_s, 1, 300, 1))
    cfg.most = ui.prop_int_row("At most so many at once", cfg.most, 1, 12, 1)
    cfg.in_order = ui.checkbox_row("One after the other instead of by chance", cfg.in_order)
    if ui.button_row("Something now") then local e = next_one(); if e then trigger(e) end end
    if ui.button_row("Stop everything") then effects.clear_all() end
    ui.label("Last: " .. S.status)
    ui.space(4)
    ui.section("Names on the screen")
    cfg.hud = ui.checkbox_row("Show what is going on", cfg.hud)
    cfg.seconds = ui.checkbox_row("With the seconds left", cfg.seconds)
    cfg.corner = ui.prop_int_row("Corner: " .. CORNERS[cfg.corner], cfg.corner, 1, 4, 1)
    cfg.size = ui.prop_int_row("Size", cfg.size, 1, 4, 1)
    for _, c in ipairs(CATEGORIES) do
        ui.space(4)
        ui.section(c.title)
        cfg["cat_" .. c.key] = ui.checkbox_row("On", cfg["cat_" .. c.key])
        if c.key == "shuffle" then ui.hint("Cheat Shuffle only lends the cheats: nothing is unlocked or saved.") end
        if c.key == "scare" then ui.hint(string.format("%d pictures. Put your own as .bmp files into mods/data/jumpscares and start the game anew.", #S.pics)) end
        if cfg["cat_" .. c.key] then
            for _, e in ipairs(list) do
                if e.cat == c.key then
                    local k = "w_" .. e.name
                    cfg[k] = ui.prop_int_row(e.display .. (effects.is_active(e.name) and "  (now)" or "") .. ": how often, 0 = never", cfg[k], 0, 100, 1)
                    ui.row(22, 2)
                    if ui.button("Now") then trigger(e) end
                    if ui.button("Stop") then effects.clear(e.name) end
                end
            end
            if c.key == "controls" then render_input_options(ui) end
            if c.key == "challenges" then challenges.render_page(ui, cfg) end
            if c.key == "podcast" then
                local where = podcast_status.error and ("error: " .. podcast_status.error)
                    or string.format("%d clip(s) in %s", podcast_status.count, tostring(podcast_status.folder or "(podcast_folder is empty)"))
                ui.hint("Clips: .wav (8 or 16 bit PCM) or .ogg Vorbis, scanned recursively. " .. where .. ". No clips are bundled; set podcast_folder in mods/data/chaos.cfg.", 48)
                cfg.podcast_test_vk = ui.prop_int_row("Test trigger key (VK, 0 = off)", cfg.podcast_test_vk, 0, 255, 1)
                ui.hint("Default 120 = F9, as in the source mod; the IGT timer also uses F9 by default. This test key works in play even when automatic chaos is off.", 40)
                if ui.button_row("Rescan podcast clips") then
                    local files = scan_podcast()
                    log(string.format("Chaos Mode: PodcastBreak: %d clip(s) found", #files))
                end
            end
        end
    end
    sanitize_input_cfg()
    settings.keep(cfg)
end

mod.page = { title = "Chaos Mode", render = mod.page_render }
mod.effects = effects
mod.challenges = challenges
mod.config = function() return cfg end
return mod
