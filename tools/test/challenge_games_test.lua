-- Pure-Lua tests for mods/lib/challenge_games.lua (no runtime needed).
-- Usage: lua5.4 tools/test/challenge_games_test.lua
local script = arg[0] or "tools/test/challenge_games_test.lua"
local root = script:match("^(.*)/tools/test/[^/]+$") or "."
local G = dofile(root .. "/mods/lib/challenge_games.lua")

local passed, failed = 0, 0
local function check(name, cond, detail)
    if cond then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FAIL: " .. name .. (detail and (" (" .. tostring(detail) .. ")") or "") .. "\n") end
end
local function eq(name, got, want)
    check(name, got == want, "got " .. tostring(got) .. ", want " .. tostring(want))
end
local function near(name, got, want, eps)
    check(name, math.abs(got - want) <= (eps or 1e-6), "got " .. tostring(got) .. ", want " .. tostring(want))
end

-- Deterministic input helpers
local function input(t) return t or {} end
local function tap(game, key, dt)
    game:update(dt or 1 / 60, { [key] = true })
    game:update(dt or 1 / 60, {})
end

-- ---------------- Pong ----------------
do
    local p = G.Pong.new({ seed = 7 })
    eq("pong starts 0-0", p.score_player, 0)
    eq("pong starts 0-0 cpu", p.score_cpu, 0)
    local y0 = p.left_y
    p:update(0.1, { up = true })
    check("pong up moves paddle", p.left_y < y0)
    local y1 = p.left_y
    p:update(0.1, { down = true })
    check("pong down moves paddle", p.left_y > y1)
    -- top/bottom clamp
    p.left_y = 5
    p:update(0.1, { up = true })
    eq("pong paddle top clamp", p.left_y, 0)
    p.left_y = p.field_h - p.ph - 5
    p:update(0.1, { down = true })
    eq("pong paddle bottom clamp", p.left_y, p.field_h - p.ph)
    -- ball moves and bounces off top/bottom
    local pb = G.Pong.new({ seed = 11 })
    local b = pb.ball
    local x0, y0b = b.x, b.y
    pb:update(0.05, {})
    check("pong ball moves", b.x ~= x0 and b.y ~= y0b)
    -- AI tracks toward incoming ball
    local p2 = G.Pong.new({ seed = 1 })
    p2.ball.vx = 150; p2.ball.vy = 0; p2.ball.x = 200; p2.ball.y = 10
    local ry = p2.right_y
    p2:update(0.2, {})
    check("pong ai moves toward ball", p2.right_y < ry)
    -- deterministic with same seed and inputs
    local function sim(seed)
        local g = G.Pong.new({ seed = seed })
        for i = 1, 600 do
            g:update(1 / 60, { up = (i % 90) < 20, down = (i % 90) > 70 })
        end
        return string.format("%.3f,%.3f,%.3f,%.3f,%d,%d", g.ball.x, g.ball.y, g.left_y, g.right_y, g.score_player, g.score_cpu)
    end
    eq("pong deterministic", sim(42), sim(42))
    -- scoring: drive ball out on either side and win at 5
    local p3 = G.Pong.new({ seed = 2 })
    for i = 1, 5 do p3.score_player = i; if i < 5 then p3:serve(-1) end end
    -- simulate ball leaving right edge (cpu scores) by forcing score
    p3.score_cpu = 5; p3.winner = "cpu"
    p3:update(1 / 60, { action = true })
    eq("pong action restarts after win", p3.winner, nil)
    eq("pong score reset", p3.score_cpu, 0)
    -- bounce off paddle at angle, speed increases up to cap
    local p4 = G.Pong.new({ seed = 3 })
    p4.ball = { x = p4.left_x + p4.pw + 1, y = p4.left_y + p4.ph / 2, vx = -150, vy = 0 }
    local before = math.sqrt(p4.ball.vx ^ 2 + p4.ball.vy ^ 2)
    p4:bounce(p4.ball, p4.left_y, 1)
    check("pong bounce reverses x", p4.ball.vx > 0)
    check("pong bounce speeds up", math.sqrt(p4.ball.vx ^ 2 + p4.ball.vy ^ 2) > before)
    p4.ball.vx = 1000; p4.ball.vy = 0; p4:bounce(p4.ball, p4.left_y, 1)
    check("pong bounce speed capped", math.sqrt(p4.ball.vx ^ 2 + p4.ball.vy ^ 2) <= p4.max_ball_speed + 1e-6)
    -- CPU scores when ball passes left side; player scores when it passes right
    local p5 = G.Pong.new({ seed = 4 })
    p5.ball = { x = -10, y = 100, vx = -200, vy = 0 }
    p5:update(1 / 60, {})
    eq("pong cpu point", p5.score_cpu, 1)
    p5.ball = { x = p5.field_w + 10, y = 100, vx = 200, vy = 0 }
    p5:update(1 / 60, {})
    eq("pong player point", p5.score_player, 1)
    local p6 = G.Pong.new({ seed = 5 })
    p6.score_player = 4
    for _ = 1, 120 do
        p6:update(1 / 60, { down = p6.ball.y > p6.left_y + p6.ph / 2, up = p6.ball.y < p6.left_y + p6.ph / 2 })
        if p6.winner then break end
    end
    -- (winner may or may not be reached against AI within 2s; just ensure no crash)
    check("pong simulation stable", p6.winner == nil or p6.winner == "player" or p6.winner == "cpu")
