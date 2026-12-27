-- Shared effects registry/timer library (not a mod; load with require("effects")).
--
-- Usage:
--   local Effects = require("effects")
--   local effects = Effects.new()          -- one independent registry per owner
--   effects.register({
--       name = "MyEffect", display = "My Effect", weight = 10,
--       min_ms = 10000, max_ms = 20000,
--       apply = function(e, effects) ... end,   -- start / re-apply (replace layers!)
--       clear = function(e, effects) ... end,   -- optional; if present effect is timed
--       tick  = function(e, effects, now_ms) ... end, -- optional per-frame work
--   })
--   effects.trigger("MyEffect")            -- apply + schedule clear after random duration
--   effects.tick()                         -- call every on_frame to expire effects
--   effects.active()                       -- sorted display names of active effects
--   effects.pick_weighted()                -- weighted random name (0 = excluded)
--
-- Re-triggering an active effect calls apply() again and resets its expiry
-- (matching mad2effects); effect implementations must replace their previous
-- override layers rather than stacking new ones. Effects with no clear()
-- are instantaneous and never appear in active().

local M = {}

-- shuffle mods put a table here, { ready = function, deal = function }, so that the chaos mode can have them deal anew
M.dealers = {}

local function now_ms()
    return modloader.time_ms()
end

-- clock: a function that returns the time in ms the effects run by; without one the real time
function M.new(clock)
    local now_ms = clock or now_ms
    local entries = {}  -- name -> descriptor
    local active = {}   -- name -> { effect = desc, expires_at = ms }
    local api = {}

    local function rand_range(lo, hi)
        lo = math.floor(tonumber(lo) or 0)
        hi = math.floor(tonumber(hi) or lo)
        if hi < lo then hi = lo end
        if hi <= lo then return lo end
        return lo + math.random(0, hi - lo)
    end

    function api.register(desc)
        if type(desc) ~= "table" or type(desc.name) ~= "string" or desc.name == "" then
            error("effects.register: descriptor needs a non-empty name")
        end
        local e = desc
        e.display = e.display or e.name
        e.current_display = e.display
        e.weight = tonumber(e.weight) or 10
        e.min_ms = tonumber(e.min_ms) or 10000
        e.max_ms = tonumber(e.max_ms) or e.min_ms
        if e.max_ms < e.min_ms then e.max_ms = e.min_ms end
        entries[e.name] = e
        return e
    end

    function api.unregister(name)
        if active[name] then api.clear(name) end
        if entries[name] then entries[name] = nil; return true end
        return false
    end

    function api.get(name) return entries[name] end

    function api.list()
        local out = {}
        for _, e in pairs(entries) do out[#out + 1] = e end
        table.sort(out, function(a, b) return a.name < b.name end)
        return out
    end

    function api.is_active(name) return active[name] ~= nil end

    function api.set_display(name, display)
        local e = entries[name]
        if e then e.current_display = tostring(display or e.display) end
    end

    function api.trigger(name, duration_override_ms)
        local e = entries[name]
        if not e then return false end
        local t = now_ms()
        e.current_display = e.display
        if e.apply then e.apply(e, api) end
        if e.clear then
            local dur = tonumber(duration_override_ms)
            if not dur or dur <= 0 then dur = rand_range(e.min_ms, e.max_ms) end
            active[name] = { effect = e, expires_at = t + dur }
        end
        return true
    end

    function api.clear(name)
        local a = active[name]
        if not a then return false end
        active[name] = nil
        local e = a.effect
        if e.clear then e.clear(e, api) end
        return true
    end

    function api.clear_all()
        local names = {}
        for n in pairs(active) do names[#names + 1] = n end
        table.sort(names)
        for _, n in ipairs(names) do api.clear(n) end
        return #names
    end

    function api.tick(t)
        t = tonumber(t) or now_ms()
        local expired = {}
        for n, a in pairs(active) do
            if t >= a.expires_at then expired[#expired + 1] = n end
        end
        table.sort(expired)
        for _, n in ipairs(expired) do api.clear(n) end
        return #expired
    end

    function api.active()
        local out = {}
        for _, a in pairs(active) do
            out[#out + 1] = a.effect.current_display or a.effect.display
        end
        table.sort(out)
        return out
    end

    function api.active_names()
        local out = {}
        for n in pairs(active) do out[#out + 1] = n end
        table.sort(out)
        return out
    end

    function api.remaining_ms(name)
        local a = active[name]
        if not a then return nil end
        local left = a.expires_at - now_ms()
        if left < 0 then left = 0 end
        return left
    end

    function api.pick_weighted()
        local list = api.list()
        local total = 0
        local weights = {}
        for i, e in ipairs(list) do
            local w = math.floor(tonumber(e.weight) or 0)
            if w < 0 then w = 0 end
            if w > 1000 then w = 1000 end
            weights[i] = w
            total = total + w
        end
        if total <= 0 then return nil end
        local r = math.random(1, total)
        local acc = 0
        for i, e in ipairs(list) do
            acc = acc + weights[i]
            if r <= acc and weights[i] > 0 then return e.name end
        end
        return nil
    end

    return api
end

return M
