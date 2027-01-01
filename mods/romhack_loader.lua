-- Romhack Loader: applies placement packs through the native romhack layer.
-- Off by default like every mod; pack files live under mods/data/romhack/*.pack.

local R = require("romhack")
local settings = require("settings")
local route = require("route")
local mod = { id = "romhack_loader", name = "Romhack Loader", version = "1.1" }

local cfg = settings.load("romhack_loader.cfg", {
    enabled = true,
    price_enabled = false,
    price_multiplier = 1.0,
    price_cap = 9999,
    gate_enabled = false,
    gate_multiplier = 1.0,
})

local state = { msg = "", last_collected = nil, frame = 0, last_sig = "" }

local function log(fmt, ...) R.log(fmt, ...) end

local function apply_policy()
    if romhack.set_price_policy then
        romhack.set_price_policy(cfg.enabled and cfg.price_enabled, cfg.price_multiplier, cfg.price_cap)
    end
    if romhack.set_gate_policy then
        romhack.set_gate_policy(cfg.enabled and cfg.gate_enabled, cfg.gate_multiplier)
    end
end

local function sync_route()
    if not cfg.enabled then route.set_monkey_policy(nil); return end
    local p = romhack.policy and romhack.policy() or nil
    local ready = p and p.ready
    -- Until the host has computed the first capped thresholds, keep the vanilla route default.
    if (cfg.gate_enabled and not ready) then route.set_monkey_policy(nil); return end
    local extras, coins = {}, {}
    local any_extra = false
    for _, e in ipairs(romhack.placements()) do
        if e.enabled then
            if e.kind == "monkey" then
                extras[e.level] = (extras[e.level] or 0) + 1
                any_extra = true
            elseif e.kind == "coin" then
                local v = math.max(1, math.floor(tonumber(e.value) or 1))
                coins[e.level] = (coins[e.level] or 0) + v
                if v > 0 then any_extra = true end
            end
        end
    end
    local gates = {}
    for _, b in ipairs({ 10, 20, 30, 40, 60, 100 }) do
        gates[b] = (p and p.gate_thresholds and p.gate_thresholds[b]) or b
    end
    local price25 = (p and p.price_tiers and p.price_tiers[25]) or 25
    local scaled = cfg.gate_enabled and true or false
    local non_vanilla = any_extra or cfg.price_enabled or scaled
    for _, b in ipairs({ 10, 20, 30, 40, 60, 100 }) do if gates[b] ~= b then non_vanilla = true end end
    if price25 ~= 25 then non_vanilla = true end
    if non_vanilla then
        route.set_monkey_policy({
            threshold = gates[60], gates = gates, extra_monkeys = extras, extra_coins = coins,
            price25 = price25, gate_scaled = scaled,
        })
    else
        route.set_monkey_policy(nil)
    end
end

local function apply_prefs()
    local changed = false
    for _, p in ipairs(romhack.packs()) do
        local want = R.pack_enabled_pref(p.id)
        if p.enabled ~= want then
            romhack.set_pack(p.id, want)
            changed = true
        end
    end
    return changed
end

local function apply_all()
    if romhack.enabled then romhack.enabled(cfg.enabled) end
    apply_policy()
    sync_route()
end

local function reload_all(msg)
    local ok, err = R.reload()
    apply_prefs()
    apply_all()
    if not ok then
        state.msg = "pack error: " .. tostring(err)
    else
        state.msg = msg or "reloaded"
    end
    state.last_sig = ""
end

function mod.init()
    reload_all("ready")
    if modloader.on then
        modloader.on("romhack_collected", function(id)
            state.last_collected = id
            state.msg = "collected " .. tostring(id)
        end)
    end
end

function mod.on_frame()
    state.frame = state.frame + 1
    if state.frame % 30 ~= 0 then return end
    local p = romhack.policy and romhack.policy() or nil
    local pt = p and p.price_tiers or {}
    local gt = p and p.gate_thresholds or {}
    local sig = table.concat({ tostring(cfg.enabled), tostring(cfg.price_enabled), tostring(cfg.gate_enabled),
        tostring(p and p.ready), tostring(p and p.extra_monkeys_total or 0), tostring(p and p.monkey_total or 0),
        tostring(p and p.extra_coin_value_total or 0), tostring(pt[5] or 5), tostring(pt[10] or 10),
        tostring(pt[25] or 25), tostring(pt[50] or 50), tostring(gt[10] or 10), tostring(gt[20] or 20),
        tostring(gt[30] or 30), tostring(gt[40] or 40), tostring(gt[60] or 60), tostring(gt[100] or 100) }, "|")
    if sig ~= state.last_sig then
        state.last_sig = sig
        sync_route()
    end
end

function mod.on_unload()
    if romhack.enabled then romhack.enabled(false) end
    if romhack.set_price_policy then romhack.set_price_policy(false) end
    if romhack.set_gate_policy then romhack.set_gate_policy(false) end
    route.set_monkey_policy(nil)
end

local function render(ui)
    ui.section("Romhack Loader")
    local s = romhack.state()
    local counts = romhack.counts()
    local lvl = romhack.level()
    local lcounts = lvl and lvl ~= "" and romhack.counts(lvl) or counts
    local p = romhack.policy and romhack.policy() or nil
    ui.label_colored(string.format("Level: %s   live: %d   dirty: %s", lvl ~= "" and lvl or "-", s.live, tostring(s.dirty)), 0xFFB0FFB0)
    ui.label(string.format("Extra totals: monkeys %d/%d  coins %d/%d (value %d/%d)",
        counts.monkeys_collected, counts.monkeys_total, counts.coins_collected, counts.coins_total,
        counts.coins_value_collected, counts.coins_value_total))
    if lvl and lvl ~= "" then
        ui.label(string.format("This level: monkeys %d/%d  coins %d/%d",
            lcounts.monkeys_collected, lcounts.monkeys_total, lcounts.coins_collected, lcounts.coins_total))
    end
    if s.last_error and s.last_error ~= "" then ui.label_colored("Error: " .. s.last_error, 0xFFFF8080) end
    if state.msg ~= "" then ui.hint(state.msg, 20) end
    local en = ui.checkbox_row("Enable extra placements and counters", cfg.enabled)
    if en ~= cfg.enabled then cfg.enabled = en; apply_all(); state.msg = en and "enabled" or "disabled" end
    ui.section("Placement packs")
    local packs = romhack.packs()
    if #packs == 0 then
        ui.hint("No packs found in mods/data/romhack/. Use romhack_dev.lua to author placements.", 34)
    end
    for _, pk in ipairs(packs) do
        local function set(on)
            R.set_pack_pref(pk.id, on)
            romhack.set_pack(pk.id, on)
            apply_all()
            state.msg = pk.id .. (on and " enabled" or " disabled")
        end
        local v = ui.checkbox_row(string.format("%s (%s, v%d, %d entries)", pk.id, pk.name, pk.version, pk.entries), pk.enabled)
        if v ~= pk.enabled then set(v) end
    end
    if ui.button_row("Reload pack files") then reload_all("reloaded packs") end
    ui.section("Price scaling")
    ui.hint("Default off keeps exact base prices. When on: max(base, ceil(base * (1600 + extra coin value)/1600 * multiplier)), capped; Give Coins stays fixed at 100 (99 net).", 44)
    local pe = ui.checkbox_row("Scale buyable prices", cfg.price_enabled)
    local pm = ui.prop_float_row("Price multiplier", cfg.price_multiplier, 1.0, 10.0, 0.05)
    local pc = ui.prop_int_row("Price cap per item", cfg.price_cap, 1, 1000000, 25)
    if pe ~= cfg.price_enabled or math.abs(pm - cfg.price_multiplier) > 1e-6 or pc ~= cfg.price_cap then
        cfg.price_enabled, cfg.price_multiplier, cfg.price_cap = pe, pm, pc
        apply_policy(); sync_route()
    end
    ui.section("Monkey gate scaling")
    ui.hint("Scales the Waterhole repair gate (10) and Fix the Plane monkey checks (20/30/40/60/100) by total monkeys; capped per check by monkeys obtainable before it (all 13 story clusters except Fix the Plane and Dam Busters extras). Native 101-monkey/Four of a Kind achievements stay vanilla. Shown goal text becomes generic while scaled.", 52)
    local ge = ui.checkbox_row("Scale world monkey gates", cfg.gate_enabled)
    local gm = ui.prop_float_row("Gate multiplier", cfg.gate_multiplier, 1.0, 10.0, 0.05)
    if ge ~= cfg.gate_enabled or math.abs(gm - cfg.gate_multiplier) > 1e-6 then
        cfg.gate_enabled, cfg.gate_multiplier = ge, gm
        apply_policy(); sync_route()
    end
    if p and p.ready then
        local pt, gt, gr = p.price_tiers or {}, p.gate_thresholds or {}, p.gate_remaining or {}
        ui.label(string.format("Effective prices: 5=%d 10=%d 25=%d 50=%d (Give Coins 100)",
            pt[5] or 5, pt[10] or 10, pt[25] or 25, pt[50] or 50))
        ui.label(string.format("Effective gates: 10=%d 20=%d 30=%d 40=%d 60=%d 100=%d",
            gt[10] or 10, gt[20] or 20, gt[30] or 30, gt[40] or 40, gt[60] or 60, gt[100] or 100))
        ui.label(string.format("Script vanilla-count limits: 10=%d 20=%d 30=%d 40=%d 60=%d 100=%d",
            gr[10] or 10, gr[20] or 20, gr[30] or 30, gr[40] or 40, gr[60] or 60, gr[100] or 100))
        ui.label(string.format("Monkeys: 101 + %d extra (%d collected); extra coin value %d/%d; route threshold %d",
            p.extra_monkeys_total or 0, p.extra_monkeys_collected or 0, p.extra_coin_value_collected or 0,
            p.extra_coin_value_total or 0, route.gate_threshold()))
    else
        ui.label("Host policy values will appear after the next game tick.")
    end
    if ui.button_row("Reset scaling policies") then
        cfg.price_enabled, cfg.price_multiplier, cfg.price_cap = false, 1.0, 9999
        cfg.gate_enabled, cfg.gate_multiplier = false, 1.0
        apply_policy(); sync_route()
    end
    settings.keep(cfg)
end

mod.page = { title = "Romhack", render = render }
return mod