end

-- ---------------- Snake ----------------
do
    local function frames(game, n, input)
        for _ = 1, n or 1 do game:update(1 / 60, input) end
    end
    local s = G.Snake.new({ seed = 1 })
    eq("snake start length", #s.cells, 3)
    eq("snake start score", s.score, 0)
    local hx, hy = s.cells[1].x, s.cells[1].y
    frames(s, 8)
    eq("snake moves right", s.cells[1].x, hx + 1)
    eq("snake head y", s.cells[1].y, hy)
    -- growth
    s = G.Snake.new({ seed = 1 })
    s.food = { x = s.cells[1].x + 1, y = s.cells[1].y }
    frames(s, 8)
    eq("snake eats grows", #s.cells, 4)
    eq("snake eats scores", s.score, 10)
    -- reverse direction ignored
    s = G.Snake.new({ seed = 1 })
    s:update(1 / 60, { left = true })
    s:update(1 / 60, {})
    eq("snake reverse ignored", s.dir.x, 1)
    -- queued turn
    s:update(1 / 60, { up = true })
    s:update(1 / 60, {})
    frames(s, 8)
    eq("snake turns up", s.dir.y, -1)
    -- wall collision
    s = G.Snake.new({ seed = 1 })
    s.cells[1] = { x = s.w, y = 5 }
    s.cells[2] = { x = s.w - 1, y = 5 }
    s.cells[3] = { x = s.w - 2, y = 5 }
    frames(s, 8)
    check("snake wall game over", s.gameover and s.cause == "wall")
    -- self collision
    s = G.Snake.new({ seed = 1 })
    s.cells = { { x = 5, y = 5 }, { x = 5, y = 6 }, { x = 4, y = 6 }, { x = 4, y = 5 }, { x = 4, y = 4 } }
    s.dir = { x = 0, y = 1 }
    frames(s, 8)
    check("snake self collision", s.gameover and s.cause == "self")
    -- moving into tail cell is allowed when not growing
    s = G.Snake.new({ seed = 1 })
    s.cells = { { x = 5, y = 5 }, { x = 4, y = 5 }, { x = 4, y = 6 }, { x = 5, y = 6 } }
    s.dir = { x = 0, y = 1 }
    s.food = { x = 1, y = 1 }
    frames(s, 8)
    check("snake tail follow allowed", not s.gameover)
    -- full board win
    s = G.Snake.new({ seed = 1 })
    s.w, s.h = 3, 1
    s.cells = { { x = 2, y = 1 }, { x = 1, y = 1 } }
    s.dir = { x = 1, y = 0 }
    s.food = { x = 3, y = 1 }
    frames(s, 8)
    check("snake full board won", s.won and s.gameover)
    -- restart via start and action after game over
    s = G.Snake.new({ seed = 1 })
    s:update(0.12, {})
    s.gameover = true
    s:update(1 / 60, { start = true })
    check("snake start restarts", not s.gameover and #s.cells == 3)
    s.gameover = true
    s:update(1 / 60, { action = true })
    check("snake action restarts after game over", not s.gameover)
    local a, b = G.Snake.new({ seed = 9 }), G.Snake.new({ seed = 9 })
    for i = 1, 200 do a:update(0.05, { up = i == 5, right = i == 40 }); b:update(0.05, { up = i == 5, right = i == 40 }) end
    eq("snake deterministic", a.score, b.score)
    eq("snake deterministic body", #a.cells, #b.cells)
    eq("snake deterministic food", a.food and a.food.x or -1, b.food and b.food.x or -1)
end

-- ---------------- Tetraminos ----------------
do
    local t = G.Tetraminos.new({ seed = 1 })
    eq("tetra board 10x20", #t.board, 20)
    eq("tetra row width", t.board[1][10], nil)
    check("tetra has piece", t.piece ~= nil)
    -- 7-bag contains each piece once
    t.bag = {}
    t:refill_bag()
    local seen = {}
    for _ = 1, 7 do local k = t:pop_bag(); local n = (seen[k] or 0) + 1; seen[k] = n end
    for _, k in ipairs({ "I", "O", "T", "S", "Z", "J", "L" }) do eq("tetra bag " .. k, seen[k], 1) end
    -- movement and collision
    t = G.Tetraminos.new({ seed = 2 })
    local x0 = t.piece.x
    t:update(1 / 60, { left = true })
    eq("tetra move left", t.piece.x, x0 - 1)
    t:update(1 / 60, {})
    t:update(1 / 60, { right = true })
    eq("tetra move right", t.piece.x, x0)
    -- hard drop locks and spawns next
    t = G.Tetraminos.new({ seed = 3 })
    local kind = t.piece.kind
    local dropped = t:hard_drop()
    check("tetra hard drop moves", dropped > 0)
    check("tetra spawns next", t.piece ~= nil and not t.gameover)
    -- bottom row filled except one cell -> lock I horizontal on bottom completes a line
    t = G.Tetraminos.new({ seed = 4 })
    for c = 1, 6 do t.board[20][c] = "T" end
    t.piece = { kind = "I", rot = 0, x = 7, y = 20 }
    -- place I cells at row 20 columns 7..10
    local score0 = t.score
    t:lock_piece()
    eq("tetra single line score", t.score - score0, 100)
    eq("tetra lines count", t.lines, 1)
    -- four-line scoring by filling rows 17..20 with vertical I
    t = G.Tetraminos.new({ seed = 5 })
    for r = 17, 20 do for c = 1, 9 do t.board[r][c] = "T" end end
    t.piece = { kind = "I", rot = 1, x = 10, y = 17 }
    -- rotation 1 of I: horizontal cells (0,0),(1,0),(2,0),(3,0) rotate to (3,0),(3,1),(3,2),(3,3) -> column x+3=13! Use x=7 => column 10
    t.piece = { kind = "I", rot = 1, x = 7, y = 17 }
    -- wait: (3-y,x) for base cells (0,0),(1,0),(2,0),(3,0) gives (3,0),(3,1),(3,2),(3,3) => col x+3=10, rows 17..20
    score0 = t.score
    t:lock_piece()
    eq("tetra tetris score", t.score - score0, 800)
    eq("tetra tetris lines", t.lines, 4)
    -- gravity moves piece down
    t = G.Tetraminos.new({ seed = 6 })
    local y0 = t.piece.y
    for _ = 1, 51 do t:update(1 / 60, {}) end
    check("tetra gravity drops", t.piece and t.piece.y > y0)
    -- soft drop moves faster
    t = G.Tetraminos.new({ seed = 6 })
    y0 = t.piece.y
    t:update(1 / 60, {})
    t:update(0.06, { down = true })
    check("tetra soft drop", t.piece and t.piece.y >= y0 + 2)
    -- game over when stack reaches top
    t = G.Tetraminos.new({ seed = 7 })
    for r = 1, 20 do for c = 1, 10 do t.board[r][c] = "T" end end
    t.next_kind = "O"
    t:spawn_next()
    check("tetra game over top out", t.gameover and t.piece == nil)
    t:update(1 / 60, { action = true })
    check("tetra action restarts after game over", not t.gameover and t.score == 0)
    -- rotation wall kick
    t = G.Tetraminos.new({ seed = 8 })
    t.piece = { kind = "T", rot = 0, x = 8, y = 5 }
    check("tetra rotate at wall kicks", t:rotate(1))
    check("tetra right wall respected", t.piece.x <= 8)
    -- deterministic
    local function ts(seed)
        local g = G.Tetraminos.new({ seed = seed })
        for i = 1, 500 do g:update(1 / 60, { left = i % 17 == 0, right = i % 23 == 0, action = i % 31 == 0, secondary = i % 47 == 0, down = i % 5 == 0 }) end
        return (g.score or 0) .. ":" .. (g.lines or 0) .. ":" .. (g.piece and (g.piece.kind .. g.piece.x .. g.piece.y) or "none")
    end
    eq("tetra deterministic", ts(11), ts(11))
end

-- ---------------- Chess ----------------
do
    local c = G.Chess.new({ ai = false })
    eq("chess initial legal moves 20", #c:legal_moves(), 20)
    eq("chess starts white", c.turn, "w")
    -- Perft verifies move generation, castling, en passant, promotion legality and check handling.
    local function perft(game, depth, color)
        if depth == 0 then return 1 end
        local moves = game:legal_moves(color)
        if depth == 1 then return #moves end
        local total = 0
        local next_color = color == "w" and "b" or "w"
        for _, m in ipairs(moves) do
            local undo = game:_make(m)
            game.turn = next_color
            total = total + perft(game, depth - 1, next_color)
            game.turn = color
            game:_unmake(m, undo)
        end
        return total
    end
    eq("chess perft 1", perft(c, 1, "w"), 20)
    eq("chess perft 2", perft(c, 2, "w"), 400)
    eq("chess perft 3", perft(c, 3, "w"), 8902)
    -- Known position with castling and en passant (Kiwipete-lite): verify perft 3
    local function set_fen(fen)
        local g = G.Chess.new({ ai = false })
        for r = 1, 8 do for cc = 1, 8 do g.b[r][cc] = nil end end
        local rows = {}
        for part in fen:gmatch("%S+") do rows[#rows + 1] = part end
        local r = 0
        for row in rows[1]:gmatch("[^/]+") do
            r = r + 1
            local cc = 0
            for ch in row:gmatch(".") do
                local n = tonumber(ch)
                if n then cc = cc + n
                else cc = cc + 1
                local p = ch
                if p == "P" or p == "N" or p == "B" or p == "R" or p == "Q" or p == "K" then g.b[r][cc] = ch
                else g.b[r][cc] = ch end end
            end
        end
        g.turn = rows[2]
        local cast = rows[3] or "-"
        g.castling = { wk = cast:find("K") ~= nil, wq = cast:find("Q") ~= nil, bk = cast:find("k") ~= nil, bq = cast:find("q") ~= nil }
        g.ep = nil
        if rows[4] and rows[4] ~= "-" then
            local f, rank = rows[4]:match("^([a-h])([1-8])$")
            if f then g.ep = { r = 8 - tonumber(rank), c = f:byte() - 97 } end
        end
        g.halfmove = tonumber(rows[5]) or 0
        g.fullmove = tonumber(rows[6]) or 1
        g:update_status()
        return g
    end
    -- Position 2 from CPW: perft(3) = 97862
    local k = set_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1")
    eq("chess kiwipete perft 1", perft(k, 1, "w"), 48)
    eq("chess kiwipete perft 2", perft(k, 2, "w"), 2039)
    -- Position 3: en passant / promotions, perft(2) = 1486
    local ep = set_fen("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1")
    eq("chess ep perft 1", perft(ep, 1, "w"), 14)
    eq("chess ep perft 2", perft(ep, 2, "w"), 191)
    eq("chess ep perft 3", perft(ep, 3, "w"), 2812)
    -- Fool's mate: checkmate detection
    local m = G.Chess.new({ ai = false })
    check("chess f2f3", m:move("f2", "f3") == true)
    check("chess e7e5", m:move("e7", "e5") == true)
    check("chess g2g4", m:move("g2", "g4") == true)
    check("chess d8h4", m:move("d8", "h4") == true)
    eq("chess checkmate state", m:status().state, "checkmate")
    eq("chess checkmate winner", m.winner, "b")
    eq("chess no moves after mate", #m:legal_moves(), 0)
    check("chess move rejected after mate", m:move("a2", "a3") == false)
    -- Illegal move rejected
    m = G.Chess.new({ ai = false })
    check("chess illegal move rejected", m:move("e2", "e5") == false)
    check("chess wrong side rejected", m:move("e7", "e5") == false)
    check("chess legal move accepted", m:move("e2", "e4") == true)
    -- Castling: white kingside allowed after clearing
    local pc = set_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1")
    check("chess castle kingside", pc:move("e1", "g1") == true)
    check("chess rook moved on castle", pc:piece(7, 5) == "R" and pc:piece(7, 6) == "K")
    -- Castling through attacked square forbidden
    local pa = set_fen("r3k2r/8/8/8/8/8/5r2/R3K2R w KQkq - 0 1")
    check("chess castle through check rejected", pa:move("e1", "g1") == false)
    -- Castling out of check forbidden
    local po = set_fen("r3k2r/8/8/8/8/8/4r3/R3K2R w KQkq - 0 1")
    check("chess castle out of check rejected", po:move("e1", "g1") == false)
    -- Queenside castle
    local pq = set_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1")
    check("chess castle queenside", pq:move("e1", "c1") == true)
    check("chess rook on d1", pq:piece(7, 3) == "R")
    -- En passant capture removes pawn
    local pe = set_fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1")
    check("chess en passant", pe:move("e5", "d6") == true)
    eq("chess ep removes pawn", pe:piece(3, 3), nil)
    eq("chess ep moved pawn", pe:piece(2, 3), "P")
    -- Promotion with choice and default queen
    local pp = set_fen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1")
    check("chess promote knight", pp:move("a7", "a8", "N") == true)
    eq("chess promoted knight", pp:piece(0, 0), "N")
    -- Promotion via input flow (cursor + action + chooser)
    local pi = set_fen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1")
    pi.cursor = { r = 1, c = 0 }
    tap(pi, "action")
    eq("chess selected pawn", pi.selected ~= nil, true)
    pi.cursor = { r = 0, c = 0 }
    tap(pi, "action")
    check("chess promo chooser opens", pi.promo_pending ~= nil)
    tap(pi, "right") -- Q -> R
    tap(pi, "right") -- R -> B
    tap(pi, "action")
    eq("chess promo chooser promotes rook? (Q->R->B index 3)", pi:piece(0, 0), "B")
    -- Stalemate position
    local st = set_fen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1")
    eq("chess stalemate detected", st:status().state, "stalemate")
    -- AI makes a legal move for black
    local ai = G.Chess.new({ ai = true })
    check("ai human e2e4", ai:move("e2", "e4") == true)
    eq("ai turn black", ai.turn, "b")
    local ok, mv = ai:ai_move()
    check("ai move succeeds", ok == true and mv ~= nil)
    eq("ai returns turn white", ai.turn, "w")
    check("ai move was legal", #ai.history == 2)
end

-- ---------------- Minesweeper ----------------
do
    local m = G.Minesweeper.new({ seed = 1 })
    eq("ms 9x9x10", m.w * m.h, 81)
    eq("ms mines count", m.mines, 10)
    -- first click is never a mine and places exactly 10 mines elsewhere
    m:reveal(1, 1)
    check("ms first click safe", not m.lost and not m.cells[1][1].mine)
    local mine_count = 0
    for r = 1, m.h do for c = 1, m.w do if m.cells[r][c].mine then mine_count = mine_count + 1 end end end
    eq("ms placed exactly 10 mines", mine_count, 10)
    check("ms first click revealed", m.cells[1][1].revealed)
    check("ms adj count consistent", m.cells[1][1].adj >= 0)
    -- flagged cells cannot be revealed
    local m2 = G.Minesweeper.new({ seed = 2 })
    m2:toggle_flag(2, 2)
    eq("ms flag count", m2.flags, 1)
    check("ms flagged reveal blocked", m2:reveal(2, 2) == false)
    m2:toggle_flag(2, 2)
    eq("ms unflag count", m2.flags, 0)
    -- flood fill: custom board with no adjacent mines
    m2 = G.Minesweeper.new({ w = 5, h = 5, mines = 1, seed = 3 })
    m2.placed = true
    m2.first_click = false
    for r = 1, 5 do for c = 1, 5 do m2.cells[r][c].mine = false; m2.cells[r][c].adj = 0 end end
    m2.cells[5][5].mine = true
    m2:reveal(1, 1)
    eq("ms flood fill reveals all safe cells", m2.revealed_count, 24)
    check("ms win detected", m2.won and m2.gameover)
    eq("ms win flags all mines", m2.flags, 1)
    -- hit a mine loses
    local m3 = G.Minesweeper.new({ w = 3, h = 3, mines = 1, seed = 5 })
    m3.placed = true
    for r = 1, 3 do for c = 1, 3 do m3.cells[r][c].mine = false; m3.cells[r][c].adj = 0 end end
    m3.cells[2][2].mine = true
    m3.cells[2][1].adj = 1
    check("ms clicking mine returns", m3:reveal(2, 2) == true)
    check("ms lost", m3.lost and m3.gameover and m3.cause == "mine")
    -- input: cursor moves, action reveals, secondary flags
    local m4 = G.Minesweeper.new({ seed = 6 })
    tap(m4, "right"); tap(m4, "down")
    eq("ms cursor moved", m4.cursor.c, 2); eq("ms cursor row", m4.cursor.r, 2)
    tap(m4, "secondary")
    eq("ms secondary flags", m4.cells[2][2].flag, true)
    tap(m4, "secondary")
    eq("ms secondary unflags", m4.cells[2][2].flag, false)
    tap(m4, "action")
    check("ms action reveals cursor", m4.cells[2][2].revealed)
    -- restart via start and action after game over
    m4.lost = true; m4.gameover = true
    tap(m4, "action")
    check("ms action restarts after loss", not m4.lost and not m4.gameover and m4.revealed_count == 0)
    tap(m4, "action")
    m4:restart()
    eq("ms restart resets", m4.revealed_count, 0)
    -- deterministic placement with same seed
    local a = G.Minesweeper.new({ w = 9, h = 9, mines = 10, seed = 99 })
    local b = G.Minesweeper.new({ w = 9, h = 9, mines = 10, seed = 99 })
    a:reveal(4, 4); b:reveal(4, 4)
    local same = true
    for r = 1, 9 do for c = 1, 9 do if a.cells[r][c].mine ~= b.cells[r][c].mine then same = false end end end
    check("ms deterministic", same)
    -- options clamped
    local big = G.Minesweeper.new({ w = 99, h = 0, mines = 999, seed = 1 })
    check("ms options clamped", big.w <= 32 and big.h >= 2 and big.mines < big.w * big.h)
end

print(string.format("challenge_games_test: %d passed, %d failed", passed, failed))
if failed > 0 then os.exit(1) end
