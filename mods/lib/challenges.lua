-- Shared challenge library (item 10.1/10.9): emulator challenges through libretro cores and five
-- self-contained minigames, all in the common Chaos Mode effect lifecycle.
--
-- No libretro core, ROM, BIOS or copyrighted game asset is bundled: the player supplies the core
-- (FCEUmm for NES/FDS, mupen64plus_next for N64), the ROM and, for FDS, disksys.rom in the NES
-- system directory (mods/nescore by default). Missing files are logged with the reason and the
-- effect is not applied (so it cannot randomly activate or unlock its achievement).
--
-- Two independent libretro engine instances are kept (one NES/FDS, one N64), each with its own
-- loaded game. Clear pauses an emulator challenge (block released, video hidden) while the core and
-- ROM stay resident; re-triggering the same game resumes where it left off. Switching to another
-- game in the same engine unloads the old ROM first; the other engine's dormant game is untouched.
-- The standalone games are deterministic pure-Lua rules from challenge_games.lua, drawn opaque in a
-- 4:3 canvas covering the whole screen. No save states, rewind or per-core option UI exist.
--
-- All calls into native_libretro.h happen synchronously on the render thread from on_frame; so does
-- the check of input blocks and the full-frame draw in on_hud. Clear (or file_open/unload) restores
-- the game picture and releases the controller block.

local Games = require("challenge_games")

local M = {}
local clampint = function(v, lo, hi)
    v = math.floor(tonumber(v) or lo)
    if v < lo then return lo end
    if v > hi then return hi end
    return v
end
local function is_abs(p) return type(p) == "string" and (p:sub(1, 1) == "/" or p:match("^%a:[/\\]") ~= nil) end
local function file_exists(path)
    local f = io.open(path, "rb")
    if f then f:close(); return true end
    return false
end
local function platform_name()
    if type(libretro) == "table" and libretro.platform then
        local ok, p = pcall(libretro.platform)
        if ok and type(p) == "string" then return p end
    end
    return "linux"
end
local function default_ext()
    local p = platform_name()
    if p == "windows" then return ".dll" end
    if p == "uwp" then return "" end
    return ".so"
end

function M.defaults()
    local ext = default_ext()
    return {
        nes_core = "nescore/fceumm_libretro" .. ext,
        nes_dir = "nescore",
        nes_rom = "nescore/smb1.nes",
        nes_lost_levels_rom = "nescore/smb2j.fds",
        nes_user_index = 0, nes_broadcast = true,
        n64_core = "n64core/mupen64plus_next_libretro" .. ext,
        n64_dir = "n64core",
        n64_rom = "n64core/sm64.z64",
        n64_user_index = 0, n64_broadcast = true,
        n64_renderer = "hardware",
        test_clear_vk = 0x76, refresh_game_vk = 0x52, mute_music_toggle_vk = 0x75,
        mute_music = false, auto_stop_on_level_complete = true,
        random_level_start = true, include_hard_worlds = false,
        debug_force_world = 0, debug_force_level = 0, debug_force_hard_world = false,
        nes_test_trigger_vk = 0x77, nes_lost_levels_test_trigger_vk = 0x74, n64_test_trigger_vk = 0x4E,
        standalone_user_index = 0, standalone_broadcast = true, chess_ai = true,
        minesweeper_width = 9, minesweeper_height = 9, minesweeper_mines = 10,
        pong_test_trigger_vk = 0, snake_test_trigger_vk = 0, tetraminos_test_trigger_vk = 0,
        chess_test_trigger_vk = 0, minesweeper_test_trigger_vk = 0,
    }
end

-- Stable effect ids, display names, source test key names and defaults.
local GAMES = {
    { id = "NesChallenge", display = "Super Mario Bros. Challenge", kind = "emulator", sys = "nes",
      fds = false, rom_key = "nes_rom", test_key = "nes_test_trigger_vk", engine = "nes",
      world_count = 8, supports_hard_worlds = false },
    { id = "NesLostLevelsChallenge", display = "Super Mario Bros: The Lost Levels Challenge", kind = "emulator",
      sys = "nes", fds = true, rom_key = "nes_lost_levels_rom", test_key = "nes_lost_levels_test_trigger_vk",
      engine = "nes", world_count = 8, supports_hard_worlds = false },
    { id = "N64Sm64Challenge", display = "Super Mario 64 (N64, Emulated) Challenge", kind = "emulator",
      sys = "n64", fds = false, rom_key = "n64_rom", test_key = "n64_test_trigger_vk", engine = "n64" },
    { id = "PongChallenge", display = "Pong Challenge", kind = "standalone", game = "Pong", test_key = "pong_test_trigger_vk" },
    { id = "SnakeChallenge", display = "Snake Challenge", kind = "standalone", game = "Snake", test_key = "snake_test_trigger_vk" },
    { id = "TetraminosChallenge", display = "Tetraminos Challenge", kind = "standalone", game = "Tetraminos", test_key = "tetraminos_test_trigger_vk" },
    { id = "ChessChallenge", display = "Chess Challenge", kind = "standalone", game = "Chess", test_key = "chess_test_trigger_vk" },
    { id = "MinesweeperChallenge", display = "Minesweeper Challenge", kind = "standalone", game = "Minesweeper", test_key = "minesweeper_test_trigger_vk" },
}
M.GAMES = GAMES

-- Forced mupen64plus_next options: matched to the source mod's kHardwareVars / kSoftwareVars,
-- because several core globals are zero-initialised instead of their documented defaults.
local function n64_variables(renderer)
    local hw = (tostring(renderer):lower() ~= "software")
    if hw then
        return {
            ["mupen64plus-rdp-plugin"] = "gliden64",
            ["mupen64plus-cpucore"] = "dynamic_recompiler",
            ["mupen64plus-rsp-plugin"] = "hle",
            ["mupen64plus-astick-deadzone"] = "15",
            ["mupen64plus-astick-sensitivity"] = "100",
            ["mupen64plus-EnableTextureCache"] = "True",
            ["mupen64plus-EnableLODEmulation"] = "True",
            ["mupen64plus-EnableShadersStorage"] = "True",
            ["mupen64plus-txFilterIgnoreBG"] = "True",
            ["mupen64plus-MaxTxCacheSize"] = "8000",
        }
    end
    return {
        ["mupen64plus-rdp-plugin"] = "angrylion",
        ["mupen64plus-cpucore"] = "dynamic_recompiler",
        ["mupen64plus-rsp-plugin"] = "cxd4",
        ["mupen64plus-astick-deadzone"] = "15",
        ["mupen64plus-astick-sensitivity"] = "100",
    }
