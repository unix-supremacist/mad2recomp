-- Twitch channel-point effect controls (mad2twitchcontrols style): authenticated EventSub over WebSocket plus
-- Helix subscription creation (channel.channel_points_custom_reward_redemption.add). Disabled by default.
-- Numbered Reward<N>/Effect<N> mappings resolve trimmed/case-insensitive reward titles to registered effect names
-- or stable aliases; the trigger is emitted on the shared `effects.trigger` event so Chaos Mode's common activation
-- path handles it (aliases such as JoystickReversal -> Reversed keep working if display names change).
-- Credentials live in mods/data/twitch_controls.cfg and are never written to the log. WebSocket/HTTP are native_web.h;
-- on Linux/Android wss:// and https:// are unavailable in this build (use a local ws:// / http:// proxy or the
-- documented platform matrix), and UWP stubs the APIs. Settings page and test hooks included.
local mod = { id = "twitch_controls", name = "Twitch Controls", version = "1.0" }

local settings = require("settings")

local MAX_MAPPINGS = 32
local DEFAULT_EVENTSUB_URL = "wss://eventsub.wss.twitch.tv/ws"
local DEFAULT_HELIX_URL = "https://api.twitch.tv/helix/eventsub/subscriptions"
local RETRY_CONNECT_MS = 5000
local RETRY_DISCONNECT_MS = 2000
local RETRY_RECONNECT_MS = 1000
local WELCOME_TIMEOUT_MS = 15000
local MAX_CONFIG_TEXT = 512
local MAX_URL = 1024
local MAX_REWARD = 256
local MAX_EFFECT = 128

local DEFAULTS = {
    Enabled = false,
    OAuthToken = "",
    ClientId = "",
    BroadcasterUserId = "",
    MappingCount = 1,
    EventsubUrl = DEFAULT_EVENTSUB_URL,
    HelixUrl = DEFAULT_HELIX_URL,
}
for i = 1, MAX_MAPPINGS do
    DEFAULTS["Reward" .. i] = (i == 1) and "Reverse My Controls" or ""
    DEFAULTS["Effect" .. i] = (i == 1) and "JoystickReversal" or ""
end

local cfg = settings.load("twitch_controls.cfg", DEFAULTS)

local function clamp_int(v, lo, hi, default)
    v = tonumber(v)
    if not v or v ~= v then return default end
    v = math.floor(v)
    if v < lo then return lo end
    if v > hi then return hi end
    return v
end

local function trim(s)
    if type(s) ~= "string" then return "" end
    return (s:gsub("^%s+", ""):gsub("%s+$", ""))
end

local function clean_text(s, maxlen)
    if type(s) ~= "string" then s = "" end
    s = s:gsub("[\r\n%z]", "")
    s = trim(s)
    if #s > maxlen then s = s:sub(1, maxlen) end
    return s
end

local function sanitize()
    cfg.Enabled = cfg.Enabled and true or false
    cfg.OAuthToken = clean_text(cfg.OAuthToken, MAX_CONFIG_TEXT)
    cfg.ClientId = clean_text(cfg.ClientId, MAX_CONFIG_TEXT)
    cfg.BroadcasterUserId = clean_text(cfg.BroadcasterUserId, MAX_CONFIG_TEXT)
    cfg.MappingCount = clamp_int(cfg.MappingCount, 0, MAX_MAPPINGS, DEFAULTS.MappingCount)
    cfg.EventsubUrl = clean_text(cfg.EventsubUrl, MAX_URL)
    if cfg.EventsubUrl == "" then cfg.EventsubUrl = DEFAULT_EVENTSUB_URL end
    cfg.HelixUrl = clean_text(cfg.HelixUrl, MAX_URL)
    if cfg.HelixUrl == "" then cfg.HelixUrl = DEFAULT_HELIX_URL end
    for i = 1, MAX_MAPPINGS do
        cfg["Reward" .. i] = clean_text(cfg["Reward" .. i], MAX_REWARD)
        cfg["Effect" .. i] = clean_text(cfg["Effect" .. i], MAX_EFFECT)
    end
end

local function now_ms()
    return modloader.time_ms()
end

