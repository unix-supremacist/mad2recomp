-- Placement pack library for the romhack extra collectibles system.
--
-- Wraps the native `romhack` table and reads/writes the strict line-based
-- .pack files under mods/data/romhack/ (same format as source/runtime/native_romhack.h).
-- Stable placement IDs are <pack>.<level>.<kind>.<seq>; removing an entry adds a
-- `retired` line and the sequence number is never reused.

local R = {}
for k, v in pairs(romhack) do R[k] = v end

local function log(fmt, ...) modloader.log("romhack: " .. string.format(fmt, ...)) end
R.log = log

function R.pack_dir() return modloader.data_path("romhack") end
function R.pack_path(id)
    if type(id) ~= "string" or not id:match("^[%w_%-]+$") then return nil end
    return R.pack_dir() .. "/" .. id .. ".pack"
end

local function split(line)
    local t = {}
    for w in line:gmatch("%S+") do t[#t + 1] = w end
    return t
end

function R.new_pack(id, name)
    return { id = id, name = name or id, version = 1, seq = {}, retired = {}, entries = {} }
end

function R.load_pack(id)
    local path = R.pack_path(id)
    if not path then return nil, "invalid pack id" end
    local f, err = io.open(path, "r")
    if not f then return nil, err or ("cannot open " .. path) end
    local p = { id = nil, name = nil, version = nil, seq = {}, retired = {}, entries = {} }
    local ln, header = 0, false
    local function fail(msg) return nil, path .. ":" .. ln .. ": " .. msg end
    for raw_line in f:lines() do
        ln = ln + 1
        local line = raw_line:gsub("\r$", ""):gsub("^%s+", ""):gsub("%s+$", "")
        if line ~= "" and line:sub(1, 1) ~= "#" then
            local t = split(line)
            if not header then
                if t[1] ~= "romhack-pack" or t[2] ~= "1" then return fail("expected 'romhack-pack 1'") end
                header = true
            elseif t[1] == "id" then p.id = t[2]
            elseif t[1] == "name" then
                local pn = {}
                for i = 2, #t do pn[#pn + 1] = t[i] end
                p.name = table.concat(pn, " ")
            elseif t[1] == "version" then p.version = tonumber(t[2])
            elseif t[1] == "seq" then
                local level, kind, nx = t[2], t[3], tonumber(t[4])
                if not (level and (kind == "monkey" or kind == "coin") and nx) then return fail("bad seq line") end
                p.seq[level] = p.seq[level] or {}
                p.seq[level][kind] = nx
            elseif t[1] == "retired" then
                local level, kind, sq = t[2], t[3], tonumber(t[4])
                if not (level and (kind == "monkey" or kind == "coin") and sq) then return fail("bad retired line") end
                p.retired[#p.retired + 1] = { level = level, kind = kind, seq = sq }
            elseif t[1] == "entry" then
                local level, kind, sq = t[2], t[3], tonumber(t[4])
                local x, y, z, yaw = tonumber(t[5]), tonumber(t[6]), tonumber(t[7]), tonumber(t[8])
                local val = tonumber(t[9] or "1")
                if not (level and (kind == "monkey" or kind == "coin") and sq and x and y and z and yaw and val) then return fail("bad entry line") end
                p.entries[#p.entries + 1] = { level = level, kind = kind, seq = sq, x = x, y = y, z = z, yaw = yaw, value = val }
            else return fail("unknown directive " .. tostring(t[1])) end
        end
    end
    f:close()
    if not header then return nil, path .. ": missing header" end
    if not p.id or not p.name or not p.version then return nil, path .. ": missing id, name or version" end
    if p.id ~= id then return nil, path .. ": id mismatch (" .. tostring(p.id) .. ")" end
    for _, e in ipairs(p.entries) do
        e.id = string.format("%s.%s.%s.%d", p.id, e.level, e.kind, e.seq)
        local nx = p.seq[e.level] and p.seq[e.level][e.kind]
        if not nx or e.seq >= nx then return nil, path .. ": seq counter missing or too small for " .. e.id end
        for _, r in ipairs(p.retired) do
            if r.level == e.level and r.kind == e.kind and r.seq == e.seq then return nil, path .. ": entry reuses retired id " .. e.id end
        end
    end
    return p
end

local function serialise(p)
    local out = { "romhack-pack 1", "id " .. p.id, "name " .. p.name, "version " .. tostring(math.floor(p.version or 1)) }
    local levels = {}
    for lvl in pairs(p.seq) do levels[lvl] = true end
    local sorted = {}
    for lvl in pairs(levels) do sorted[#sorted + 1] = lvl end
    table.sort(sorted)
    for _, lvl in ipairs(sorted) do
        for _, kind in ipairs({ "monkey", "coin" }) do
            local nx = p.seq[lvl][kind]
            if nx then out[#out + 1] = string.format("seq %s %s %d", lvl, kind, nx) end
        end
    end
    for _, r in ipairs(p.retired) do
        out[#out + 1] = string.format("retired %s %s %d", r.level, r.kind, r.seq)
    end
    for _, e in ipairs(p.entries) do
        local line = string.format("entry %s %s %d %.3f %.3f %.3f %.1f", e.level, e.kind, e.seq, e.x, e.y, e.z, e.yaw or 0)
        if e.kind == "coin" and (e.value or 1) ~= 1 then line = line .. " " .. tostring(math.floor(e.value)) end
        out[#out + 1] = line
    end
    return table.concat(out, "\n") .. "\n"
end

function R.save_pack(p)
    local path = R.pack_path(p.id)
    if not path then return nil, "invalid pack id" end
    if type(p.name) ~= "string" or p.name == "" then return nil, "pack needs a name" end
    local tmp = path .. ".tmp"
    local f, err = io.open(tmp, "w")
    if not f then return nil, err or "cannot write pack" end
    local ok, werr = pcall(function() f:write(serialise(p)) end)
    local closed, cerr = f:close()
    if not ok or not closed then os.remove(tmp); return nil, werr or cerr or "write failed" end
    local renamed, rerr = os.rename(tmp, path)
    if not renamed then
        os.remove(path)
        renamed, rerr = os.rename(tmp, path)
        if not renamed then os.remove(tmp); return nil, rerr or "rename failed" end
    end
    return true
end

function R.ensure_seq(p, level, kind)
    p.seq[level] = p.seq[level] or {}
    local nx = p.seq[level][kind] or 1
    for _, e in ipairs(p.entries) do
        if e.level == level and e.kind == kind and e.seq >= nx then nx = e.seq + 1 end
    end
    for _, r in ipairs(p.retired) do
        if r.level == level and r.kind == kind and r.seq >= nx then nx = r.seq + 1 end
    end
    p.seq[level][kind] = nx
    return nx
end

function R.add_entry(p, level, kind, x, y, z, yaw, value)
    if kind ~= "monkey" and kind ~= "coin" then return nil, "kind must be monkey or coin" end
    if type(x) ~= "number" or type(y) ~= "number" or type(z) ~= "number" then return nil, "invalid position" end
    if x ~= x or y ~= y or z ~= z or math.abs(x) > 1e7 or math.abs(y) > 1e7 or math.abs(z) > 1e7 then return nil, "invalid coordinates" end
    local seq = R.ensure_seq(p, level, kind)
    p.seq[level][kind] = seq + 1
    local e = { level = level, kind = kind, seq = seq, x = x, y = y, z = z, yaw = tonumber(yaw) or 0,
        value = kind == "coin" and math.floor(tonumber(value) or 1) or 1 }
    e.id = string.format("%s.%s.%s.%d", p.id, level, kind, seq)
    p.entries[#p.entries + 1] = e
    return e
end

function R.remove_entry(p, id)
    for i, e in ipairs(p.entries) do
        if e.id == id then
            table.remove(p.entries, i)
            p.retired[#p.retired + 1] = { level = e.level, kind = e.kind, seq = e.seq }
            return e
        end
    end
    return nil
end

function R.find_entry(p, id)
    for _, e in ipairs(p.entries) do if e.id == id then return e end end
end

function R.canonical_level(name)
    local cur = romhack.level()
    if not name or name == "" then return cur end
    local norm = name:lower():gsub("[ %-_]", "")
    for _, e in ipairs(romhack.placements()) do
        if e.level:lower():gsub("[ %-_]", "") == norm then return e.level end
    end
    return nil
end

-- Returns whether the loader mod wants this pack enabled; packs default to on.
function R.pack_enabled_pref(id)
    local path = modloader.data_path("romhack_packs.cfg")
    local f = io.open(path, "r")
    if not f then return true end
    for line in f:lines() do
        local k, v = line:match("^%s*([%w_%-]+)%s*=%s*([01])%s*$")
        if k == id then f:close(); return v == "1" end
    end
    f:close()
    return true
end

function R.set_pack_pref(id, on)
    local path = modloader.data_path("romhack_packs.cfg")
    local keep = {}
    local f = io.open(path, "r")
    if f then
        for line in f:lines() do
            local k = line:match("^%s*([%w_%-]+)%s*=")
            if k and k ~= id then keep[#keep + 1] = k .. "=" .. (line:match("=%s*([01])") or "1") end
        end
        f:close()
    end
    keep[#keep + 1] = id .. "=" .. (on and "1" or "0")
    local o = io.open(path, "w")
    if not o then return false end
    o:write(table.concat(keep, "\n") .. "\n")
    o:close()
    return true
end

return R