end
M.n64_variables = n64_variables

-- ---- standalone full-frame drawing (opaque 640x480 canvas scaled into the screen) ----------
local TETRA_COLORS = {
    I = 0xFF40D8E8, O = 0xFFE8E040, T = 0xFFB050E8, S = 0xFF50E070,
    Z = 0xFFE85050, J = 0xFF5070E8, L = 0xFFE8A040,
}

local function canvas(hud, w, h, bg)
    local s = math.min(w / 640, h / 480)
    local ox = (w - 640 * s) / 2
    local oy = (h - 480 * s) / 2
    hud.rect(0, 0, w, h, 0xFF000000)
    hud.rect(ox, oy, 640 * s, 480 * s, bg)
    return ox, oy, s
end
local function txt(hud, ox, oy, s, x, y, text, color, size, outline)
    hud.text(ox + x * s, oy + y * s, text, color, (size or 1) * s, outline ~= false)
end

local function render_pong(hud, w, h, inst)
    local ox, oy, s = canvas(hud, w, h, 0xFF0A121C)
    local function R(x, y, ww, hh, c) hud.rect(ox + x * s, oy + y * s, ww * s, hh * s, c) end
    hud.outline(ox + 16 * s, oy + 16 * s, 608 * s, 448 * s, 0xFF2E4A66)
    for i = 0, 14 do R(319, 24 + i * 30, 2, 16, 0xFF1E3448) end
    R(inst.left_x * 2, inst.left_y * 2, inst.pw * 2, inst.ph * 2, 0xFF66CCFF)
    R(inst.right_x * 2, inst.right_y * 2, inst.pw * 2, inst.ph * 2, 0xFFFF8866)
    R(inst.ball.x * 2 - 8, inst.ball.y * 2 - 8, 16, 16, 0xFFFFE066)
    txt(hud, ox, oy, s, 240, 26, tostring(inst.score_player), 0xFF66CCFF, 2)
    txt(hud, ox, oy, s, 376, 26, tostring(inst.score_cpu), 0xFFFF8866, 2)
    if inst.winner then
        local msg = inst.winner == "player" and "PLAYER WINS" or "CPU WINS"
        txt(hud, ox, oy, s, 240, 200, msg, 0xFFFFE066, 2)
        txt(hud, ox, oy, s, 214, 236, "A / START: PLAY AGAIN", 0xFFF0F0F0, 1)
    else
        txt(hud, ox, oy, s, 252, 452, "UP / DOWN: MOVE", 0xFF8FA6B8, 1)
    end
end

local function render_snake(hud, w, h, inst)
    local ox, oy, s = canvas(hud, w, h, 0xFF08120A)
    local cw, ch = 640 / inst.w, 480 / inst.h
    local function R(x, y, ww, hh, c) hud.rect(ox + x * s, oy + y * s, ww * s, hh * s, c) end
    if inst.food then R((inst.food.x - 1) * cw + 2, (inst.food.y - 1) * ch + 2, cw - 4, ch - 4, 0xFFE05050) end
    for i, cell in ipairs(inst.cells) do
        local color = i == 1 and 0xFF78E878 or 0xFF3FA050
        local pad = i == 1 and 1 or 2
        R((cell.x - 1) * cw + pad, (cell.y - 1) * ch + pad, cw - pad * 2, ch - pad * 2, color)
    end
    txt(hud, ox, oy, s, 10, 8, "SCORE " .. tostring(inst.score), 0xFFF0F0F0, 1)
    if inst.gameover then
        local msg = inst.won and "BOARD FILLED!" or "GAME OVER"
        txt(hud, ox, oy, s, 220, 210, msg, 0xFFFFD060, 2)
        txt(hud, ox, oy, s, 238, 246, "START: RESTART", 0xFFF0F0F0, 1)
    end
end

local function render_tetraminos(hud, w, h, inst)
    local ox, oy, s = canvas(hud, w, h, 0xFF0C101A)
    local cs, bx, by = 24, 200, 0
    local function R(x, y, ww, hh, c) hud.rect(ox + x * s, oy + y * s, ww * s, hh * s, c) end
    R(bx, by, 240, 480, 0xFF141C28)
    for c = 0, 10 do R(bx + c * cs, by, 1, 480, 0xFF202A38) end
    for r = 0, 20 do R(bx, by + r * cs, 240, 1, 0xFF202A38) end
    for r = 1, 20 do
        for c = 1, 10 do
            local k = inst.board[r][c]
            if k then R(bx + (c - 1) * cs + 1, by + (r - 1) * cs + 1, cs - 2, cs - 2, TETRA_COLORS[k] or 0xFFFFFFFF) end
        end
    end
    if inst.piece then
        local cells = Games.tetromino_cells(inst.piece.kind, inst.piece.rot)
        for _, cell in ipairs(cells) do
            local x, y = inst.piece.x + cell[1], inst.piece.y + cell[2]
            if y >= 1 and y <= 20 then
                R(bx + (x - 1) * cs + 1, by + (y - 1) * cs + 1, cs - 2, cs - 2, TETRA_COLORS[inst.piece.kind])
            end
        end
    end
    txt(hud, ox, oy, s, 16, 16, "TETRAMINOS", 0xFFF0F0F0, 2)
    txt(hud, ox, oy, s, 16, 56, "SCORE " .. tostring(inst.score), 0xFFF0F0F0, 1)
    txt(hud, ox, oy, s, 16, 76, "LINES " .. tostring(inst.lines), 0xFFF0F0F0, 1)
    if inst.next_kind then
        txt(hud, ox, oy, s, 460, 32, "NEXT", 0xFF8FA6B8, 1)
        local ncs = 18
        for _, cell in ipairs(Games.tetromino_cells(inst.next_kind, 0)) do
            R(466 + cell[1] * ncs, 56 + cell[2] * ncs, ncs - 2, ncs - 2, TETRA_COLORS[inst.next_kind])
        end
    end
    txt(hud, ox, oy, s, 16, 430, "D-PAD: MOVE  A/UP: ROTATE", 0xFF8FA6B8, 1)
    txt(hud, ox, oy, s, 16, 446, "B: DROP  BACK: ROTATE CCW", 0xFF8FA6B8, 1)
    txt(hud, ox, oy, s, 16, 462, "START: RESTART", 0xFF8FA6B8, 1)
    if inst.gameover then
        R(bx + 20, by + 200, 200, 64, 0xFF000000)
        txt(hud, ox, oy, s, bx + 40, by + 212, "GAME OVER", 0xFFFFD060, 2)
        txt(hud, ox, oy, s, bx + 48, by + 244, "A / START: NEW", 0xFFF0F0F0, 1)
    end
