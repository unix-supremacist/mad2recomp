-- Shared now-playing status between audio producers (Chaos Mode's PodcastBreak) and the Podcast HUD.
-- Load with require("media_status"). Pure Lua, one instance per game process; no excluded player process
-- or network socket is involved.
--
--   media.publish({ podcast = { playing = true, track = "episode" } })  -- refresh the status clock
--   media.clear("podcast")                                              -- stop showing the slot
--   local snap = media.snapshot(now_ms, stale_ms)                        -- copies; hidden once stale
--   local off = media.subscribe(function(snapshot) ... end)              -- called on changes
--
-- A published status stays fresh for stale_ms (default 3000 ms, as in mad2musichud). While a producer is
-- active it publishes again (heartbeat); without a heartbeat the snapshot hides all slots. The background
-- music slot is part of this interface for the HUD, although the recomp has no background-music player.

local M = {}

M.DEFAULT_STALE_MS = 3000
M.SLOTS = { "music", "podcast" }

local state = {
    music = { playing = false, track = "" },
    podcast = { playing = false, track = "" },
    updated_ms = nil,
}
local listeners = {}
local next_listener = 0

local function clock_ms()
    if modloader and modloader.time_ms then return modloader.time_ms() end
    return os.time() * 1000
end

local function clean_slot(info)
    if type(info) ~= "table" then return { playing = false, track = "" } end
    local track = type(info.track) == "string" and info.track or ""
    return { playing = info.playing == true, track = track }
end

local function copy_state()
    return {
        music = { playing = state.music.playing, track = state.music.track },
        podcast = { playing = state.podcast.playing, track = state.podcast.track },
    }
end

local function notify(snap)
    local ids = {}
    for id in pairs(listeners) do ids[#ids + 1] = id end
    table.sort(ids)
    for _, id in ipairs(ids) do
        local fn = listeners[id]
        if fn then
            local ok, err = pcall(fn, snap)
            if not ok and log then log("media_status listener error: " .. tostring(err)) end
        end
    end
end

function M.snapshot(now_ms, stale_ms)
    local now = tonumber(now_ms) or clock_ms()
    local stale = tonumber(stale_ms) or M.DEFAULT_STALE_MS
    if stale < 0 then stale = 0 end
    local fresh = state.updated_ms ~= nil and now >= state.updated_ms and (now - state.updated_ms) < stale
    local snap = copy_state()
    snap.fresh = fresh
    if not fresh then
        snap.music.playing, snap.music.track = false, ""
        snap.podcast.playing, snap.podcast.track = false, ""
    end
    return snap
end

function M.publish(info, now_ms)
    local now = tonumber(now_ms) or clock_ms()
    local changed = false
    if type(info) == "table" then
        for _, name in ipairs(M.SLOTS) do
            if info[name] ~= nil then
                local next_slot = clean_slot(info[name])
                local cur = state[name]
                if cur.playing ~= next_slot.playing or cur.track ~= next_slot.track then
                    cur.playing, cur.track = next_slot.playing, next_slot.track
                    changed = true
                end
            end
        end
    end
    state.updated_ms = now
    local snap = M.snapshot(now)
    if changed then notify(snap) end
    return snap
end

function M.set_podcast(playing, track, now_ms)
    return M.publish({ podcast = { playing = playing, track = track } }, now_ms)
end

function M.set_music(playing, track, now_ms)
    return M.publish({ music = { playing = playing, track = track } }, now_ms)
end

function M.clear(slot, now_ms)
    local info = {}
    if slot == nil then
        info.music = { playing = false, track = "" }
        info.podcast = { playing = false, track = "" }
    elseif slot == "music" or slot == "podcast" then
        info[slot] = { playing = false, track = "" }
    else
        error("media_status.clear: unknown slot " .. tostring(slot))
    end
    return M.publish(info, now_ms)
end

function M.subscribe(fn)
    if type(fn) ~= "function" then return nil end
    next_listener = next_listener + 1
    local id = next_listener
    listeners[id] = fn
    return function()
        listeners[id] = nil
    end
end

-- Test hook: inject a full or partial status update (same semantics as publish, explicit timestamp allowed).
function M.inject(info, now_ms)
    return M.publish(info, now_ms)
end

function M.reset()
    state.music.playing, state.music.track = false, ""
    state.podcast.playing, state.podcast.track = false, ""
    state.updated_ms = nil
    listeners = {}
    next_listener = 0
end

return M
