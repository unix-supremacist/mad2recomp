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
--       tick  = function(e, effects, now_ms) ... end, -- optional per-frame work while active
--       manual = true,                         -- no auto-revert timer (clear from apply/tick/external)
--   })
--   effects.trigger("MyEffect")            -- apply + schedule clear after random duration (manual: until cleared)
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
    local entries = {}  -- canonical name -> descriptor
    local aliases = {}  -- alias or canonical name -> canonical name
    local active = {}   -- canonical name -> { effect = desc, expires_at = ms }
    local api = {}

    local function canonical(name)
        if type(name) ~= "string" then return nil end
        if entries[name] then return name end
        return aliases[name]
    end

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
        local old = entries[e.name]
        if old and type(old.aliases) == "table" then
            for _, a in ipairs(old.aliases) do if aliases[a] == e.name then aliases[a] = nil end end
        end
        local list, seen = {}, { [e.name] = true }
        if desc.aliases ~= nil then
            if type(desc.aliases) ~= "table" then error("effects.register: aliases must be a list") end
            for _, a in ipairs(desc.aliases) do
                if type(a) ~= "string" or a == "" then error("effects.register: alias must be a non-empty string") end
                if seen[a] then error("effects.register: duplicate alias " .. a) end
                local owner = aliases[a]
                if owner and owner ~= e.name and entries[owner] then
                    error("effects.register: alias " .. a .. " already names " .. owner)
                end
                seen[a] = true
                list[#list + 1] = a
            end
        end
        e.aliases = list
        entries[e.name] = e
        aliases[e.name] = e.name
        for _, a in ipairs(list) do aliases[a] = e.name end
        return e
    end

    function api.unregister(name)
        local key = canonical(name)
        if not key then return false end
        if active[key] then api.clear(key) end
        local e = entries[key]
        if e and type(e.aliases) == "table" then
            for _, a in ipairs(e.aliases) do if aliases[a] == key then aliases[a] = nil end end
        end
        if aliases[key] == key then aliases[key] = nil end
        entries[key] = nil
        return true
    end

    function api.resolve(name) return canonical(name) end
    function api.get(name) local key = canonical(name); return key and entries[key] or nil end

    function api.list()
        local out = {}
        for _, e in pairs(entries) do out[#out + 1] = e end
        table.sort(out, function(a, b) return a.name < b.name end)
        return out
    end

    function api.is_active(name)
        local key = canonical(name)
        return key ~= nil and active[key] ~= nil
    end

    function api.set_display(name, display)
        local e = api.get(name)
        if e then e.current_display = tostring(display or e.display) end
    end

    function api.trigger(name, duration_override_ms)
        local key = canonical(name)
        if not key then return false end
        local e = entries[key]
        local t = now_ms()
        e.current_display = e.display
        local was = active[key]
        if e.apply then
            local r = e.apply(e, api)
            if r == false then return false end          -- refused (no clip, already running, ...); keep existing state
        end
        local became_active = false
        if e.clear then
            if e.manual then                             -- stays until api.clear; no auto-revert timer
                if not was then active[key] = { effect = e, expires_at = math.huge }; became_active = true end
            else
                local dur = tonumber(duration_override_ms)
                if not dur or dur <= 0 then dur = rand_range(e.min_ms, e.max_ms) end
                active[key] = { effect = e, expires_at = t + dur }
                if not was then became_active = true end
            end
        end
        if became_active and type(modloader) == "table" and modloader.emit then
            -- Generic inactive-to-active notification (used by mods/challenges.lua for first-activation
            -- achievements). Clear/expiry never emits; re-triggering an already active effect does not either.
            modloader.emit("effects.activated", key)
        end
        return true
    end

    function api.clear(name)
        local key = canonical(name)
        if not key then return false end
        local a = active[key]
        if not a then return false end
        active[key] = nil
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
        local names = {}
        for n in pairs(active) do names[#names + 1] = n end
        table.sort(names)
        local expired = 0
        for _, n in ipairs(names) do
            local a = active[n]
            if a then
                local e = a.effect
                if t >= a.expires_at then
                    active[n] = nil
                    if e.clear then e.clear(e, api) end
                    expired = expired + 1
                elseif e.tick then
                    e.tick(e, api, t)
                end
            end
        end
        return expired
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
        local key = canonical(name)
        local a = key and active[key]
        if not a then return nil end
        if a.expires_at == math.huge then return nil end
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