end

local function render_chess(hud, w, h, inst)
    local ox, oy, s = canvas(hud, w, h, 0xFF121820)
    local bs, bx, by = 56, 96, 32
    local function R(x, y, ww, hh, c) hud.rect(ox + x * s, oy + y * s, ww * s, hh * s, c) end
    for r = 1, 8 do
        for c = 1, 8 do
            local light = ((r + c) % 2) == 0
            R(bx + (c - 1) * bs, by + (r - 1) * bs, bs, bs, light and 0xFFD8D0C0 or 0xFF6A7A8A)
            local p = inst.b[r][c]
            if p then
                local white = p:match("%u") ~= nil
                txt(hud, ox, oy, s, bx + (c - 1) * bs + 18, by + (r - 1) * bs + 16, p,
                    white and 0xFFFFF8E8 or 0xFF101820, 2, true)
            end
        end
    end
    if inst.selected then
        local sr, sc = inst.selected.r + 1, inst.selected.c + 1
        hud.outline(ox + (bx + (sc - 1) * bs + 2) * s, oy + (by + (sr - 1) * bs + 2) * s,
                    (bs - 4) * s, (bs - 4) * s, 0xFF50E0FF)
    end
    local cr, cc = inst.cursor.r + 1, inst.cursor.c + 1
    hud.outline(ox + (bx + (cc - 1) * bs) * s, oy + (by + (cr - 1) * bs) * s, bs * s, bs * s, 0xFFFFE060)
    local status = inst.state
    if inst.state == "playing" then
        status = inst.check and "CHECK" or (inst.turn == "w" and "WHITE TO MOVE" or "BLACK TO MOVE")
    elseif inst.state == "checkmate" then
        status = "CHECKMATE - " .. (inst.winner == "w" and "WHITE WINS" or "BLACK WINS")
    elseif inst.state == "stalemate" then status = "STALEMATE"
    elseif inst.state == "draw" then status = "DRAW" end
    txt(hud, ox, oy, s, 16, 6, status, 0xFFF0F0F0, 1)
    txt(hud, ox, oy, s, 576, 6, "CHESS", 0xFF8FA6B8, 1)
    if inst.promo_pending then
        local choices = Games.CHESS_PROMOS or { "Q", "R", "B", "N" }
        R(220, 180, 200, 120, 0xFF000000)
        txt(hud, ox, oy, s, 268, 190, "PROMOTE", 0xFFFFD060, 1)
        for i, ch in ipairs(choices) do
            local x = 236 + (i - 1) * 42
            R(x, 220, 32, 32, i == inst.promo_pending.idx and 0xFF405060 or 0xFF1A2430)
            txt(hud, ox, oy, s, x + 8, 228, ch, i == inst.promo_pending.idx and 0xFFFFE060 or 0xFFF0F0F0, 2)
        end
        txt(hud, ox, oy, s, 226, 272, "LEFT/RIGHT + A: CHOOSE", 0xFF8FA6B8, 1)
    else
        txt(hud, ox, oy, s, 64, 460, "D-PAD: MOVE  A: SELECT/MOVE  B: CANCEL  START: NEW", 0xFF8FA6B8, 1)
    end
end

local function render_minesweeper(hud, w, h, inst)
    local ox, oy, s = canvas(hud, w, h, 0xFF101418)
    local size = 432
    local cell = size / math.max(inst.w, inst.h)
    local bw, bh = inst.w * cell, inst.h * cell
    local bx, by = (640 - bw) / 2, 36
    local function R(x, y, ww, hh, c) hud.rect(ox + x * s, oy + y * s, ww * s, hh * s, c) end
    R(bx - 2, by - 2, bw + 4, bh + 4, 0xFF405060)
    local colors = { 0, 0xFF66CCFF, 0xFF66DD66, 0xFFFF8866, 0xFFCC88FF, 0xFFFFD060, 0xFF66DDDD, 0xFFF0F0F0, 0xFFCCCCCC }
    for r = 1, inst.h do
        for c = 1, inst.w do
            local cellv = inst.cells[r][c]
            local x, y = bx + (c - 1) * cell, by + (r - 1) * cell
            local col
            if cellv.revealed then col = cellv.mine and 0xFFB03030 or 0xFF2A3440 else col = 0xFF4A5866 end
            R(x + 1, y + 1, cell - 2, cell - 2, col)
            if cellv.revealed and not cellv.mine and cellv.adj > 0 then
                txt(hud, ox, oy, s, x + cell * 0.28, y + cell * 0.24, tostring(cellv.adj),
                    colors[math.min(cellv.adj, 8)], math.max(1, cell / 28), true)
            elseif cellv.revealed and cellv.mine then
                txt(hud, ox, oy, s, x + cell * 0.25, y + cell * 0.18, "*", 0xFF202020, math.max(1, cell / 24), false)
            elseif cellv.flag then
                txt(hud, ox, oy, s, x + cell * 0.25, y + cell * 0.18, "F", 0xFFFF5050, math.max(1, cell / 24), true)
            end
        end
    end
    local cur = inst.cursor
    hud.outline(ox + (bx + (cur.c - 1) * cell) * s, oy + (by + (cur.r - 1) * cell) * s,
                cell * s, cell * s, 0xFFFFE060)
    local status = inst.won and "CLEARED!" or (inst.lost and "BOOM!" or
        ("MINESWEEPER  FLAGS " .. tostring(inst.flags) .. "  LEFT " .. tostring(inst.mines - inst.flags)))
    txt(hud, ox, oy, s, 12, 10, status, 0xFFF0F0F0, 1)
    txt(hud, ox, oy, s, 12, 460, "D-PAD: MOVE  A: REVEAL  B: FLAG  START: NEW", 0xFF8FA6B8, 1)
end

local RENDERERS = {
    Pong = render_pong, Snake = render_snake, Tetraminos = render_tetraminos,
    Chess = render_chess, Minesweeper = render_minesweeper,
}
local function render_standalone(hud, w, h, game, inst)
    local fn = RENDERERS[game.game]
    if fn then fn(hud, w, h, inst) end
