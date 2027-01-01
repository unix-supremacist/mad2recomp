-- Twitch chat overlay (mad2twitchchat style): read-only anonymous IRC on irc.chat.twitch.tv:6667.
-- No OAuth token, no chat sending (only the IRC login/join and PONG replies Twitch requires). Channel empty disables
-- the overlay and the connection. Local emotes are PNG (static) or GIF (static/animated) files in the emote folder,
-- matched by filename (case-insensitive) to chat words; no emote images are bundled. Settings page/config file
-- mods/data/twitch_chat.cfg. On UWP the net API is a documented stub (no sockets), so the overlay stays quiet.
local mod = { id = "twitch_chat", name = "Twitch Chat", version = "1.0" }

local settings = require("settings")

local DEFAULTS = {
    channel = "",
    emotes_dir = "emotes",
    max_messages = 15,
    font_size = 16,
    width = 350,
    margin_right = 20,
    margin_top = 20,
    emote_size = 16,
    message_lifetime_seconds = 120,
    host = "irc.chat.twitch.tv",
    port = 6667,
}
local cfg = settings.load("twitch_chat.cfg", DEFAULTS)

local COLOR_PURPLE = 0xFFA970FF   -- RGB(169, 112, 255): Twitch purple
local COLOR_WHITE  = 0xFFFFFFFF   -- RGB(255, 255, 255): message text
local COLOR_SYSTEM = 0xFFFFD700   -- RGB(255, 215, 0): system/status messages

local RETRY_CONNECT_MS = 5000
local RETRY_DISCONNECT_MS = 2000
local RETRY_RECONNECT_MS = 1000
local PAD = 6
local OUTLINE_OFF = 2
local MAX_EMOTE_TEXTURES = 32

local S = {
    channel = "",              -- sanitized channel currently applied to the connection
    host = "", port = 0,
    conn = nil,
    state = "idle",
    next_connect = 0,
    sent_login = false,
    nick = "",
    unsupported = false,
    messages = {},
    emotes = {},               -- lower word -> emote table or false
    emote_index = nil,         -- lower stem -> filename (png preferred over gif)
    emote_index_dir = nil,
    webp_warned = false,
}

local function clamp_int(v, lo, hi, default)
    v = tonumber(v)
    if not v or v ~= v then return default end
    v = math.floor(v)
    if v < lo then return lo end
    if v > hi then return hi end
    return v
end

local function sanitize_channel(s)
    if type(s) ~= "string" then s = tostring(s or "") end
    s = s:gsub("^%s+", ""):gsub("%s+$", ""):lower()
    s = s:gsub("^#+", "")
    s = s:gsub("[^%w_]", "")
    if #s > 64 then s = s:sub(1, 64) end
    return s
end

local function sanitize()
    cfg.channel = sanitize_channel(cfg.channel)
    if type(cfg.emotes_dir) ~= "string" then cfg.emotes_dir = "" end
    cfg.emotes_dir = cfg.emotes_dir:gsub("^%s+", ""):gsub("%s+$", "")
    if #cfg.emotes_dir > 200 then cfg.emotes_dir = cfg.emotes_dir:sub(1, 200) end
    cfg.max_messages = clamp_int(cfg.max_messages, 1, 100, DEFAULTS.max_messages)
    cfg.font_size = clamp_int(cfg.font_size, 8, 96, DEFAULTS.font_size)
    cfg.width = clamp_int(cfg.width, 80, 2000, DEFAULTS.width)
    cfg.margin_right = clamp_int(cfg.margin_right, 0, 4000, DEFAULTS.margin_right)
    cfg.margin_top = clamp_int(cfg.margin_top, 0, 4000, DEFAULTS.margin_top)
    cfg.emote_size = clamp_int(cfg.emote_size, 4, 128, DEFAULTS.emote_size)
    cfg.message_lifetime_seconds = clamp_int(cfg.message_lifetime_seconds, 1, 86400, DEFAULTS.message_lifetime_seconds)
    if type(cfg.host) ~= "string" then cfg.host = DEFAULTS.host end
    cfg.host = cfg.host:gsub("^%s+", ""):gsub("%s+$", "")
    if cfg.host == "" or #cfg.host > 127 or cfg.host:find("[%s%c]") then cfg.host = DEFAULTS.host end
    cfg.port = clamp_int(cfg.port, 1, 65535, DEFAULTS.port)
