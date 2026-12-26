-- Shared level-tracking library (not a mod; load with require("level")).
--
-- Tracks the game's current level from the runtime's generic "file_open"
-- engine event: every .bld archive under Content/Streams/win/ other than
-- global.bld updates the current level to its basename (e.g. TITLE,
-- ISLANDFEVER, BRAVENEWWILD). This is the same signal mad2levelredirectmod
-- uses upstream, built entirely from public Lua APIs: generic events,
-- event history for late-loaded mods, and a persistent subscription so the
-- tracker keeps working while individual mods are reloaded or disabled.
--
-- Usage:
--   local level = require("level")
--   level.current()   -- raw archive basename (case preserved), or nil
--   level.lower()     -- lowercase basename, or nil
--   level.is("title") -- case-insensitive comparison
--
-- Mods that need to react to changes can compare level.current() against
-- their cached value in on_frame.

local M = {}

local current = nil

local function level_from_path(path)
    if type(path) ~= "string" then return nil end
    local lower = path:lower()
    local marker = "/streams/win/"
    local pos = lower:find(marker, 1, true)
    local rel
    if pos then
        rel = path:sub(pos + #marker)
    else
        marker = "streams/win/"
        pos = lower:find(marker, 1, true)
        if not pos then return nil end
        rel = path:sub(pos + #marker)
    end
    if rel == "" or rel:find("/", 1, true) then return nil end
    local lowrel = rel:lower()
    if lowrel:sub(-4) ~= ".bld" then return nil end
    local base = rel:sub(1, #rel - 4)
    if base == "" or base:lower() == "global" then return nil end
    return base
end

local function apply_level(name)
    if name == current then return end
    current = name
    M._seq = (M._seq or 0) + 1
end

local function on_file_open(path)
    local name = level_from_path(path)
    if name then apply_level(name) end
end

-- Catch up on events that happened before this library was first required
-- (for example when a mod is enabled live after the title archive loaded).
local ok, hist = pcall(modloader.events, "file_open")
if ok and type(hist) == "table" then
    for _, ev in ipairs(hist) do
        if type(ev) == "table" and ev.data then on_file_open(ev.data) end
    end
end
modloader.on("file_open", on_file_open, true)

function M.current() return current end
function M.lower() return current and current:lower() or nil end
function M.is(name)
    return type(name) == "string" and current ~= nil and current:lower() == name:lower()
end
function M.parse_path(path) return level_from_path(path) end

return M
