-- Headless checks for item 10.3: Twitch channel-point effect controls logic with mock HTTP/WebSocket.
-- Covers disabled/missing-credential modes, config changes, session_welcome, Helix subscription body/headers,
-- HTTP 202 / failure handling, notifications + case-insensitive reward mapping, JSON escapes, unknown rewards,
-- session_reconnect timing, disconnect/connect retry timing, welcome timeout, malformed messages, platform
-- unavailability, settings page, credential redaction, unload cleanup and test hooks.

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

local tmp = os.tmpname(); os.remove(tmp)
assert(os.execute("mkdir -p '" .. tmp .. "/data'") == 0 or true)
local function write_cfg(text)
    local f = assert(io.open(tmp .. "/data/twitch_controls.cfg", "w"))
    f:write(text); f:close()
end
local function read_cfg()
    local f = io.open(tmp .. "/data/twitch_controls.cfg", "r")
    if not f then return nil end
    local s = f:read("*a"); f:close(); return s
end

local now = 0
local logs = {}
function log(...)
    local parts = {}
    for i = 1, select("#", ...) do parts[i] = tostring(select(i, ...)) end
    logs[#logs + 1] = table.concat(parts, " ")
end
local function log_has(substr)
    for _, l in ipairs(logs) do if l:find(substr, 1, true) then return true end end
    return false
end
local function logs_contain(secret)
    for _, l in ipairs(logs) do if l:find(secret, 1, true) then return l end end
    return nil
end

-- ---- mock web + modloader ----
local http_calls = {}
local http_pending = {}
local http_next = 1
local http_fail_request = nil
local http_closed_ids = {}
http = {
    request = function(opts)
        local rec = { method = opts.method, url = opts.url, body = opts.body, headers = {} }
        if opts.headers then for k, v in pairs(opts.headers) do rec.headers[k] = v end end
        http_calls[#http_calls + 1] = rec
        if http_fail_request then return nil, http_fail_request end
        local id = http_next; http_next = http_next + 1
        http_pending[id] = { done = false, result = nil }
        return id
    end,
    poll = function(id)
        local p = http_pending[id]
        if not p then return nil, "missing" end
        if not p.done then return nil, "pending" end
        local r = p.result
        http_pending[id] = nil
        return r
    end,
    close = function(id)
        if http_pending[id] then http_pending[id] = nil; http_closed_ids[#http_closed_ids + 1] = id; return true end
        return false
    end,
    active = function()
        local n = 0
        for _ in pairs(http_pending) do n = n + 1 end
        return n
    end,
}
local function resolve_http(id, status, body, error)
    assert(http_pending[id], "no pending http request " .. tostring(id))
    http_pending[id] = { done = true, result = { status = status, body = body or "", error = error or "" } }
end

local ws_calls = {}
local ws_conns = {}
local ws_next = 1
local ws_fail_open = nil
local ws_closed_ids = {}
ws = {
    open = function(url)
        ws_calls[#ws_calls + 1] = { url = url, at = now }
        if ws_fail_open then return nil, ws_fail_open end
        local id = ws_next; ws_next = ws_next + 1
        ws_conns[id] = { url = url, status = "connecting", err = "", frames = {}, closed = 0 }
        return id
    end,
    send = function(id, data)
        local c = ws_conns[id]
        if not c or c.closed > 0 then return nil, "connection is closed" end
        return true
    end,
    poll = function(id)
        local c = ws_conns[id]
        if not c then return {}, "missing", "" end
        local frames = c.frames
        c.frames = {}
        return frames, c.status, c.err
    end,
    status = function(id)
        local c = ws_conns[id]
        if not c then return false, "missing", "" end
        return true, c.status, c.err
    end,
    close = function(id)
        local c = ws_conns[id]
        if not c then return false end
        c.closed = c.closed + 1
        ws_closed_ids[#ws_closed_ids + 1] = id
        return true
    end,
    active = function()
        local n = 0
        for _, c in pairs(ws_conns) do if c.closed == 0 then n = n + 1 end end
        return n
    end,
}
local function push_ws_frame(id, text)
    local c = assert(ws_conns[id], "no ws connection")
    c.frames[#c.frames + 1] = text
end
local function set_ws_status(id, status, err)
    local c = assert(ws_conns[id], "no ws connection")
    c.status, c.err = status, err or ""
end
local function count_ws_opens()
    local n = 0
    for _, c in ipairs(ws_calls) do n = n + 1 end
    return n
end

local emitted = {}
local handlers = {}
modloader = {
    time_ms = function() return now end,
    data_path = function(name) return tmp .. "/data/" .. name end,
    mods_dir = function() return tmp .. "/mods" end,
    emit = function(name, ...)
        emitted[#emitted + 1] = { name = name, args = { ... } }
        return 1
    end,
    on = function(name, fn) handlers[name] = handlers[name] or {}; handlers[name][#handlers[name] + 1] = fn; return #handlers[name] end,
}
local function step(mod, ms)
    now = now + (ms or 0)
    mod.on_frame(0.016)
end
local function welcome(id, sid)
    return string.format('{"metadata":{"message_type":"session_welcome"},"payload":{"session":{"id":%q}}}', sid)
end
local function notification(title_json)
    return '{"metadata":{"message_type":"notification"},"payload":{"subscription":{"type":"channel.channel_points_custom_reward_redemption.add"},' ..
        '"event":{"reward":{"title":' .. title_json .. '}}}}'
end

local SECRET = "oauth-secret-TOKEN-1234567890"
local CLIENT = "client-id-abcdef"

-- ---- 1. default disabled config ----
write_cfg("")  -- missing/empty file: defaults load (Enabled off)
local mod = dofile(root .. "/mods/twitch_controls.lua")
mod.init()
step(mod)
local snap = mod.test_snapshot()
eq(snap.enabled, false, "disabled by default")
eq(snap.status, "disabled", "status disabled")
eq(#ws_calls, 0, "no websocket when disabled")
check(log_has("Twitch controls: disabled (Enabled=0)"), "disabled logged")
step(mod)
local disabled_count = 0
for _, l in ipairs(logs) do if l:find("disabled (Enabled=0)", 1, true) then disabled_count = disabled_count + 1 end end
eq(disabled_count, 1, "disabled logged once")

-- ---- 2. enabled without credentials ----
local cfg = mod.config()
cfg.Enabled = true
step(mod)
snap = mod.test_snapshot()
eq(snap.status, "missing credentials", "missing credentials status")
eq(#ws_calls, 0, "no websocket without credentials")
check(log_has("OAuthToken/ClientId/BroadcasterUserId are not all set"), "missing credentials logged")
step(mod)
local missing_count = 0
for _, l in ipairs(logs) do if l:find("are not all set", 1, true) then missing_count = missing_count + 1 end end
eq(missing_count, 1, "missing credentials logged once")

-- ---- 3. full config: connect, welcome, subscription ----
cfg.OAuthToken = SECRET
cfg.ClientId = CLIENT
cfg.BroadcasterUserId = "424242"
cfg.EventsubUrl = "ws://127.0.0.1:9001/ws"
cfg.HelixUrl = "http://127.0.0.1:9001/helix/eventsub/subscriptions"
step(mod)
snap = mod.test_snapshot()
eq(#ws_calls, 1, "websocket opened after config")
eq(ws_calls[1].url, cfg.EventsubUrl, "eventsub url used")
eq(snap.status, "connecting", "connecting status")
eq(snap.ws_state, "connecting", "ws_state connecting")
local ws1 = snap.ws_id
check(ws1 ~= nil, "ws id present")
check(logs_contain(SECRET) == nil, "secret token never logged")
check(logs_contain(CLIENT) == nil, "client id never logged")
check(not log_has("424242"), "broadcaster id value not logged")
check(log_has("Reward 'Reverse My Controls' -> Effect 'JoystickReversal'"), "mapping logged")
check(log_has("token set=1 client id set=1 broadcaster id set=1"), "credential presence logged")

-- unexpected first message before welcome -> reconnect in 5 s
set_ws_status(ws1, "open")
push_ws_frame(ws1, notification('"Reverse My Controls"'))
step(mod, 10)
snap = mod.test_snapshot()
eq(snap.ws_id, nil, "ws closed after unexpected first message")
eq(snap.status, "reconnecting", "protocol failure schedules retry")
check(log_has("unexpected first message (expected session_welcome)"), "unexpected first message logged")
check(ws_conns[ws1].closed >= 1, "old ws handle closed")
local opens_before = #ws_calls
step(mod, 4999)
eq(#ws_calls, opens_before, "no reconnect before 5 s")
step(mod, 2)
eq(#ws_calls, opens_before + 1, "reconnect after 5 s")
snap = mod.test_snapshot()
local ws2 = snap.ws_id
check(ws2 ~= nil and ws2 ~= ws1, "new ws connection")
set_ws_status(ws2, "open")
push_ws_frame(ws2, welcome(ws2, "sess-1"))
step(mod, 10)
snap = mod.test_snapshot()
eq(snap.got_welcome, true, "welcome processed")
eq(snap.session_id, "sess-1", "session id stored")
eq(snap.status, "creating subscription", "subscription request started")
eq(#http_calls, 1, "one helix request")
local req = http_calls[1]
eq(req.method, "POST", "helix method")
eq(req.url, cfg.HelixUrl, "helix url")
check(req.headers["Authorization"] == "Bearer " .. SECRET, "authorization header")
check(req.headers["Client-Id"] == CLIENT, "client id header")
check(req.headers["Content-Type"] == "application/json", "content type header")
check(req.body:find('"type":"channel.channel_points_custom_reward_redemption.add"', 1, true) ~= nil, "subscription type")
check(req.body:find('"version":"1"', 1, true) ~= nil, "subscription version")
check(req.body:find('"broadcaster_user_id":"424242"', 1, true) ~= nil, "broadcaster condition")
check(req.body:find('"method":"websocket"', 1, true) ~= nil, "transport method")
check(req.body:find('"session_id":"sess-1"', 1, true) ~= nil, "transport session id")
check(logs_contain(SECRET) == nil, "token still never logged after subscription")
check(logs_contain(CLIENT) == nil, "client id still never logged after subscription")
local hid1 = snap.http_id
check(hid1 ~= nil, "http handle present")

-- HTTP pending for a step, then 202
step(mod, 10)
eq(mod.test_snapshot().http_id, hid1, "http pending keeps handle")
resolve_http(hid1, 202, '{"data":[{"id":"sub-1"}]}')
step(mod, 10)
snap = mod.test_snapshot()
eq(snap.subscribed, true, "subscribed after 202")
eq(snap.status, "subscribed", "status subscribed")
eq(snap.http_id, nil, "http handle cleared")
check(log_has("subscription created (HTTP 202)"), "HTTP 202 logged")

-- notification: trimmed / case-insensitive reward title triggers mapped effect
push_ws_frame(ws2, notification('"  reverse my controls  "'))
step(mod, 10)
snap = mod.test_snapshot()
eq(snap.trigger_count, 1, "notification triggered once")
eq(snap.last_trigger.effect, "JoystickReversal", "mapped effect recorded")
check(snap.last_trigger.reward == "reverse my controls", "reward trimmed for log/state")
eq(#emitted, 1, "effect event emitted")
eq(emitted[1].name, "effects.trigger", "event name")
eq(emitted[1].args[1], "JoystickReversal", "effect id emitted")
eq(emitted[1].args[2], "twitch", "source emitted")
check(log_has("Twitch controls: Reward 'reverse my controls' -> Effect 'JoystickReversal'"), "reward log")
eq(mod.test_match_reward("  REVERSE MY CONTROLS "), "JoystickReversal", "test_match_reward case/trim")

-- live mapping change without reconnect; JSON escapes and unicode surrogate pair
local opens_now = #ws_calls
cfg.MappingCount = 3
cfg.Reward2 = 'Quote "Test" \\ path'
cfg.Effect2 = "Invert"
cfg.Reward3 = "Smile " .. utf8.char(0x1F600)
cfg.Effect3 = "NoColor"
step(mod, 10)
eq(#ws_calls, opens_now, "mapping-only config change does not reconnect")
push_ws_frame(ws2, notification('"Quote \\"Test\\" \\\\ path"'))
step(mod, 10)
eq(#emitted, 2, "escaped title triggered")
eq(emitted[2].args[1], "Invert", "second mapping effect")
push_ws_frame(ws2, notification('"Smile \\ud83d\\ude00"'))
step(mod, 10)
eq(#emitted, 3, "surrogate escape title triggered")
eq(emitted[3].args[1], "NoColor", "third mapping effect")
check(mod.test_match_reward("unknown reward") == nil, "unknown mapping nil")

-- unknown reward, missing title, malformed JSON, keepalive
push_ws_frame(ws2, notification('"Not Configured"'))
push_ws_frame(ws2, '{"metadata":{"message_type":"notification"},"payload":{"event":{}}}')
push_ws_frame(ws2, "{not json")
push_ws_frame(ws2, '{"metadata":{"message_type":"session_keepalive"},"payload":{}}')
step(mod, 10)
eq(#emitted, 3, "unknown/malformed notifications do not trigger")
check(log_has("has no configured effect mapping -- ignoring"), "unmatched reward logged")
check(log_has("notification message had no reward title field"), "missing title logged")
check(log_has("ignoring malformed WebSocket message"), "malformed JSON logged")
eq(mod.test_snapshot().status, "subscribed", "keepalive keeps subscribed status")

-- settings page renders fields, writes config, reconnect button, reset defaults
local ui_calls = {}
local ui_values = {}
local ui = {}
local function mk_ui()
    for _, name in ipairs { "section", "hint", "space", "label" } do
        ui[name] = function(...) ui_calls[#ui_calls + 1] = { name, ... } end
    end
    ui.checkbox_row = function(label, v) ui_calls[#ui_calls + 1] = { "checkbox", label, v }; return ui_values.checkbox or v end
    ui.text_row = function(label, v, max) ui_calls[#ui_calls + 1] = { "text", label, v, max }; return ui_values[label] or v end
    ui.prop_int_row = function(label, v, lo, hi, st) ui_calls[#ui_calls + 1] = { "int", label, v, lo, hi, st }; return ui_values[label] or v end
    ui.button_row = function(label) ui_calls[#ui_calls + 1] = { "button", label }; return ui_values.buttons and ui_values.buttons[label] or false end
end
mk_ui()
mod.page_render(ui)
check(#ui_calls > 0, "settings page draws")
local saw_token_field, saw_reward_field, saw_effect_field = false, false, false
for _, c in ipairs(ui_calls) do
    if c[1] == "text" and c[2] == "OAuth token" then saw_token_field = true; eq(c[4], 512, "token field max") end
    if c[1] == "text" and c[2] == "Reward 1 title" then saw_reward_field = true end
    if c[1] == "text" and c[2] == "Effect 1 (name or alias)" then saw_effect_field = true end
end
check(saw_token_field and saw_reward_field and saw_effect_field, "settings fields present")
local saved = read_cfg()
check(saved and saved:find("ClientId=" .. CLIENT, 1, true) ~= nil, "settings kept config file")
check(saved and saved:find("OAuthToken=" .. SECRET, 1, true) ~= nil, "settings persisted token to config file")
eq(#ws_calls, opens_now, "rendering settings page does not reconnect")

ui_values = { buttons = { ["Reconnect now"] = true } }
ui_calls = {}
mod.page_render(ui)
check(log_has("Twitch controls: reconnect requested"), "reconnect button logged")
check(ws_conns[ws2].closed >= 1, "reconnect button closes old ws")
snap = mod.test_snapshot()
eq(snap.ws_id, nil, "ws handle cleared by reconnect button")

-- reconnect after button: immediate next frame opens; test disconnect error retry after welcome = 2 s
ui_values = {}
step(mod, 10)
snap = mod.test_snapshot()
check(snap.ws_id ~= nil, "reconnected immediately on next frame")
local ws3 = snap.ws_id
ws_conns[ws3].status = "open"
push_ws_frame(ws3, welcome(ws3, "sess-2"))
step(mod, 10)
snap = mod.test_snapshot()
local hid2 = snap.http_id
check(hid2 ~= nil, "second subscription created")
-- non-202 response keeps connection, logs status only
resolve_http(hid2, 401, '{"error":"Unauthorized"}', "")
step(mod, 10)
snap = mod.test_snapshot()
eq(snap.subscribed, false, "subscription failed on 401")
check(snap.status:find("subscription failed", 1, true) ~= nil, "status notes subscription failure")
check(log_has("subscription creation failed (HTTP 401)"), "HTTP 401 logged")
check(not log_has("Unauthorized"), "response body not logged")

-- websocket error after welcome -> 2 s retry
set_ws_status(ws3, "error", "boom")
step(mod, 10)
snap = mod.test_snapshot()
eq(snap.ws_id, nil, "ws cleared after error")
check(log_has("WebSocket error: boom"), "ws error logged")
opens_before = #ws_calls
step(mod, 1999)
eq(#ws_calls, opens_before, "no reconnect before 2 s after disconnect")
step(mod, 2)
eq(#ws_calls, opens_before + 1, "reconnect after 2 s")
snap = mod.test_snapshot()
local ws4 = snap.ws_id
-- error before welcome -> 5 s retry
set_ws_status(ws4, "error", "refused")
step(mod, 10)
opens_before = #ws_calls
step(mod, 4999)
eq(#ws_calls, opens_before, "no reconnect before 5 s after connect failure")
step(mod, 2)
eq(#ws_calls, opens_before + 1, "reconnect after 5 s after connect failure")
snap = mod.test_snapshot()
local ws5 = snap.ws_id

-- welcome timeout after 15 s open without welcome
set_ws_status(ws5, "open")
step(mod, 10)
opens_before = #ws_calls
step(mod, 14900)
eq(#ws_calls, opens_before, "no timeout reconnect before 15 s welcome timeout")
step(mod, 200)
check(log_has("timed out waiting for session_welcome"), "welcome timeout logged")
eq(#ws_calls, opens_before, "welcome timeout schedules a 5 s retry")
step(mod, 4999)
eq(#ws_calls, opens_before, "no reconnect before 5 s after welcome timeout")
step(mod, 2)
eq(#ws_calls, opens_before + 1, "reconnect after welcome timeout + 5 s")
snap = mod.test_snapshot()
local ws6 = snap.ws_id

-- session_reconnect -> 1 s retry from scratch
set_ws_status(ws6, "open")
push_ws_frame(ws6, welcome(ws6, "sess-3"))
step(mod, 10)
push_ws_frame(ws6, '{"metadata":{"message_type":"session_reconnect"},"payload":{"session":{"id":"sess-3","reconnect_url":"wss://other.example/ws"}}}')
step(mod, 10)
snap = mod.test_snapshot()
eq(snap.ws_id, nil, "session_reconnect closes current connection")
eq(snap.http_id, nil, "session_reconnect closes pending subscription")
check(snap.status:find("requested by Twitch", 1, true) ~= nil, "reconnect status")
check(log_has("Twitch controls: Twitch requested a reconnect"), "reconnect logged")
opens_before = #ws_calls
step(mod, 999)
eq(#ws_calls, opens_before, "session_reconnect waits 1 s")
step(mod, 2)
eq(#ws_calls, opens_before + 1, "session_reconnect reconnects after 1 s")
snap = mod.test_snapshot()
local ws7 = snap.ws_id
-- new session gets a new welcome and subscription request
set_ws_status(ws7, "open")
push_ws_frame(ws7, welcome(ws7, "sess-4"))
step(mod, 10)
snap = mod.test_snapshot()
check(snap.http_id ~= nil, "subscription recreated on new session")
check(#http_calls >= 3, "third helix request")
-- unload closes active handles
local pending_hid = snap.http_id
mod.on_unload()
eq(ws_conns[ws7].closed >= 1, true, "unload closes websocket")
check(http_pending[pending_hid] == nil, "unload cancels pending http")
eq(mod.test_snapshot().status, "unloaded", "unloaded status")

-- credentials still absent from every log line
check(logs_contain(SECRET) == nil, "secret token never logged across whole test")
check(logs_contain(CLIENT) == nil, "client id never logged across whole test")

-- ---- 4. platform unavailable + config change clears it ----
logs = {}; emitted = {}; ws_calls = {}; http_calls = {}; ws_conns = {}; http_pending = {}; ws_closed_ids = {}
write_cfg("Enabled=1\nOAuthToken=" .. SECRET .. "\nClientId=" .. CLIENT .. "\nBroadcasterUserId=424242\n" ..
    "EventsubUrl=wss://eventsub.example/ws\nHelixUrl=https://api.example/sub\n")
ws_fail_open = "wss:// is not available on this platform (use ws:// for a local mock/proxy)"
local mod2 = dofile(root .. "/mods/twitch_controls.lua")
mod2.init()
step(mod2, 10)
snap = mod2.test_snapshot()
eq(snap.unsupported, true, "unsupported flagged")
check(snap.status:find("unavailable", 1, true) ~= nil, "unavailable status")
eq(#ws_calls, 1, "one failed open")
step(mod2, 10000)
eq(#ws_calls, 1, "no retry while platform unavailable")
check(log_has("Twitch controls: unavailable: "), "unavailable logged")
ws_fail_open = nil
local cfg2 = mod2.config()
cfg2.EventsubUrl = "ws://127.0.0.1:9002/ws"
step(mod2, 10)
snap = mod2.test_snapshot()
eq(snap.unsupported, false, "config change clears unavailable")
eq(#ws_calls, 2, "config change opens again")
local w2 = snap.ws_id
-- connect failure (non platform) schedules 5 s
ws_conns[w2].status = "error"; ws_conns[w2].err = "connection refused"
step(mod2, 10)
check(log_has("connect failed") or log_has("WebSocket error: connection refused"), "connect failure logged")
opens_before = #ws_calls
step(mod2, 4999)
eq(#ws_calls, opens_before, "connect failure retry waits 5 s")
step(mod2, 2)
eq(#ws_calls, opens_before + 1, "connect failure retries after 5 s")
mod2.on_unload()

if failures > 0 then
    io.stderr:write(string.format("TWITCH CONTROLS TESTS FAILED: %d failure(s)\n", failures))
    os.exit(1)
end
print("TWITCH CONTROLS TESTS PASSED")
