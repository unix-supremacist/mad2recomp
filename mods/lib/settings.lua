-- Settings of a mod that are still there after a restart (not a mod; load with require("settings")).
--
--   local cfg = require("settings").load("my_mod.cfg", { corner = 1, shown = true, size = 2.5, name = "x" })
--   cfg.corner = 3            -- use it like any table
--   require("settings").keep(cfg)   -- at the end of render(ui): writes the file if anything has changed
--
-- One "key=value" per line in mods/data/. Keys that the defaults do not have are left out, and so are values of another
-- kind, so a damaged file never does more than bring the default back.
local M = {}
local files = setmetatable({}, { __mode = "k" }) -- settings -> { path, defaults, text of the file }

local function text_of(cfg, defaults)
    local keys, out = {}, {}
    for k in pairs(defaults) do keys[#keys + 1] = k end
    table.sort(keys)
    for i, k in ipairs(keys) do
        local v = cfg[k]
        if type(v) == "boolean" then v = v and 1 or 0 end
        out[i] = k .. "=" .. tostring(v)
    end
    return table.concat(out, "\n") .. "\n"
end

function M.load(name, defaults)
    local cfg, path = {}, modloader.data_path(name)
    for k, v in pairs(defaults) do cfg[k] = v end
    local f = io.open(path, "r")
    if f then
        for line in f:lines() do
            local k, v = line:match("^%s*([%w_]+)%s*=%s*(.-)%s*$")
            local d = defaults[k]
            if type(d) == "boolean" then
                if v == "1" or v == "0" or v == "true" or v == "false" then cfg[k] = v == "1" or v == "true" end
            elseif type(d) == "number" then
                local n = tonumber(v)
                if n and n == n and math.abs(n) < 1e9 then cfg[k] = math.type(d) == "integer" and math.floor(n) or n end
            elseif type(d) == "string" then
                cfg[k] = v
            end
        end
        f:close()
    end
    files[cfg] = { path = path, defaults = defaults, text = text_of(cfg, defaults) }
    return cfg
end

function M.keep(cfg)
    local it = files[cfg]
    local text = it and text_of(cfg, it.defaults)
    if not it or text == it.text then return end
    local f = io.open(it.path, "w")
    if not f then return end
    f:write(text)
    f:close()
    it.text = text
end

function M.reset(cfg)
    for k, v in pairs(files[cfg].defaults) do cfg[k] = v end
end

return M