local function has_credentials()
    return cfg.OAuthToken ~= "" and cfg.ClientId ~= "" and cfg.BroadcasterUserId ~= ""
end

local function connection_signature()
    return table.concat({
        cfg.Enabled and "1" or "0",
        cfg.OAuthToken,
        cfg.ClientId,
        cfg.BroadcasterUserId,
        cfg.EventsubUrl,
        cfg.HelixUrl,
    }, "\0")
end

local function mappings()
    local out = {}
    local count = clamp_int(cfg.MappingCount, 0, MAX_MAPPINGS, 0)
    for i = 1, count do
        local reward = trim(cfg["Reward" .. i])
        local effect = trim(cfg["Effect" .. i])
        if reward ~= "" and effect ~= "" then
            out[#out + 1] = { reward = reward, effect = effect }
        end
    end
    return out
end

local function log_config()
    local list = mappings()
    log(string.format("Twitch controls: config loaded: enabled=%s token set=%s client id set=%s broadcaster id set=%s mappings=%d",
        cfg.Enabled and "1" or "0", cfg.OAuthToken ~= "" and "1" or "0",
        cfg.ClientId ~= "" and "1" or "0", cfg.BroadcasterUserId ~= "" and "1" or "0", #list))
    for _, m in ipairs(list) do
        log(string.format("Twitch controls:   Reward '%s' -> Effect '%s'", m.reward, m.effect))
    end
end

-- ---- minimal JSON codec (no external library; bounded depth/length) ----
local function utf8_char(cp)
    if cp <= 0x7F then return string.char(cp) end
    if cp <= 0x7FF then
        return string.char(0xC0 | (cp >> 6), 0x80 | (cp & 0x3F))
    end
    if cp <= 0xFFFF then
        return string.char(0xE0 | (cp >> 12), 0x80 | ((cp >> 6) & 0x3F), 0x80 | (cp & 0x3F))
    end
    return string.char(0xF0 | (cp >> 18), 0x80 | ((cp >> 12) & 0x3F), 0x80 | ((cp >> 6) & 0x3F), 0x80 | (cp & 0x3F))
end

local function json_decode(text)
    if type(text) ~= "string" or #text > (1 << 20) then error("bad JSON input") end
    local pos, depth = 1, 0
    local function skip()
        while true do
            local c = text:sub(pos, pos)
            if c == " " or c == "\t" or c == "\n" or c == "\r" then pos = pos + 1 else break end
        end
    end
    local parse_value
    local function parse_string()
        if text:sub(pos, pos) ~= '"' then error("expected string") end
        pos = pos + 1
        local out = {}
        while true do
            local c = text:sub(pos, pos)
            if c == "" then error("unterminated string") end
            if c == '"' then pos = pos + 1; return table.concat(out) end
            if c == "\\" then
                pos = pos + 1
                local e = text:sub(pos, pos)
                if e == '"' or e == "\\" or e == "/" then out[#out + 1] = e; pos = pos + 1
                elseif e == "b" then out[#out + 1] = "\b"; pos = pos + 1
                elseif e == "f" then out[#out + 1] = "\f"; pos = pos + 1
                elseif e == "n" then out[#out + 1] = "\n"; pos = pos + 1
                elseif e == "r" then out[#out + 1] = "\r"; pos = pos + 1
                elseif e == "t" then out[#out + 1] = "\t"; pos = pos + 1
                elseif e == "u" then
                    local hex = text:sub(pos + 1, pos + 4)
                    if not hex:match("^%x%x%x%x$") then error("bad unicode escape") end
                    local cp = tonumber(hex, 16)
                    pos = pos + 5
                    if cp >= 0xD800 and cp <= 0xDBFF then
                        if text:sub(pos, pos + 1) ~= "\\u" then error("bad surrogate pair") end
                        local hex2 = text:sub(pos + 2, pos + 5)
                        if not hex2:match("^%x%x%x%x$") then error("bad surrogate pair") end
                        local lo = tonumber(hex2, 16)
                        if lo < 0xDC00 or lo > 0xDFFF then error("bad surrogate pair") end
                        cp = 0x10000 + (cp - 0xD800) * 0x400 + (lo - 0xDC00)
                        pos = pos + 6
                    elseif cp >= 0xDC00 and cp <= 0xDFFF then
                        error("bad surrogate pair")
                    end
                    out[#out + 1] = utf8_char(cp)
                else
                    error("bad escape")
                end
            else
                if c:byte() < 0x20 then error("control character in string") end
                out[#out + 1] = c
                pos = pos + 1
            end
        end
    end
    parse_value = function()
        skip()
        local c = text:sub(pos, pos)
        if c == '"' then return parse_string() end
        if c == "{" then
            depth = depth + 1
            if depth > 64 then error("JSON too deep") end
            pos = pos + 1
            local obj = {}
            skip()
            if text:sub(pos, pos) == "}" then pos = pos + 1; depth = depth - 1; return obj end
            while true do
                skip()
                local key = parse_string()
                skip()
                if text:sub(pos, pos) ~= ":" then error("expected colon") end
                pos = pos + 1
                obj[key] = parse_value()
                skip()
                local d = text:sub(pos, pos)
                if d == "," then pos = pos + 1
                elseif d == "}" then pos = pos + 1; depth = depth - 1; return obj
                else error("expected , or }") end
            end
        elseif c == "[" then
            depth = depth + 1
            if depth > 64 then error("JSON too deep") end
            pos = pos + 1
            local arr = {}
            skip()
            if text:sub(pos, pos) == "]" then pos = pos + 1; depth = depth - 1; return arr end
            while true do
                arr[#arr + 1] = parse_value()
                skip()
                local d = text:sub(pos, pos)
                if d == "," then pos = pos + 1
                elseif d == "]" then pos = pos + 1; depth = depth - 1; return arr
                else error("expected , or ]") end
            end
        elseif c == "t" and text:sub(pos, pos + 3) == "true" then pos = pos + 4; return true
        elseif c == "f" and text:sub(pos, pos + 4) == "false" then pos = pos + 5; return false
        elseif c == "n" and text:sub(pos, pos + 3) == "null" then pos = pos + 4; return nil
        elseif c == "-" or c:match("%d") then
            local start = pos
            if c == "-" then pos = pos + 1 end
            while text:sub(pos, pos):match("%d") do pos = pos + 1 end
            if text:sub(pos, pos) == "." then
                pos = pos + 1
                while text:sub(pos, pos):match("%d") do pos = pos + 1 end
            end
            local e = text:sub(pos, pos)
            if e == "e" or e == "E" then
                pos = pos + 1
                local s = text:sub(pos, pos)
                if s == "+" or s == "-" then pos = pos + 1 end
                while text:sub(pos, pos):match("%d") do pos = pos + 1 end
            end
            local n = tonumber(text:sub(start, pos - 1))
            if not n then error("bad number") end
            return n
        end
        error("unexpected JSON character")
    end
    local value = parse_value()
    skip()
    if pos <= #text then error("trailing JSON data") end
    return value
end

local function json_quote(s)
    s = tostring(s or "")
    s = s:gsub('[%z\1-\31\\"]', function(c)
        if c == '"' then return '\\"' end
        if c == "\\" then return "\\\\" end
        if c == "\n" then return "\\n" end
        if c == "\r" then return "\\r" end
        if c == "\t" then return "\\t" end
        return string.format("\\u%04x", c:byte())
    end)
    return '"' .. s .. '"'
end

-- ---- connection state ----
local S = {
    signature = nil,
    ws_id = nil, ws_state = "idle",
    http_id = nil, http_session = nil,
    session_id = nil, got_welcome = false, subscribed = false,
    welcome_deadline = nil,
    retry_at = 0, retries = 0,
    status = "disabled", last_mode = nil,
    unsupported = false,
    trigger_count = 0, last_trigger = nil,
    disabled_logged = false,
}

local function close_handles()
    if S.ws_id and ws and ws.close then pcall(ws.close, S.ws_id) end
    if S.http_id and http and http.close then pcall(http.close, S.http_id) end
    S.ws_id, S.ws_state = nil, "closed"
    S.http_id, S.http_session = nil, nil
    S.session_id, S.got_welcome, S.subscribed = nil, false, false
    S.welcome_deadline = nil
end

local function is_platform_unavailable(err)
    err = tostring(err or ""):lower()
    return err:find("not available", 1, true) ~= nil or err:find("unavailable", 1, true) ~= nil
end

local function protocol_reconnect(delay)
    close_handles()
    S.retries = S.retries + 1
    S.status = "reconnecting"
    S.retry_at = now_ms() + delay
end

local function match_mapping(title)
    local want = trim(title):lower()
    for _, m in ipairs(mappings()) do
        if m.reward:lower() == want then return m end
    end
    return nil
end

local function create_subscription(session_id)
    if S.http_id then return end
    if not http or not http.request then
        S.status = "connected (subscription failed)"
        log("Twitch controls: subscription request failed: http API unavailable")
        return
    end
    local headers = {
        ["Authorization"] = "Bearer " .. cfg.OAuthToken,
        ["Client-Id"] = cfg.ClientId,
        ["Content-Type"] = "application/json",
    }
    local body = "{\"type\":\"channel.channel_points_custom_reward_redemption.add\",\"version\":\"1\"," ..
        "\"condition\":{\"broadcaster_user_id\":" .. json_quote(cfg.BroadcasterUserId) .. "}," ..
        "\"transport\":{\"method\":\"websocket\",\"session_id\":" .. json_quote(session_id) .. "}}"
    local id, err = http.request({ method = "POST", url = cfg.HelixUrl, headers = headers, body = body })
    if not id then
        S.subscribed = false
        S.status = "connected (subscription failed)"
        log("Twitch controls: subscription request failed: " .. tostring(err))
        return
    end
    S.http_id = id
    S.http_session = session_id
    S.status = "creating subscription"
end

local function handle_reward(title)
    local m = match_mapping(title)
    local trimmed = trim(title)
    if not m then
        log(string.format("Twitch controls: Redeemed reward '%s' has no configured effect mapping -- ignoring", trimmed))
        return false
    end
    S.trigger_count = S.trigger_count + 1
    S.last_trigger = { reward = trimmed, effect = m.effect }
    log(string.format("Twitch controls: Reward '%s' -> Effect '%s'", trimmed, m.effect))
    if modloader.emit then modloader.emit("effects.trigger", m.effect, "twitch") end
    return true
end

local function handle_ws_message(raw)
    local ok, msg = pcall(json_decode, raw)
    if not ok or type(msg) ~= "table" then
        log("Twitch controls: ignoring malformed WebSocket message")
        return
    end
    local mt = (type(msg.metadata) == "table" and msg.metadata.message_type) or msg.message_type
    if type(mt) ~= "string" then
        log("Twitch controls: ignoring message without message_type")
        return
    end
    if not S.got_welcome and mt ~= "session_welcome" then
        log("Twitch controls: unexpected first message (expected session_welcome)")
        protocol_reconnect(RETRY_CONNECT_MS)
        return
    end
    if mt == "session_welcome" then
        local session = type(msg.payload) == "table" and type(msg.payload.session) == "table" and msg.payload.session or nil
        local sid = session and session.id
        if type(sid) ~= "string" or sid == "" then
            log("Twitch controls: session_welcome missing session id")
            protocol_reconnect(RETRY_CONNECT_MS)
            return
        end
        if S.got_welcome then
            log("Twitch controls: ignoring duplicate session_welcome")
            return
        end
        S.got_welcome = true
        S.session_id = sid
        S.welcome_deadline = nil
        S.subscribed = false
        S.status = "creating subscription"
        log("Twitch controls: session established")
        create_subscription(sid)
    elseif mt == "session_reconnect" then
        log("Twitch controls: Twitch requested a reconnect")
        protocol_reconnect(RETRY_RECONNECT_MS)
        S.status = "reconnecting (requested by Twitch)"
    elseif mt == "notification" then
        local ev = type(msg.payload) == "table" and msg.payload.event or nil
        local reward = type(ev) == "table" and ev.reward or nil
        local title = type(reward) == "table" and reward.title or nil
        if type(title) == "string" then
            handle_reward(title)
        else
            log("Twitch controls: notification message had no reward title field")
        end
    elseif mt == "session_keepalive" then
        if S.subscribed then S.status = "subscribed" end
    elseif mt == "revocation" then
        S.subscribed = false
        S.status = "connected (subscription revoked)"
        log("Twitch controls: subscription revoked")
    end
end

local function poll_subscription()
    if not S.http_id then return end
    local hid = S.http_id
    local r, err = http.poll(hid)
    if r then
        local session = S.http_session
        S.http_id, S.http_session = nil, nil
        if session ~= S.session_id then return end
        if r.status == 202 then
            S.subscribed = true
            S.status = "subscribed"
            log("Twitch controls: subscription created (HTTP 202)")
        else
            S.subscribed = false
            S.status = "connected (subscription failed)"
            local detail = (type(r.error) == "string" and r.error ~= "") and (" (" .. r.error .. ")") or ""
            log(string.format("Twitch controls: subscription creation failed (HTTP %d)%s", tonumber(r.status) or 0, detail))
        end
    elseif err == "missing" then
        if S.http_id == hid then S.http_id, S.http_session = nil, nil end
    elseif err ~= "pending" then
        if S.http_id == hid then S.http_id, S.http_session = nil, nil end
        S.status = "connected (subscription failed)"
        log("Twitch controls: subscription polling failed: " .. tostring(err))
    end
end

local function open_websocket(now)
    close_handles()
    S.ws_state = "connecting"
    S.welcome_deadline = nil
    S.status = "connecting"
    log("Twitch controls: connecting to EventSub...")
    if not ws or not ws.open then
        S.retries = S.retries + 1
        S.status = "unavailable"
        S.unsupported = true
        log("Twitch controls: unavailable: ws API missing")
        return
    end
    local id, err = ws.open(cfg.EventsubUrl)
    if not id then
        S.retries = S.retries + 1
        if is_platform_unavailable(err) then
            S.status = "unavailable: " .. tostring(err)
            S.unsupported = true
            log("Twitch controls: unavailable: " .. tostring(err))
        else
            S.status = "connect failed"
            log("Twitch controls: connect failed: " .. tostring(err))
            S.retry_at = now + RETRY_CONNECT_MS
        end
        return
    end
    S.ws_id = id
end

local function handle_ws_failure(now, message)
    local had_welcome = S.got_welcome
    close_handles()
    if message then log(message) end
    S.retries = S.retries + 1
    S.status = "reconnecting"
    S.retry_at = now + (had_welcome and RETRY_DISCONNECT_MS or RETRY_CONNECT_MS)
end

function mod.init()
    sanitize()
    S.signature = connection_signature()
    log_config()
end

function mod.on_frame(dt)
    sanitize()
    local sig = connection_signature()
    if sig ~= S.signature then
        S.signature = sig
        close_handles()
        S.unsupported = false
        S.retry_at = 0
        S.last_mode = nil
        log_config()
    end
    if not cfg.Enabled then
        if S.last_mode ~= "disabled" then
            close_handles()
            S.status = "disabled"
            S.last_mode = "disabled"
            log("Twitch controls: disabled (Enabled=0)")
        end
        return
    end
    if not has_credentials() then
        if S.last_mode ~= "missing" then
            close_handles()
            S.status = "missing credentials"
            S.last_mode = "missing"
            log("Twitch controls: Enabled=1 but OAuthToken/ClientId/BroadcasterUserId are not all set; network stopped")
        end
        return
    end
    S.last_mode = "enabled"
    if S.unsupported then return end
    local now = now_ms()
    poll_subscription()
    if S.ws_id then
        local id = S.ws_id
        local frames, st, err = ws.poll(id)
        if frames then
            for _, raw in ipairs(frames) do
                if S.ws_id ~= id then break end
                handle_ws_message(raw)
            end
        end
        if S.ws_id == id then
            if st == "open" then
                S.ws_state = "open"
                if not S.got_welcome then
                    if not S.welcome_deadline then S.welcome_deadline = now + WELCOME_TIMEOUT_MS end
                    if now >= S.welcome_deadline then
                        handle_ws_failure(now, "Twitch controls: timed out waiting for session_welcome")
                        S.retry_at = now + RETRY_CONNECT_MS
                    end
                end
            elseif st == "error" then
                local detail = (err and err ~= "") and (": " .. tostring(err)) or ""
                handle_ws_failure(now, "Twitch controls: WebSocket error" .. detail)
            elseif st == "closed" or st == "missing" then
                handle_ws_failure(now, "Twitch controls: WebSocket closed")
            else
                S.ws_state = "connecting"
            end
        end
    elseif now >= S.retry_at then
        open_websocket(now)
    end
end

function mod.on_unload()
    close_handles()
    S.status = "unloaded"
end

function mod.page_render(ui)
    ui.section("Twitch Controls")
    ui.hint("Channel-point redemptions trigger Chaos Mode effects through Twitch EventSub. Disabled by default. " ..
        "Credentials are stored in mods/data/twitch_controls.cfg and are never written to the log.", 48)
    cfg.Enabled = ui.checkbox_row("Enabled", cfg.Enabled)
    cfg.OAuthToken = ui.text_row("OAuth token", cfg.OAuthToken, MAX_CONFIG_TEXT)
    cfg.ClientId = ui.text_row("Client ID", cfg.ClientId, MAX_CONFIG_TEXT)
    cfg.BroadcasterUserId = ui.text_row("Broadcaster user ID", cfg.BroadcasterUserId, MAX_CONFIG_TEXT)
    cfg.MappingCount = ui.prop_int_row("Number of reward mappings", cfg.MappingCount, 0, MAX_MAPPINGS, 1)
    local count = clamp_int(cfg.MappingCount, 0, MAX_MAPPINGS, 0)
    for i = 1, count do
        cfg["Reward" .. i] = ui.text_row(string.format("Reward %d title", i), cfg["Reward" .. i] or "", MAX_REWARD)
        cfg["Effect" .. i] = ui.text_row(string.format("Effect %d (name or alias)", i), cfg["Effect" .. i] or "", MAX_EFFECT)
    end
    ui.section("Endpoints (advanced)")
    ui.hint("Default Twitch endpoints need wss:// and https:// (Windows desktop uses WinHTTP). " ..
        "For a local mock or TLS-terminating proxy set ws:// / http:// URLs here.", 32)
    cfg.EventsubUrl = ui.text_row("EventSub WebSocket URL", cfg.EventsubUrl, MAX_URL)
    cfg.HelixUrl = ui.text_row("Helix subscriptions URL", cfg.HelixUrl, MAX_URL)
    sanitize()
    ui.label("Status: " .. S.status .. " | mappings: " .. #mappings() .. " | triggers: " .. S.trigger_count)
    ui.space(4)
    if ui.button_row("Reconnect now") then
        sanitize()
        close_handles()
        S.unsupported = false
        S.retry_at = 0
        S.last_mode = nil
        S.signature = connection_signature()
        log("Twitch controls: reconnect requested")
    end
    if ui.button_row("Reset Twitch Controls defaults") then
        for k, v in pairs(DEFAULTS) do cfg[k] = v end
        sanitize()
        close_handles()
        S.unsupported = false
        S.retry_at = 0
        S.last_mode = nil
        S.signature = connection_signature()
    end
    settings.keep(cfg)
end

mod.page = { title = "Twitch Controls", render = mod.page_render }
mod.config = function() return cfg end

-- Test hooks (no credentials exposed).
function mod.test_snapshot()
    return {
        enabled = cfg.Enabled,
        status = S.status,
        ws_state = S.ws_state,
        ws_id = S.ws_id,
        http_id = S.http_id,
        http_session = S.http_session,
        session_id = S.session_id,
        got_welcome = S.got_welcome,
        subscribed = S.subscribed,
        retries = S.retries,
        trigger_count = S.trigger_count,
        last_trigger = S.last_trigger and { reward = S.last_trigger.reward, effect = S.last_trigger.effect } or nil,
        mapping_count = #mappings(),
        unsupported = S.unsupported,
    }
end

function mod.test_match_reward(title)
    local m = match_mapping(title)
    return m and m.effect or nil
end

sanitize()
S.signature = connection_signature()

return mod