end
sanitize()

local function now_ms() return modloader.time_ms() end

local function text_scale()
    return math.max(1, math.min(8, math.floor((cfg.font_size + 6) / 12)))
end

local function line_height()
    return math.max(12 * text_scale() + 6, cfg.emote_size + 4)
end

local function split_words(text)
    local words = {}
    for w in tostring(text):gmatch("%S+") do words[#words + 1] = w end
    return words
end

local function trim_messages()
    local changed = false
    while #S.messages > cfg.max_messages do table.remove(S.messages, 1); changed = true end
    local now = now_ms()
    local lifetime = cfg.message_lifetime_seconds * 1000
    local i = 1
    while i <= #S.messages do
        if now - S.messages[i].at > lifetime then table.remove(S.messages, i); changed = true else i = i + 1 end
    end
    return changed
end

local function push_message(user, text, is_system)
    local m = { user = user or "", text = text or "", words = split_words(text or ""), system = is_system and true or false, at = now_ms() }
    S.messages[#S.messages + 1] = m
    trim_messages()
    if m.system then log("Twitch chat: * " .. m.text)
    else log("Twitch chat: " .. m.user .. ": " .. m.text) end
end

-- ---- emotes ---------------------------------------------------------------
local function scan_emotes()
    S.emote_index = {}
    S.emote_index_dir = cfg.emotes_dir
    if cfg.emotes_dir == "" then return end
    if not modloader.files then return end
    local ok, entries = pcall(modloader.files, cfg.emotes_dir)
    if not ok then
        log("Twitch chat: emote folder error: " .. tostring(entries))
        return
    end
    local png, gif = {}, {}
    for _, name in ipairs(entries or {}) do
        local stem, ext = name:match("^(.*)%.([%w]+)$")
        if stem and ext then
            local lext = ext:lower()
            local lstem = stem:lower()
            if lext == "png" then png[lstem] = name
            elseif lext == "gif" then gif[lstem] = name
            elseif lext == "webp" and not S.webp_warned then
                S.webp_warned = true
                log("Twitch chat: .webp emote files are not supported (e.g. " .. name .. "); convert to .png or .gif")
            end
        end
    end
    for stem, name in pairs(gif) do S.emote_index[stem] = name end
    for stem, name in pairs(png) do S.emote_index[stem] = name end
end

local function full_emote_path(name)
    local dir = cfg.emotes_dir:gsub("/+$", "")
    if dir == "" then dir = "." end
    if dir:sub(1, 1) == "/" or dir:match("^%a:[/\\]") then return dir .. "/" .. name end
    return "data/" .. dir .. "/" .. name
end

local function get_emote(word)
    local key = tostring(word):lower()
    local cached = S.emotes[key]
    if cached ~= nil then return cached or nil end
    if S.emote_index == nil or S.emote_index_dir ~= cfg.emotes_dir then scan_emotes() end
    local filename = S.emote_index and S.emote_index[key]
    if not filename then S.emotes[key] = false; return nil end
    if not gfx or not gfx.load_image then S.emotes[key] = false; return nil end
    local img, err = gfx.load_image(full_emote_path(filename))
    if not img or not img.frames or #img.frames == 0 then
        log("Twitch chat: cannot load emote " .. filename .. ": " .. tostring(err or "unsupported image"))
        S.emotes[key] = false
        return nil
    end
    local total, delays = 0, {}
    local count = #img.frames
    if count > MAX_EMOTE_TEXTURES then count = MAX_EMOTE_TEXTURES end
    for i = 1, count do
        local d = tonumber(img.delays and img.delays[i]) or 0
        if d < 1 then d = 100 end
        delays[i] = d
        total = total + d
    end
    local emote = {
        frames = img.frames, delays = delays, count = count,
        animated = count > 1, total = total, w = img.w, h = img.h,
    }
    S.emotes[key] = emote
    return emote
end

local function emote_frame(emote, now)
    if not emote or not emote.animated or emote.total <= 0 then return emote and emote.frames[1] or nil end
    local t = now % emote.total
    local elapsed = 0
    for i = 1, emote.count do
        elapsed = elapsed + (emote.delays[i] or 100)
        if t < elapsed then return emote.frames[i] end
    end
    return emote.frames[emote.count] or emote.frames[1]
end

-- ---- connection -----------------------------------------------------------
local function close_connection()
    if S.conn and net and net.close then net.close(S.conn) end
    S.conn = nil
    S.state = "idle"
end

local function clear_messages()
    S.messages = {}
end

local function schedule_retry(delay_ms)
    S.next_connect = now_ms() + delay_ms
end

local function connect_now()
    if cfg.channel == "" or S.unsupported then return end
    if not net or not net.connect then
        S.unsupported = true
        log("Twitch chat: network API not available on this platform; overlay disabled")
        push_message("", "Network unavailable on this platform", true)
        return
    end
    local id, err = net.connect(cfg.host, cfg.port)
    if not id then
        local emsg = tostring(err or "connect failed")
        log("Twitch chat: connection failed: " .. emsg)
        if emsg:find("not available", 1, true) then
            S.unsupported = true
            push_message("", "Network unavailable on this platform", true)
            return
        end
        push_message("", "Connection failed, retrying in 5s...", true)
        schedule_retry(RETRY_CONNECT_MS)
        return
    end
    S.conn = id
    S.state = "connecting"
    S.sent_login = false
    S.nick = string.format("justinfan%06d", 100000 + (now_ms() % 900000))
    log("Twitch chat: chat thread starting for #" .. cfg.channel .. " (" .. cfg.host .. ":" .. cfg.port .. ")")
    push_message("", "Connecting to #" .. cfg.channel .. "...", true)
end

local function sync_config()
    sanitize()
    local ch = cfg.channel
    local hostport_changed = (cfg.host ~= S.host or cfg.port ~= S.port)
    if ch ~= S.channel then
        if S.conn then close_connection() end
        clear_messages()
        S.channel = ch
        S.host, S.port = cfg.host, cfg.port
        S.unsupported = false
        S.next_connect = 0
        if ch ~= "" then
            log("Twitch chat: channel #" .. ch .. " configured")
        else
            log("Twitch chat: no channel configured; overlay disabled")
        end
        return
    end
    if hostport_changed then
        S.host, S.port = cfg.host, cfg.port
        if S.conn then close_connection() end
        clear_messages()
        S.unsupported = false
        S.next_connect = 0
    end
    if S.emote_index_dir ~= nil and S.emote_index_dir ~= cfg.emotes_dir then
        S.emote_index = nil
        S.emotes = {}
        S.emote_index_dir = nil
    end
end

local function send_quiet(data)
    if not S.conn or not net or not net.send then return false end
    local ok, err = net.send(S.conn, data)
    if not ok then
        log("Twitch chat: send failed: " .. tostring(err))
        return false
    end
    return true
end

local function send_login()
    local nick = S.nick
    if nick == "" then nick = "justinfan100000" end
    S.sent_login = true
    send_quiet("PASS oauth:justinfan\r\n")
    send_quiet("NICK " .. nick .. "\r\n")
    send_quiet("JOIN #" .. cfg.channel .. "\r\n")
    log("Twitch chat: connected and joined #" .. cfg.channel .. " as " .. nick)
    push_message("", "Connected to #" .. cfg.channel, true)
end

local function process_line(line)
    if line:sub(1, 4) == "PING" then
        -- Twitch sends PING :tmi.twitch.tv; the source mirrors everything after "PING" into "PONG ..."
        send_quiet("PONG " .. line:sub(6) .. "\r\n")
        return false
    end
    if line:match("^:tmi%.twitch%.tv RECONNECT") then
        log("Twitch chat: Twitch requested a reconnect")
        push_message("", "Reconnecting (requested by Twitch)...", true)
        close_connection()
        schedule_retry(RETRY_RECONNECT_MS)
        return true
    end
    local user, text = line:match("^:([^!]*)!.- PRIVMSG #[^ ]+ :(.*)$")
    if user and text then
        push_message(user, text, false)
    end
    return false
end

local function pump_connection()
    if not S.conn then return end
    local lines, status = net.poll(S.conn)
    for _, line in ipairs(lines or {}) do
        if process_line(line) then return end
    end
    if status == "connected" then
        if not S.sent_login then
            S.state = "connected"
            send_login()
        end
        return
    end
    if status == "error" then
        local _, err = net.status(S.conn)
        log("Twitch chat: connection error: " .. tostring(err or "unknown"))
        close_connection()
        push_message("", "Connection failed, retrying in 5s...", true)
        schedule_retry(RETRY_CONNECT_MS)
        return
    end
    if status == "closed" then
        close_connection()
        push_message("", "Disconnected, reconnecting in 2s...", true)
        schedule_retry(RETRY_DISCONNECT_MS)
        return
    end
    S.state = "connecting"
end

local function update()
    sync_config()
    trim_messages()
    if cfg.channel == "" then
        if S.conn then close_connection() end
        return
    end
    if not S.conn then
        if now_ms() >= S.next_connect then connect_now() end
    else
        pump_connection()
    end
end

-- ---- mod callbacks --------------------------------------------------------
function mod.init()
    sanitize()
    S.channel = cfg.channel
    S.host, S.port = cfg.host, cfg.port
    S.next_connect = 0
    if cfg.channel ~= "" and cfg.emotes_dir ~= "" and modloader.files then
        -- The source creates the emote directory when a channel is configured.
        pcall(modloader.files, cfg.emotes_dir)
    end
    log(string.format("Twitch chat: channel='%s' emotes_dir='%s' max_messages=%d font_size=%d width=%d margin_right=%d margin_top=%d emote_size=%d message_lifetime_seconds=%d",
        cfg.channel, cfg.emotes_dir, cfg.max_messages, cfg.font_size, cfg.width, cfg.margin_right, cfg.margin_top, cfg.emote_size, cfg.message_lifetime_seconds))
end

function mod.on_frame(dt)
    update()
end

function mod.on_unload()
    close_connection()
    clear_messages()
    log("Twitch chat: unloaded")
end

local function render(hud, w, h)
    if cfg.channel == "" then return end
    trim_messages()
    local scale = text_scale()
    local lh = line_height()
    local inner = cfg.width - PAD * 2 - OUTLINE_OFF * 2
    if inner < 20 then inner = 20 end
    local panel_x = w - cfg.width - cfg.margin_right
    local panel_y = cfg.margin_top
    local base_x = panel_x + PAD + OUTLINE_OFF
    local y = panel_y + PAD + OUTLINE_OFF
    hud.text(base_x, y, "Twitch Chat (#" .. cfg.channel .. "):", COLOR_PURPLE, scale, true)
    y = y + lh
    local now = now_ms()
    for _, m in ipairs(S.messages) do
        local x = base_x
        local prefix = m.system and "* " or (m.user .. ": ")
        local msg_color = m.system and COLOR_SYSTEM or COLOR_WHITE
        local prefix_color = m.system and COLOR_SYSTEM or COLOR_PURPLE
        hud.text(x, y, prefix, prefix_color, scale, true)
        x = x + hud.text_width(prefix, scale)
        local words = m.words
        for wi, word in ipairs(words) do
            local emote = nil
            if not m.system then emote = get_emote(word) end
            local trailing = wi < #words
            local piece = trailing and (word .. " ") or word
            local piece_w
            if emote then piece_w = cfg.emote_size + 4 else piece_w = hud.text_width(piece, scale) end
            if x - base_x + piece_w > inner and x > base_x then
                y = y + lh
                x = base_x + 16
            end
            if emote then
                local tex = emote_frame(emote, now)
                if tex then hud.image(tex, x, y - 2, cfg.emote_size, cfg.emote_size, 0xFFFFFFFF) end
                x = x + cfg.emote_size + 4
            else
                hud.text(x, y, piece, msg_color, scale, true)
                x = x + piece_w
            end
        end
        y = y + lh
    end
end

function mod.on_hud(hud, w, h)
    render(hud, w, h)
end

-- ---- settings page --------------------------------------------------------
function mod.page_render(ui)
    ui.section("Twitch Chat (anonymous read-only)")
    ui.hint("Reads public chat from irc.chat.twitch.tv:6667 without a token and never sends chat messages. Leave Channel empty to disable. Local PNG/GIF emotes are matched by filename (case-insensitive) in the emote folder; no emotes are bundled.", 62)
    local ch = ui.text_row("Channel", cfg.channel, 64); if ch ~= cfg.channel then cfg.channel = ch end
    local ed = ui.text_row("Emote folder", cfg.emotes_dir, 128); if ed ~= cfg.emotes_dir then cfg.emotes_dir = ed end
    local v = ui.prop_int_row("Max messages", cfg.max_messages, 1, 100, 1); if v ~= cfg.max_messages then cfg.max_messages = v end
    v = ui.prop_int_row("Font size", cfg.font_size, 8, 96, 1); if v ~= cfg.font_size then cfg.font_size = v end
    v = ui.prop_int_row("Width", cfg.width, 80, 2000, 1); if v ~= cfg.width then cfg.width = v end
    v = ui.prop_int_row("Right margin", cfg.margin_right, 0, 4000, 1); if v ~= cfg.margin_right then cfg.margin_right = v end
    v = ui.prop_int_row("Top margin", cfg.margin_top, 0, 4000, 1); if v ~= cfg.margin_top then cfg.margin_top = v end
    v = ui.prop_int_row("Emote size", cfg.emote_size, 4, 128, 1); if v ~= cfg.emote_size then cfg.emote_size = v end
    v = ui.prop_int_row("Message lifetime (s)", cfg.message_lifetime_seconds, 1, 86400, 1); if v ~= cfg.message_lifetime_seconds then cfg.message_lifetime_seconds = v end
    ui.section("Advanced / server")
    local host = ui.text_row("Host", cfg.host, 127); if host ~= cfg.host then cfg.host = host end
    local port = ui.text_row("Port", tostring(cfg.port), 6)
    local pn = tonumber(port)
    if pn and math.floor(pn) ~= cfg.port then cfg.port = math.floor(pn) end
    sanitize()
    local status = S.state
    if cfg.channel == "" then status = "disabled (no channel)" end
    ui.label("Status: " .. status .. " | messages: " .. #S.messages)
    ui.space(4)
    if ui.button_row("Disconnect now") then
        close_connection()
        clear_messages()
        schedule_retry(RETRY_DISCONNECT_MS)
    end
    if ui.button_row("Reset Twitch Chat defaults") then
        for k, val in pairs(DEFAULTS) do cfg[k] = val end
        sanitize()
    end
    settings.keep(cfg)
end

mod.page = { title = "Twitch Chat", render = mod.page_render }
mod.config = function() return cfg end

-- Test hooks: inspect messages/status, inject clock-independent frames.
function mod.test_snapshot()
    local out = {}
    for i, m in ipairs(S.messages) do
        out[i] = { user = m.user, text = m.text, system = m.system, at = m.at }
    end
    return out, S.state, S.conn ~= nil
end
function mod.test_emote_frame(word, now)
    local e = get_emote(word)
    if not e then return nil, nil end
    return emote_frame(e, now or now_ms()), e.total
end
function mod.test_state() return S.state, S.conn ~= nil, #S.messages end

return mod