end

-- ---- manager --------------------------------------------------------------------------------
function M.new(host)
    host = host or {}
    local D = M.defaults()
    local self = {}
    local engines = {}
    local active = nil
    local block_handle = nil
    local block_key = nil
    local key_was = {}
    local combo_hold = 0

    local function log(msg) if host.log then host.log(msg) end end
    local function cfg() return host.get_cfg and host.get_cfg() or {} end
    local function cget(c, k) local v = c[k]; if v == nil then v = D[k] end; return v end
    local function resolve(p)
        if type(p) ~= "string" then return nil end
        if is_abs(p) then return p end
        local base = modloader and modloader.mods_dir and modloader.mods_dir() or "."
        return base:gsub("[/\\]+$", "") .. "/" .. p
    end
    local function path_exists(p)
        local full = resolve(p)
        if not full then return false end
        return file_exists(full)
    end

    local BTN = (input and input.buttons) or {}
    local function mask(name, def)
        local v = BTN[name]
        if type(v) == "number" then return v end
        return def
    end

    local function new_ram_state()
        return {
            random_picked = false, random_world = 0, random_level = 0, hard_picked = false,
            was_mute = false, saved_music = 0,
            disk_valid = false, last_disk_task = 0,
            level_valid = false, last_oper = 0, last_world = 0, last_level = 0,
        }
    end

    local function close_engine(kind)
        local eng = engines[kind]
        if not eng then return end
        engines[kind] = nil
        if eng.id and libretro then
            pcall(libretro.unload_game, eng.id)
            pcall(libretro.close, eng.id)
        end
    end

    local function engine_signature(kind, c)
        if kind == "nes" then
            return tostring(cget(c, "nes_core")) .. "|" .. tostring(cget(c, "nes_dir"))
        end
        local renderer = tostring(cget(c, "n64_renderer")):lower() == "software" and "software" or "hardware"
        return tostring(cget(c, "n64_core")) .. "|" .. tostring(cget(c, "n64_dir")) .. "|" .. renderer
    end

    local function open_engine(kind, c, sig)
        if not libretro or not libretro.open then return nil, "libretro host API is not available" end
        local core = cget(c, kind == "nes" and "nes_core" or "n64_core")
        if type(core) ~= "string" or core == "" then return nil, "core path is empty" end
        if not path_exists(core) then return nil, "core file not found: " .. core end
        local dir = cget(c, kind == "nes" and "nes_dir" or "n64_dir")
        local renderer = tostring(cget(c, "n64_renderer")):lower()
        local hw = kind == "n64" and renderer ~= "software"
        local vars = kind == "n64" and n64_variables(renderer) or {}
        local id, err = libretro.open {
            core = core, system_dir = dir, save_dir = dir, hardware_render = hw, variables = vars,
        }
        if not id then return nil, tostring(err or "libretro.open failed") end
        local info = libretro.info and libretro.info(id) or {}
        log(string.format("Core loaded: %s (%s %s, libretro API 1)", core,
            tostring(info.core_name or "?"), tostring(info.core_version or "")))
        return {
            id = id, signature = sig, core_cfg = core, dir_cfg = dir, game_id = nil,
            ram = new_ram_state(), info = info,
        }
    end

    local function ensure_engine(kind, c)
        local sig = engine_signature(kind, c)
        local cur = engines[kind]
        if cur and cur.id and cur.signature == sig then return cur end
        local new_eng, err = open_engine(kind, c, sig)
        if not new_eng then return nil, err end
        if cur then close_engine(kind) end
        engines[kind] = new_eng
        return new_eng
    end

    local function load_game_into(eng, game, c)
        if eng.game_id == game.id then return true end
        if eng.game_id then
            log(string.format("Unloading %s to switch to %s", eng.game_id, game.id))
            if libretro and libretro.unload_game then pcall(libretro.unload_game, eng.id) end
            eng.game_id = nil
            eng.ram = new_ram_state()
        end
        local rom = cget(c, game.rom_key)
        if type(rom) ~= "string" or rom == "" then return false, "ROM path is empty" end
        if not path_exists(rom) then return false, "game file not found: " .. rom end
        local ok, err = libretro.load_game(eng.id, rom)
        if not ok then
            local msg = tostring(err or "retro_load_game failed")
            if game.fds then
                msg = msg .. " (FDS games also need disksys.rom in the NES system directory " ..
                    tostring(cget(c, "nes_dir")) .. ")"
            end
            return false, msg
        end
        eng.game_id = game.id
        eng.ram = new_ram_state()
        local info = libretro.info and libretro.info(eng.id) or {}
        eng.info = info
        log(string.format("ROM loaded (%s): %s (%dx%d @ %.2f fps, %.1f Hz audio)", game.id, rom,
            tonumber(info.base_width) or 0, tonumber(info.base_height) or 0,
            tonumber(info.fps) or 0, tonumber(info.sample_rate) or 0))
        return true
    end

    local function remove_block()
        if block_handle and input and input.remove_override then pcall(input.remove_override, block_handle) end
        block_handle = nil
        block_key = nil
    end

    local function add_block(index, broadcast)
        if not input or not input.add_override then return nil end
        local spec = {
            player = broadcast and "all" or clampint(index, 0, 3),
            force_block_buttons = 0xFFFF,
            block_stick_directions = 0xFF,
            force_lx = 0, force_ly = 0, force_rx = 0, force_ry = 0,
        }
        local h = input.add_override(spec)
        return h
    end

    local function update_block(c)
        if not active then return end
        local idx, bcast
        if active.kind == "emulator" then
            if active.sys == "nes" then idx, bcast = cget(c, "nes_user_index"), cget(c, "nes_broadcast") ~= false
            else idx, bcast = cget(c, "n64_user_index"), cget(c, "n64_broadcast") ~= false end
        else
            idx, bcast = cget(c, "standalone_user_index"), cget(c, "standalone_broadcast") ~= false
        end
        idx = clampint(idx, 0, 3)
        local key = tostring(idx) .. "|" .. tostring(bcast)
        if block_handle and block_key == key then return end
        remove_block()
        local h = add_block(idx, bcast)
        if h then block_handle = h; block_key = key end
    end

    local function key_edge(id, vk)
        vk = clampint(vk, 0, 255)
        local down = false
        if vk > 0 and input and input.key_down then down = input.key_down(vk) and true or false end
        local was = key_was[id] == true
        key_was[id] = down
        return down and not was
    end

    local function pad_at(c, key)
        if not input or not input.gamepad then return nil end
        local idx = clampint(cget(c, key), 0, 3)
        local ok, p = pcall(input.gamepad, idx)
        if ok and type(p) == "table" and p.connected then return p end
        return nil
    end

    -- Raw NES pad -> libretro buttons: A=A(8), B/X=B(0), START=3, BACK=SELECT(2),
    -- D-pad or left stick past 16384 -> UP(4)/DOWN(5)/LEFT(6)/RIGHT(7).
    local function nes_buttons(c)
        local p = pad_at(c, "nes_user_index")
        local b = p and tonumber(p.buttons) or 0
        local lx = p and tonumber(p.thumb_lx) or 0
        local ly = p and tonumber(p.thumb_ly) or 0
        local out = 0
        if b & mask("A", 0x1000) ~= 0 then out = out | (1 << 8) end
        if b & (mask("B", 0x2000) | mask("X", 0x4000)) ~= 0 then out = out | (1 << 0) end
        if b & mask("START", 0x0010) ~= 0 then out = out | (1 << 3) end
        if b & mask("BACK", 0x0020) ~= 0 then out = out | (1 << 2) end
        if b & mask("DPAD_UP", 0x0001) ~= 0 or ly > 16384 then out = out | (1 << 4) end
        if b & mask("DPAD_DOWN", 0x0002) ~= 0 or ly < -16384 then out = out | (1 << 5) end
        if b & mask("DPAD_LEFT", 0x0004) ~= 0 or lx < -16384 then out = out | (1 << 6) end
        if b & mask("DPAD_RIGHT", 0x0008) ~= 0 or lx > 16384 then out = out | (1 << 7) end
        return out
    end

    -- Raw N64 pad: Xbox A -> Retro B (N64 A), X -> Retro Y (N64 B), START, LB/RB -> L/R,
    -- left trigger > 30 -> L2 (Z), D-pad -> UP..RIGHT, left/right sticks with negated Y
    -- (positive Y = down, as mupen64plus_next expects).
    local function n64_input(c)
        local p = pad_at(c, "n64_user_index")
        local b = p and tonumber(p.buttons) or 0
        local out = 0
        if b & mask("A", 0x1000) ~= 0 then out = out | (1 << 0) end
        if b & mask("X", 0x4000) ~= 0 then out = out | (1 << 1) end
        if b & mask("START", 0x0010) ~= 0 then out = out | (1 << 3) end
        if b & mask("LB", 0x0100) ~= 0 then out = out | (1 << 10) end
        if b & mask("RB", 0x0200) ~= 0 then out = out | (1 << 11) end
        if (p and tonumber(p.left_trigger) or 0) > 30 then out = out | (1 << 12) end
        if b & mask("DPAD_UP", 0x0001) ~= 0 then out = out | (1 << 4) end
        if b & mask("DPAD_DOWN", 0x0002) ~= 0 then out = out | (1 << 5) end
        if b & mask("DPAD_LEFT", 0x0004) ~= 0 then out = out | (1 << 6) end
        if b & mask("DPAD_RIGHT", 0x0008) ~= 0 then out = out | (1 << 7) end
        local function c16(v)
            v = math.floor(tonumber(v) or 0)
            if v > 32767 then return 32767 end
            if v < -32768 then return -32768 end
            return v
        end
        local lx = p and c16(p.thumb_lx) or 0
        local ly = p and c16(-(tonumber(p.thumb_ly) or 0)) or 0
        local rx = p and c16(p.thumb_rx) or 0
        local ry = p and c16(-(tonumber(p.thumb_ry) or 0)) or 0
        return out, lx, ly, rx, ry
    end

    local function key_down(vk)
        return input and input.key_down and input.key_down(vk) and true or false
    end

    -- Standalone controls: gamepad (raw, configured controller) and keyboard:
    -- arrows or WASD move, Space/Z action, X/C secondary, Enter start, Backspace back.
    local function standalone_input(c)
        local p = pad_at(c, "standalone_user_index")
        local b = p and tonumber(p.buttons) or 0
        local lx = p and tonumber(p.thumb_lx) or 0
        local ly = p and tonumber(p.thumb_ly) or 0
        local up = (b & mask("DPAD_UP", 0x0001)) ~= 0 or ly > 16384 or key_down(0x26) or key_down(0x57)
        local down = (b & mask("DPAD_DOWN", 0x0002)) ~= 0 or ly < -16384 or key_down(0x28) or key_down(0x53)
        local left = (b & mask("DPAD_LEFT", 0x0004)) ~= 0 or lx < -16384 or key_down(0x25) or key_down(0x41)
        local right = (b & mask("DPAD_RIGHT", 0x0008)) ~= 0 or lx > 16384 or key_down(0x27) or key_down(0x44)
        local action = (b & mask("A", 0x1000)) ~= 0 or key_down(0x20) or key_down(0x5A)
        local secondary = (b & (mask("B", 0x2000) | mask("X", 0x4000))) ~= 0 or key_down(0x58) or key_down(0x43)
        local start = (b & mask("START", 0x0010)) ~= 0 or key_down(0x0D)
        local back = (b & mask("BACK", 0x0020)) ~= 0 or key_down(0x08)
        local combo = start and back
        if combo then start = false end
        return { up = up, down = down, left = left, right = right, action = action,
                 secondary = secondary, start = start, back = back }, combo
    end

    local function ram_read(eng, addr)
        if not (libretro and libretro.read_u8) then return 0 end
        local v = libretro.read_u8(eng.id, addr, 2)
        if type(v) ~= "number" then return 0 end
        return v & 0xFF
    end
    local function ram_write(eng, addr, v)
        if libretro and libretro.write_u8 then
            libretro.write_u8(eng.id, addr, clampint(v, 0, 255), 2)
        end
    end

    local function apply_mute_music(eng, c)
        local st = eng.ram
        local want = cget(c, "mute_music") and true or false
        if want and not st.was_mute then
            local cur = ram_read(eng, 0x00F4)
            local alt = ram_read(eng, 0x07C5)
            st.saved_music = cur ~= 0 and cur or alt
        end
        if want then
            local evbuf = ram_read(eng, 0x07B1)
            local areabuf = ram_read(eng, 0x00F4)
            local evq = ram_read(eng, 0x00FC)
            local areaq = ram_read(eng, 0x00FB)
            local something = (evbuf ~= 0 and evbuf ~= 0x80) or areabuf ~= 0 or
                (evq ~= 0 and evq ~= 0x80) or areaq ~= 0
            if something then
                ram_write(eng, 0x00FC, 0x80)
            else
                ram_write(eng, 0x00FC, 0); ram_write(eng, 0x00FB, 0)
                ram_write(eng, 0x07B1, 0); ram_write(eng, 0x00F4, 0)
            end
        elseif st.was_mute then
            ram_write(eng, 0x00FC, 0)
            ram_write(eng, 0x07B1, 0)
            if st.saved_music ~= 0 then ram_write(eng, 0x00FB, st.saved_music) end
        end
        st.was_mute = want
    end

    local function apply_random_level_start(eng, game, c)
        if cget(c, "random_level_start") == false then return end
        local st = eng.ram
        if not st.random_picked then
            local world_count = game.world_count or 8
            local lvl_count = 4
            local force_world = clampint(cget(c, "debug_force_world"), 0, 9)
            local force_level = clampint(cget(c, "debug_force_level"), 0, 4)
            if force_world > 0 then
                local w = math.min(force_world, world_count)
                st.random_world = w - 1
                local lvl = force_level > 0 and force_level or math.random(1, lvl_count)
                if lvl > lvl_count then lvl = lvl_count end
                st.random_level = lvl - 1
                st.hard_picked = cget(c, "debug_force_hard_world") == true and game.supports_hard_worlds and
                    st.random_world == world_count - 1
            else
                st.random_world = math.random(0, world_count - 1)
                st.random_level = math.random(0, lvl_count - 1)
                st.hard_picked = cget(c, "include_hard_worlds") == true and game.supports_hard_worlds and
                    st.random_world == world_count - 1 and math.random(0, 1) == 0
            end
            st.random_picked = true
            log(string.format("RandomLevelStart (%s): picked World %d-%d%s%s", game.id,
                st.random_world + 1, st.random_level + 1, st.hard_picked and " (hard world A-D)" or "",
                force_world > 0 and " [DebugForceWorld]" or ""))
        end
        if ram_read(eng, 0x0770) == 0 then
            ram_write(eng, 0x075F, st.random_world)
            ram_write(eng, 0x075C, st.random_level)
            ram_write(eng, 0x0760, st.random_level)
            if st.hard_picked and ram_read(eng, 0x0772) >= 5 then ram_write(eng, 0x07FB, 1) end
        end
    end

    local function apply_fds(eng, game)
        if not game.fds then return false end
        local st = eng.ram
        local task = ram_read(eng, 0x07FC)
        local pulse = false
        if st.disk_valid and task ~= st.last_disk_task and (task == 2 or task == 3) then
            pulse = true
            log("FDS disk-swap: auto-answering DiskIOTask=" .. tostring(task))
        end
        st.last_disk_task = task
        st.disk_valid = true
        return pulse
    end

    local function detect_level_complete(eng)
        local st = eng.ram
        local oper = ram_read(eng, 0x0770)
        local world = ram_read(eng, 0x075F)
        local level = ram_read(eng, 0x075C)
        local complete = st.level_valid and st.last_oper == 1 and oper == 1 and
            (world ~= st.last_world or level ~= st.last_level)
        st.last_oper = oper; st.last_world = world; st.last_level = level; st.level_valid = true
        return complete, world, level
    end

    function self.ready(game)
        if game.kind == "standalone" then return true end
        local c = cfg()
        local core = cget(c, game.sys == "nes" and "nes_core" or "n64_core")
        local rom = cget(c, game.rom_key)
        if not (type(core) == "string" and core ~= "" and path_exists(core) and
                type(rom) == "string" and rom ~= "" and path_exists(rom)) then
            return false
        end
        if game.fds then
            local dir = cget(c, "nes_dir")
            if type(dir) ~= "string" then dir = "" end
            dir = dir:gsub("[/\\]+$", "")
            local bios = dir ~= "" and (dir .. "/disksys.rom") or "disksys.rom"
            if not path_exists(bios) then return false end
        end
        return true
    end

    local function fail_apply(game, msg)
        log(game.id .. ": " .. msg .. "; effect not applied")
        if active and active.name == game.id and host.clear then
            pcall(host.clear, game.id)
        end
        return false
    end

    function self.apply(game)
        local c = cfg()
        if active and active.name ~= game.id and host.clear then host.clear(active.name) end
        if game.kind == "standalone" then
            local opts = { seed = math.random(1, 2147483646) }
            if game.game == "Chess" then opts.ai = cget(c, "chess_ai") ~= false end
            if game.game == "Minesweeper" then
                opts.w = cget(c, "minesweeper_width")
                opts.h = cget(c, "minesweeper_height")
                opts.mines = cget(c, "minesweeper_mines")
            end
            local inst = Games[game.game].new(opts)
            active = { name = game.id, game = game, kind = "standalone", inst = inst }
            combo_hold = 0
            remove_block()
            update_block(c)
            log(game.id .. " applied")
            return true
        end
        local kind = game.sys
        local eng, oerr = ensure_engine(kind, c)
        if not eng then return fail_apply(game, "core/ROM not ready -- " .. tostring(oerr)) end
        -- a refresh unloads the ROM while keeping the engine; load_game_into reloads it fresh
        local ok, lerr = load_game_into(eng, game, c)
        if not ok then return fail_apply(game, "ROM not ready -- " .. tostring(lerr)) end
        active = { name = game.id, game = game, kind = "emulator", sys = kind, engine = eng }
        update_block(c)
        log(game.id .. " applied")
        return true
    end

    function self.stop(game)
        local name = type(game) == "table" and game.id or tostring(game)
        if not active or active.name ~= name then return end
        local was = active.kind
        local id = active.name
        active = nil
        combo_hold = 0
        remove_block()
        if was == "emulator" then log(id .. " cleared (paused -- core/ROM stay loaded)")
        else log(id .. " cleared") end
    end

    local function poll_keys(c)
        for _, game in ipairs(GAMES) do
            local vk = cget(c, game.test_key)
            if key_edge("trigger:" .. game.id, vk) then
                log("TestTriggerKey pressed -- forcing " .. game.id)
                if host.trigger then host.trigger(game.id) end
            end
        end
        if key_edge("clear", cget(c, "test_clear_vk")) and active then
            log("TestClearKey pressed -- clearing " .. active.name)
            if host.clear then host.clear(active.name) end
        end
        if key_edge("mute", cget(c, "mute_music_toggle_vk")) then
            c.mute_music = not (cget(c, "mute_music") and true or false)
            log("MuteMusicToggleKey pressed -- MuteMusic now " .. tostring(c.mute_music))
        end
        if key_edge("refresh", cget(c, "refresh_game_vk")) then
            if active then
                log("RefreshGameKey pressed -- forcing fresh reload of " .. active.name)
                if active.kind == "emulator" and active.engine and active.engine.id then
                    if active.engine.game_id and libretro and libretro.unload_game then
                        pcall(libretro.unload_game, active.engine.id)
                    end
                    active.engine.game_id = nil
                    active.engine.ram = new_ram_state()
                end
                if host.trigger then host.trigger(active.name) end
            else
                log("RefreshGameKey pressed but nothing is currently active")
            end
        end
    end

    function self.on_frame(dt)
        local c = cfg()
        poll_keys(c)
        if not active then return end
        update_block(c)
        dt = tonumber(dt) or 0
        if dt < 0 then dt = 0 end
        if active.kind == "emulator" then
            local eng = active.engine
            if not eng or not eng.id then return end
            if active.sys == "nes" then
                apply_mute_music(eng, c)
                apply_random_level_start(eng, active.game, c)
                local pulse = apply_fds(eng, active.game)
                local buttons = nes_buttons(c)
                local ok = libretro.run(eng.id, { buttons = buttons, lx = 0, ly = 0, rx = 0, ry = 0, pulse_r = pulse })
                if ok and cget(c, "auto_stop_on_level_complete") ~= false then
                    local complete, world, level = detect_level_complete(eng)
                    if complete then
                        log(string.format("Level complete detected (world=%d level=%d) -- stopping %s",
                            (world or 0) + 1, (level or 0) + 1, active.name))
                        if host.clear then host.clear(active.name) end
                    end
                end
            else
                local buttons, lx, ly, rx, ry = n64_input(c)
                libretro.run(eng.id, { buttons = buttons, lx = lx, ly = ly, rx = rx, ry = ry, pulse_r = false })
            end
            return
        end
        local inp, combo = standalone_input(c)
        if combo then combo_hold = combo_hold + dt else combo_hold = 0 end
        if combo_hold >= 0.5 then
            log("Universal quit combo held -- clearing " .. active.name)
            if host.clear then host.clear(active.name) end
            return
        end
        if active and active.inst then active.inst:update(dt, inp) end
    end

    function self.has_active() return active ~= nil end
    function self.active_name() return active and active.name or nil end

    function self.on_hud(hud, w, h)
        if not active then return false end
        if active.kind == "emulator" then
            hud.rect(0, 0, w, h, 0xFF000000)
            if active.engine and active.engine.id and libretro and libretro.draw then
                libretro.draw(active.engine.id, 0, 0, w, h)
            end
            return true
        end
        render_standalone(hud, w, h, active.game, active.inst)
        return true
    end

    function self.status()
        local s = { active = active and active.name or nil, kind = active and active.kind or nil }
        if active then
            s.sys = active.sys
            if active.kind == "emulator" and active.engine then
                s.engine_id = active.engine.id
                s.loaded_game = active.engine.game_id
            end
        end
        local es = {}
        for _, kind in ipairs({ "nes", "n64" }) do
            local e = engines[kind]
            if e and e.id then es[kind] = { id = e.id, signature = e.signature, game = e.game_id } end
        end
        s.engines = es
        return s
    end

    function self.register(add)
        for _, game in ipairs(GAMES) do
            local e = {
                weight = 5, manual = true, min_ms = 10000, max_ms = 20000,
                start = function(me, api) return self.apply(game) end,
                stop = function(me) self.stop(game) end,
                ready = function() return self.ready(game) end,
            }
            add("challenges", game.id, game.display, e)
        end
    end

    function self.add_defaults(def)
        for k, v in pairs(M.defaults()) do if def[k] == nil then def[k] = v end end
    end

    function self.sanitize(c)
        c.nes_user_index = clampint(cget(c, "nes_user_index"), 0, 3)
        c.n64_user_index = clampint(cget(c, "n64_user_index"), 0, 3)
        c.standalone_user_index = clampint(cget(c, "standalone_user_index"), 0, 3)
        c.test_clear_vk = clampint(cget(c, "test_clear_vk"), 0, 255)
        c.refresh_game_vk = clampint(cget(c, "refresh_game_vk"), 0, 255)
        c.mute_music_toggle_vk = clampint(cget(c, "mute_music_toggle_vk"), 0, 255)
        c.debug_force_world = clampint(cget(c, "debug_force_world"), 0, 9)
        c.debug_force_level = clampint(cget(c, "debug_force_level"), 0, 4)
        c.minesweeper_width = clampint(cget(c, "minesweeper_width"), 2, 32)
        c.minesweeper_height = clampint(cget(c, "minesweeper_height"), 2, 32)
        c.minesweeper_mines = clampint(cget(c, "minesweeper_mines"), 1, c.minesweeper_width * c.minesweeper_height - 1)
        c.n64_renderer = tostring(cget(c, "n64_renderer")):lower() == "software" and "software" or "hardware"
        for _, game in ipairs(GAMES) do c[game.test_key] = clampint(cget(c, game.test_key), 0, 255) end
        c.nes_broadcast = cget(c, "nes_broadcast") ~= false
        c.n64_broadcast = cget(c, "n64_broadcast") ~= false
        c.standalone_broadcast = cget(c, "standalone_broadcast") ~= false
        c.chess_ai = cget(c, "chess_ai") ~= false
        c.mute_music = cget(c, "mute_music") and true or false
        c.auto_stop_on_level_complete = cget(c, "auto_stop_on_level_complete") ~= false
        c.random_level_start = cget(c, "random_level_start") ~= false
        c.include_hard_worlds = cget(c, "include_hard_worlds") == true
        c.debug_force_hard_world = cget(c, "debug_force_hard_world") == true
    end

    function self.render_page(ui, c)
        c = c or cfg()
        c = c or D
        local function text_row(label, value, max)
            if ui.text_row then return ui.text_row(label, value, max) end
            return value
        end
        ui.section("Challenges: emulator cores, ROMs and BIOS")
        ui.hint("Bring your own libretro cores (FCEUmm for NES/FDS, mupen64plus_next for N64), ROM dumps and, for FDS, disksys.rom in the NES system folder. No copyrighted files are bundled. Relative paths resolve against the mods folder; missing files are logged and the effect does not start.", 56)
        ui.label("NES / FDS")
        c.nes_core = text_row("NES core path", tostring(c.nes_core or ""), 200)
        c.nes_dir = text_row("NES system/save folder (disksys.rom here)", tostring(c.nes_dir or ""), 200)
        c.nes_rom = text_row("Super Mario Bros. ROM path", tostring(c.nes_rom or ""), 200)
        c.nes_lost_levels_rom = text_row("Lost Levels FDS image path", tostring(c.nes_lost_levels_rom or ""), 200)
        c.nes_user_index = ui.prop_int_row("NES controller XInput index (0-3)", c.nes_user_index, 0, 3, 1)
        c.nes_broadcast = ui.checkbox_row("Block Mad2 input on all controllers for NES", c.nes_broadcast)
        c.mute_music = ui.checkbox_row("MuteMusic (silence NES music, keep sound effects)", c.mute_music)
        c.mute_music_toggle_vk = ui.prop_int_row("MuteMusic toggle key (VK, 0 = off)", c.mute_music_toggle_vk, 0, 255, 1)
        c.auto_stop_on_level_complete = ui.checkbox_row("AutoStopOnLevelComplete", c.auto_stop_on_level_complete)
        c.random_level_start = ui.checkbox_row("RandomLevelStart", c.random_level_start)
        c.include_hard_worlds = ui.checkbox_row("IncludeHardWorlds (parked: Worlds A-D inert, as in source)", c.include_hard_worlds)
        c.debug_force_world = ui.prop_int_row("DebugForceWorld (1-8, 0 = random)", c.debug_force_world, 0, 8, 1)
        c.debug_force_level = ui.prop_int_row("DebugForceLevel (1-4, 0 = random)", c.debug_force_level, 0, 4, 1)
        c.debug_force_hard_world = ui.checkbox_row("DebugForceHardWorld (parked/inert)", c.debug_force_hard_world)
        c.nes_test_trigger_vk = ui.prop_int_row("NesChallenge test key (VK, 0 = off)", c.nes_test_trigger_vk, 0, 255, 1)
        c.nes_lost_levels_test_trigger_vk = ui.prop_int_row("NesLostLevelsChallenge test key", c.nes_lost_levels_test_trigger_vk, 0, 255, 1)
        ui.space(4)
        ui.label("N64")
        c.n64_core = text_row("N64 core path", tostring(c.n64_core or ""), 200)
        c.n64_dir = text_row("N64 system/save folder", tostring(c.n64_dir or ""), 200)
        c.n64_rom = text_row("Super Mario 64 ROM path", tostring(c.n64_rom or ""), 200)
        c.n64_user_index = ui.prop_int_row("N64 controller XInput index (0-3)", c.n64_user_index, 0, 3, 1)
        c.n64_broadcast = ui.checkbox_row("Block Mad2 input on all controllers for N64", c.n64_broadcast)
        local hw = ui.checkbox_row("N64 hardware renderer (GLideN64; off = Angrylion software)", tostring(c.n64_renderer) ~= "software")
        c.n64_renderer = hw and "hardware" or "software"
        c.n64_test_trigger_vk = ui.prop_int_row("N64Sm64Challenge test key (VK, 0 = off)", c.n64_test_trigger_vk, 0, 255, 1)
        ui.hint("Hardware rendering needs an OpenGL context; if it cannot be created the load fails with a clear message and you can switch to software here.", 36)
        ui.space(4)
        ui.label("Shared challenge keys (emulators and standalone games)")
        c.test_clear_vk = ui.prop_int_row("TestClearKey (VK, 0 = off; default 118 = F7)", c.test_clear_vk, 0, 255, 1)
        c.refresh_game_vk = ui.prop_int_row("RefreshGameKey (VK, 0 = off; default 82 = R)", c.refresh_game_vk, 0, 255, 1)
        ui.hint("Clear pauses an emulator challenge (core/ROM stay loaded) and stops a standalone game. Refresh reloads the ROM/re-rolls RandomLevelStart for an emulator, or restarts the active standalone game.", 40)
        ui.space(4)
        ui.label("Standalone games")
        c.standalone_user_index = ui.prop_int_row("Standalone controller XInput index (0-3)", c.standalone_user_index, 0, 3, 1)
        c.standalone_broadcast = ui.checkbox_row("Block Mad2 input on all controllers for standalone games", c.standalone_broadcast)
        c.chess_ai = ui.checkbox_row("Chess opponent AI (off = two players)", c.chess_ai)
        c.minesweeper_width = ui.prop_int_row("Minesweeper width (2-32)", c.minesweeper_width, 2, 32, 1)
        c.minesweeper_height = ui.prop_int_row("Minesweeper height (2-32)", c.minesweeper_height, 2, 32, 1)
        c.minesweeper_mines = ui.prop_int_row("Minesweeper mines", c.minesweeper_mines, 1, c.minesweeper_width * c.minesweeper_height - 1, 1)
        for _, game in ipairs(GAMES) do
            if game.kind == "standalone" then
                c[game.test_key] = ui.prop_int_row(game.display .. " test key (VK, 0 = off)", c[game.test_key], 0, 255, 1)
            end
        end
        ui.hint("Standalone controls: D-pad/left stick or arrows/WASD move; A (Space/Z) action; B/X (X/C) secondary; Start (Enter) new game; Back+Start held (Backspace+Enter) quits. No auto-revert: Clear stops it and restores the picture and input.", 56)
        ui.hint("Standalone challenge: active = " .. tostring(active and active.name or "none") .. ", engines = " ..
            (engines.nes and ("NES#" .. tostring(engines.nes.id) .. (engines.nes.game_id and (":" .. engines.nes.game_id) or ":empty")) or "NES:none") .. ", " ..
            (engines.n64 and ("N64#" .. tostring(engines.n64.id) .. (engines.n64.game_id and (":" .. engines.n64.game_id) or ":empty")) or "N64:none"), 36)
    end

    function self.shutdown()
        active = nil
        combo_hold = 0
        remove_block()
        close_engine("nes")
        close_engine("n64")
        engines = {}
        key_was = {}
    end

    return self
end

return M
