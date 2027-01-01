-- Podcast HUD (mad2musichud style): draws up to two lines, "Music: <track>" and "Podcast: <track>", at a
-- configurable position while the shared in-process media status is fresh. It loads independently of the
-- chaos mod and needs no background-music player: the music line appears only if a producer publishes the
-- music slot through require("media_status"). Without fresh status (3 s timeout) nothing is drawn.
local mod = { id = "podcast_hud", name = "Podcast HUD", version = "1.0" }

local settings = require("settings")
local media = require("media_status")

local DEFAULTS = { enabled = true, font_size = 16, x = 20, y = 230 }
local cfg = settings.load("podcast_hud.cfg", DEFAULTS)

local STALE_MS = 3000                    -- mad2musichud: no status packet in 3 s -> hidden
local COLOR_MUSIC = 0xFF96DCFF           -- RGB(150, 220, 255)
local COLOR_PODCAST = 0xFFFFC83C         -- RGB(255, 200, 60)

local function clamp_int(v, lo, hi, default)
    v = tonumber(v)
    if not v then return default end
    v = math.floor(v)
    if v < lo then return lo end
    if v > hi then return hi end
    return v
end

local function sanitize()
    cfg.enabled = cfg.enabled ~= false
    cfg.font_size = clamp_int(cfg.font_size, 8, 96, DEFAULTS.font_size)
    cfg.x = clamp_int(cfg.x, 0, 4000, DEFAULTS.x)
    cfg.y = clamp_int(cfg.y, 0, 4000, DEFAULTS.y)
end
sanitize()

-- Built-in HUD text is an 8x12 bitmap font; map the configured pixel height to whole text scales
-- (16 -> 1, 24 -> 2, 36 -> 3), and keep the source's 6 px extra line spacing.
local function text_scale()
    return math.max(1, math.min(8, math.floor((cfg.font_size + 6) / 12)))
end

function mod.init()
    sanitize()
    log(string.format("Podcast HUD: enabled=%s font_size=%d x=%d y=%d",
        cfg.enabled and "true" or "false", cfg.font_size, cfg.x, cfg.y))
end

function mod.on_frame(dt) end

function mod.on_hud(hud, w, h)
    if not cfg.enabled then return end
    local snap = media.snapshot(modloader.time_ms(), STALE_MS)
    local lines, colors = {}, {}
    if snap.music.playing then
        lines[#lines + 1] = "Music: " .. (snap.music.track ~= "" and snap.music.track or "(unknown)")
        colors[#colors + 1] = COLOR_MUSIC
    end
    if snap.podcast.playing then
        lines[#lines + 1] = "Podcast: " .. (snap.podcast.track ~= "" and snap.podcast.track or "(unknown)")
        colors[#colors + 1] = COLOR_PODCAST
    end
    if #lines == 0 then return end
    local scale = text_scale()
    local line_height = 12 * scale + 6
    for i, line in ipairs(lines) do
        hud.text(cfg.x, cfg.y + (i - 1) * line_height, line, colors[i], scale, true)
    end
end

-- Test hooks (also usable from a test mod): inject/clear status with an explicit clock, inspect the
-- current snapshot. Production updates flow from require("media_status").publish.
function mod.test_inject(snapshot, now_ms)
    return media.inject(snapshot, now_ms)
end

function mod.test_clear(slot, now_ms)
    return media.clear(slot, now_ms)
end

function mod.test_snapshot(now_ms)
    return media.snapshot(now_ms, STALE_MS)
end

function mod.status()
    return media.snapshot(modloader.time_ms(), STALE_MS)
end

function mod.page_render(ui)
    ui.section("Podcast HUD (mad2musichud style)")
    ui.hint("Shows the podcast slot (and the music slot when a producer publishes it) while fresh status is available. Status older than 3 s hides both lines.", 40)
    cfg.enabled = ui.checkbox_row("Enabled", cfg.enabled)
    local v = ui.prop_int_row("Font size", cfg.font_size, 8, 96, 1); if v ~= cfg.font_size then cfg.font_size = v end
    v = ui.prop_int_row("X position", cfg.x, 0, 4000, 1); if v ~= cfg.x then cfg.x = v end
    v = ui.prop_int_row("Y position", cfg.y, 0, 4000, 1); if v ~= cfg.y then cfg.y = v end
    sanitize()
    local snap = media.snapshot(modloader.time_ms(), STALE_MS)
    local state = "hidden"
    local parts = {}
    if snap.music.playing then parts[#parts + 1] = "Music: " .. (snap.music.track ~= "" and snap.music.track or "(unknown)") end
    if snap.podcast.playing then parts[#parts + 1] = "Podcast: " .. (snap.podcast.track ~= "" and snap.podcast.track or "(unknown)") end
    if #parts > 0 then state = table.concat(parts, " / ") end
    ui.label("Now: " .. state)
    ui.space(4)
    if ui.button_row("Reset Podcast HUD defaults") then
        for k, val in pairs(DEFAULTS) do cfg[k] = val end
        sanitize()
    end
    if ui.button_row("Clear test status") then
        media.clear(nil)
    end
    settings.keep(cfg)
end

mod.page = { title = "Podcast HUD", render = mod.page_render }
mod.config = function() return cfg end
return mod
