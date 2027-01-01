-- Headless checks for item 10.2: Twitch chat overlay Lua logic with a mock IRC server
-- (no game process or network): connect/login, PING/PONG, PRIVMSG parsing, RECONNECT,
-- message cap/lifetime pruning, emotes (PNG/GIF static+animated), layout and unload cleanup.

local root = arg[0]:match("^(.*)/tools/test/[^/]+$") or "."
package.path = root .. "/mods/lib/?.lua;" .. package.path

local failures = 0
local function check(cond, msg)
    if not cond then failures = failures + 1; io.stderr:write("FAIL: " .. tostring(msg) .. "\n") end
end
local function eq(a, b, msg)
    check(a == b, (msg or "") .. " (got " .. tostring(a) .. ", want " .. tostring(b) .. ")")
end

local tmp = os.tmpname(); os.remove(tmp)
assert(os.execute("mkdir -p '" .. tmp .. "/data'") == 0 or true)
local function write_file(path, text)
    local f = assert(io.open(path, "w")); f:write(text); f:close()
end

local now = 0
local logs = {}
function log(msg) logs[#logs + 1] = tostring(msg) end
local function log_has(substr)
    for _, l in ipairs(logs) do if l:find(substr, 1, true) then return true end end
    return false
end

local folder_entries = {}
local files_calls = {}
local image_files = {}
modloader = {
    time_ms = function() return now end,
    data_path = function(name) return tmp .. "/data/" .. name end,
    mods_dir = function() return tmp .. "/mods" end,
    files = function(folder, recursive)
        files_calls[#files_calls + 1] = { folder = folder, recursive = recursive }
        local out, src = {}, folder_entries[folder]
        if src then for i, v in ipairs(src) do out[i] = v end end
        return out
    end,
}

local load_image_calls = {}
gfx = {}
function gfx.load_image(path)
    load_image_calls[#load_image_calls + 1] = path
    local f = image_files[path]
    if not f then return nil, "cannot read file" end
    local frames, delays = {}, {}
    for i, fr in ipairs(f.frames) do frames[i] = fr.tex; delays[i] = fr.delay end
    return { frames = frames, delays = delays, w = f.w or 16, h = f.h or 16, count = #frames }
end

local server = {
    conns = {}, next_id = 1, events = {}, fail_connect = nil, fail_send = nil,
}
net = {}
function net.connect(host, port)
    server.events[#server.events + 1] = { "connect", host, port }
    if server.fail_connect then return nil, server.fail_connect end
    local id = server.next_id; server.next_id = server.next_id + 1
    server.conns[id] = { status = "connecting", err = "", lines = {}, out = "", connects = 0, closed = false }
    return id
end
function net.send(id, data)
    server.events[#server.events + 1] = { "send", id, data }
    local c = server.conns[id]
    if not c or c.closed then return nil, "connection is closed" end
    if server.fail_send then return nil, server.fail_send end
    c.out = c.out .. data
    return true
end
function net.poll(id)
    local c = server.conns[id]
    if not c then return {}, "closed" end
    local out = c.lines; c.lines = {}
    return out, c.status
end
function net.status(id)
    local c = server.conns[id]
    if not c then return "closed", "" end
    return c.status, c.err
end
function net.close(id)
    server.events[#server.events + 1] = { "close", id }
    local c = server.conns[id]; if c then c.closed = true; c.status = "closed" end
    return true
end

-- Load the mod once with an empty channel to check defaults and no connection.
local mod = dofile(root .. "/mods/twitch_chat.lua")
eq(mod.config().channel, "", "default channel empty")
mod.init()
mod.on_frame(0.016)
mod.on_frame(0.016)
local connects = 0
for _, e in ipairs(server.events) do if e[1] == "connect" then connects = connects + 1 end end
eq(connects, 0, "empty channel does not connect")
local hud_calls = { text = {}, image = {} }
local hud = {
    text = function(x, y, s, c, scale, outline) hud_calls.text[#hud_calls.text + 1] = { x = x, y = y, text = s, color = c, scale = scale, outline = outline } end,
    image = function(tex, x, y, w, h, tint) hud_calls.image[#hud_calls.image + 1] = { tex = tex, x = x, y = y, w = w, h = h, tint = tint } end,
    text_width = function(s, scale) return #s * 8 * (scale or 2) end,
}
mod.on_hud(hud, 640, 360)
eq(#hud_calls.text, 0, "empty channel draws nothing")

-- Configure channel and host/port through config file, reload the mod in a fresh Lua state:
-- dofile returns same module in this interpreter, so configure through the settings file and use a new module run?
-- Instead exercise the live config table (same as the settings page) and confirm reconnect.
local cfg = mod.config()
cfg.channel = "  #MyChan  "
cfg.host = "127.0.0.1"
cfg.port = 6667
cfg.max_messages = 3
cfg.message_lifetime_seconds = 10
cfg.emotes_dir = "emotes"
mod.on_frame(0.016)  -- sync config and connect
eq(#server.events > 0 and server.events[1][1], "connect", "connects after channel set")
eq(server.events[1][2], "127.0.0.1", "host used")
eq(server.events[1][3], 6667, "port used")
local id = server.next_id - 1
eq(server.conns[id].status, "connecting", "connection starts connecting")
local function last_out() return server.conns[id] and server.conns[id].out or "" end
mod.on_frame(0.016)
eq(last_out(), "", "no login before TCP connected status")

-- TCP connected: sends PASS/NICK/JOIN and system connected message
server.conns[id].status = "connected"
mod.on_frame(0.016)
check(last_out():find("PASS oauth:justinfan\r\n", 1, true) ~= nil, "sends anonymous PASS")
check(last_out():find("NICK justinfan%d%d%d%d%d%d\r\n") ~= nil, "sends justinfan nick")
check(last_out():find("JOIN #mychan\r\n", 1, true) ~= nil, "joins sanitized lowercase channel")
local msgs = mod.test_snapshot()
eq(#msgs, 2, "connecting + connected system messages")
check(msgs[1].system and msgs[1].text == "Connecting to #mychan...", "connecting system text")
check(msgs[2].system and msgs[2].text == "Connected to #mychan", "connected system text")

-- PING -> PONG; PRIVMSG parsing with punctuation and emote word
server.conns[id].lines = {
    "PING :tmi.twitch.tv",
    ":alice!alice@alice.tmi.twitch.tv PRIVMSG #mychan :hello Kappa",
    ":bob!bob@bob.tmi.twitch.tv PRIVMSG #mychan :second message",
}
mod.on_frame(0.016)
check(last_out():find("PONG :tmi.twitch.tv\r\n", 1, true) ~= nil, "answers PING with PONG")
msgs = mod.test_snapshot()
-- cap=3: connected + alice + bob
eq(#msgs, 3, "message cap keeps newest 3")
check(msgs[2].user == "alice" and msgs[2].text == "hello Kappa", "alice PRIVMSG parsed")
check(msgs[3].user == "bob" and msgs[3].text == "second message", "bob PRIVMSG parsed")
check(log_has("Twitch chat: alice: hello Kappa"), "chat logged")

-- Emote scan and PNG/GIF frames (direct test hook)
folder_entries["emotes"] = { "Kappa.PNG", "PogChamp.gif", "ignored.webp", "readme.txt" }
image_files["data/emotes/Kappa.PNG"] = { frames = { { tex = 101, delay = 0 } }, w = 20, h = 10 }
image_files["data/emotes/PogChamp.gif"] = { frames = { { tex = 201, delay = 100 }, { tex = 202, delay = 200 } }, w = 16, h = 16 }
local tex, total = mod.test_emote_frame("kappa", 1000)
eq(tex, 101, "case-insensitive PNG emote")
check(total ~= nil, "static emote total present")
-- animated GIF: frame delays 100/200, total = 300
tex, total = mod.test_emote_frame("PogChamp", 0)
eq(tex, 201, "gif frame at t=0")
eq(total, 300, "gif total delay")
tex = mod.test_emote_frame("pogchamp", 99)
eq(tex, 201, "gif frame before first boundary")
tex = mod.test_emote_frame("pogchamp", 100)
eq(tex, 202, "gif frame after 100 ms")
local before_loads = #load_image_calls
tex = mod.test_emote_frame("POGCHAMP", 299)
eq(tex, 202, "gif second frame until 300 ms")
tex = mod.test_emote_frame("POGCHAMP", 300)
eq(tex, 201, "gif loops back to first frame")
eq(#load_image_calls, before_loads, "emote frames cached")
check(log_has(".webp emote files are not supported"), "warns once about .webp")
eq(mod.test_emote_frame("unknown"), nil, "missing emote is nil")

-- HUD layout: default 640x360 -> panel x=270, header at 278,28, purple; line height = max(18, 16+4) = 20.
-- Message list has 3 entries (cap): connected system, alice, bob.
hud_calls.text, hud_calls.image = {}, {}
now = 1500
mod.on_hud(hud, 640, 360)
check(#hud_calls.text >= 4, "draws header and messages")
eq(hud_calls.text[1].text, "Twitch Chat (#mychan):", "header text")
eq(hud_calls.text[1].x, 278, "header x")
eq(hud_calls.text[1].y, 28, "header y")
eq(hud_calls.text[1].color, 0xFFA970FF, "header purple")
-- system message "* Connected to #mychan" at y=48 in gold
check(hud_calls.text[2].text == "* ", "system prefix")
eq(hud_calls.text[2].x, 278, "system prefix x")
eq(hud_calls.text[2].y, 48, "system prefix y")
eq(hud_calls.text[2].color, 0xFFFFD700, "system gold")
-- Next line is alice at y=68: "alice: " purple, "hello " white, then Kappa image.
local alice_prefix, alice_y
for _, t in ipairs(hud_calls.text) do
    if t.text == "alice: " then alice_prefix = t; alice_y = t.y end
end
check(alice_prefix ~= nil, "alice prefix")
if alice_prefix then
    eq(alice_prefix.x, 278, "prefix x")
    eq(alice_prefix.color, 0xFFA970FF, "prefix purple")
    eq(alice_y, 68, "prefix y")
end
local hello, hello_y, hello_x
for _, t in ipairs(hud_calls.text) do
    if t.text == "hello " then hello = t; hello_x = t.x; hello_y = t.y end
end
check(hello ~= nil, "alice word drawn")
if hello then eq(hello.color, 0xFFFFFFFF, "message text white") end
-- "alice: " is 7 chars -> 56 px; "hello " 6 chars -> 48 px; emote x = 278 + 56 + 48 = 382
local found_img = false
for _, im in ipairs(hud_calls.image) do
    if im.tex == 101 then
        found_img = true
        eq(im.x, 278 + 7 * 8 + 6 * 8, "emote x after prefix and word")
        eq(im.y, 68 - 2, "emote y")
        eq(im.w, 16, "emote width default 16")
    end
end
check(found_img, "PNG emote drawn inline")

-- Lifetime pruning: after > 10 s without new messages all old messages (including system) expire
now = 1500 + 10001
mod.on_frame(0.016)
msgs = mod.test_snapshot()
eq(#msgs, 0, "quiet period prunes stale messages")

-- RECONNECT: server requests reconnect, overlay schedules 1 s retry and logs/system message
server.conns[id].status = "connected"
server.conns[id].lines = { ":tmi.twitch.tv RECONNECT" }
mod.on_frame(0.016)
msgs = mod.test_snapshot()
eq(#msgs, 1, "reconnect system message")
check(msgs[1].text == "Reconnecting (requested by Twitch)...", "reconnect text")
check(server.conns[id].closed, "old connection closed on RECONNECT")
local connects_before = 0
for _, e in ipairs(server.events) do if e[1] == "connect" then connects_before = connects_before + 1 end end
now = now + 999
mod.on_frame(0.016)
local connects_mid = 0
for _, e in ipairs(server.events) do if e[1] == "connect" then connects_mid = connects_mid + 1 end end
eq(connects_mid, connects_before, "no reconnect before 1 s")
now = now + 2
mod.on_frame(0.016)
local connects_after = 0
for _, e in ipairs(server.events) do if e[1] == "connect" then connects_after = connects_after + 1 end end
eq(connects_after, connects_before + 1, "reconnects after 1 s")

-- Connect failure retries in 5 s with the source's status messages
local new_id = server.next_id - 1
server.conns[new_id].status = "error"
server.conns[new_id].err = "connect failed (Connection refused)"
mod.on_frame(0.016)
msgs = mod.test_snapshot()
check(msgs[#msgs].system and msgs[#msgs].text == "Connection failed, retrying in 5s...", "failed status message")
local cb = connects_after
now = now + 4999
mod.on_frame(0.016)
local cm = 0; for _, e in ipairs(server.events) do if e[1] == "connect" then cm = cm + 1 end end
eq(cm, cb, "no connect retry before 5 s")
now = now + 1
mod.on_frame(0.016)
cm = 0; for _, e in ipairs(server.events) do if e[1] == "connect" then cm = cm + 1 end end
eq(cm, cb + 1, "connect retry after 5 s")

-- Disconnect (closed status) retries in 2 s
local cur_id = server.next_id - 1
server.conns[cur_id].status = "connected"
mod.on_frame(0.016)
server.conns[cur_id].status = "closed"
mod.on_frame(0.016)
msgs = mod.test_snapshot()
check(msgs[#msgs].text == "Disconnected, reconnecting in 2s...", "disconnected status message")
local cd = cm
now = now + 1999
mod.on_frame(0.016)
local c2 = 0; for _, e in ipairs(server.events) do if e[1] == "connect" then c2 = c2 + 1 end end
eq(c2, cd, "no disconnect retry before 2 s")
now = now + 1
mod.on_frame(0.016)
c2 = 0; for _, e in ipairs(server.events) do if e[1] == "connect" then c2 = c2 + 1 end end
eq(c2, cd + 1, "disconnect retry after 2 s")

-- Wrap indent check: narrow width, two long words -> second wrapped to baseX+16
local cfg2 = mod.config()
cfg2.width = 80
cfg2.channel = "mychan"  -- unchanged
-- clear messages and feed a wrapped message through mock connection
local wid = server.next_id - 1
server.conns[wid].status = "connected"
server.conns[wid].lines = { ":u!u@u PRIVMSG #mychan :aaaaaaaaaa bbbbbbbbbb" }
mod.on_frame(0.016)
hud_calls.text, hud_calls.image = {}, {}
mod.on_hud(hud, 640, 360)
local wrapped
for _, t in ipairs(hud_calls.text) do
    if t.text == "bbbbbbbbbb" then wrapped = t end
end
check(wrapped ~= nil, "wrapped word drawn")
if wrapped then
    eq(wrapped.x, 640 - 80 - 20 + 8 + 16, "wrapped continuation indent")
end

-- Unload closes the active connection and clears messages
mod.on_unload()
local active_closed = server.conns[wid] and server.conns[wid].closed or false
check(active_closed, "unload closes connection")
msgs = mod.test_snapshot()
eq(#msgs, 0, "unload clears messages")
mod.on_frame(0.016)
eq(#logs > 0 and log_has("Twitch chat: unloaded"), true, "unload logged")

-- Config file parsing / sanitize on fresh module load with channel from file (new Lua env not available;
-- check settings defaults are loaded from disk by writing cfg and checking defaults/sanitize via page).
write_file(tmp .. "/data/twitch_chat.cfg", "channel=#Bad Chan!!\nmax_messages=999\nfont_size=1\nwidth=20\nport=70000\n")
local mod2 = dofile(root .. "/mods/twitch_chat.lua")
local c2 = mod2.config()
c2.channel = "#Bad Chan!!" -- settings.load sanitizes nothing itself; sanitize runs in mod.init
mod2.init()
eq(c2.channel, "badchan", "sanitized channel")
eq(c2.max_messages, 100, "clamped max messages")
eq(c2.font_size, 8, "clamped font size")
eq(c2.width, 80, "clamped width")
eq(c2.port, 65535, "clamped port")
eq(c2.message_lifetime_seconds, 120, "default lifetime from DEFAULTS")

if failures == 0 then
    print("TWITCH CHAT TESTS PASSED")
    os.remove(tmp .. "/data/twitch_chat.cfg")
    os.remove(tmp)
else
    io.stderr:write(failures .. " failure(s)\n")
    os.exit(1)
end
