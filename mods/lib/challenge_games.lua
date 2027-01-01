-- Pure rule logic for the five self-contained Minigame Challenges (no runtime/graphics dependencies).
-- Load with require("challenge_games"). Every game exposes:
--   game:update(dt, input)  advance by dt seconds with logical input {up,down,left,right,action,secondary,start,back}
--   game:restart()          reset to a fresh round
--   game:status()           small summary table for tests/HUD
-- Input is polled state; games detect their own press edges internally.

local M = {}

local function clamp(v, lo, hi)
    if v < lo then return lo end
    if v > hi then return hi end
    return v
end

local function pressed(self, input, name)
    local now = input and input[name] and true or false
    local was = self._prev and self._prev[name] and true or false
    return now and not was
end

local function remember_input(self, input)
    self._prev = self._prev or {}
    for _, k in ipairs({ "up", "down", "left", "right", "action", "secondary", "start", "back" }) do
        self._prev[k] = input and input[k] and true or false
    end
end

local function new_rng(seed)
    local s = math.floor(tonumber(seed) or 1) % 2147483647
    if s <= 0 then s = s + 2147483646 end
    return { state = s }
end

local function rng_next(rng)
    rng.state = (rng.state * 1103515245 + 12345) % 2147483648
    return rng.state / 2147483648
end

local function rng_int(rng, lo, hi)
    return lo + math.floor(rng_next(rng) * (hi - lo + 1))
end

local function new_seed(opts, fallback)
    if type(opts) == "table" and opts.seed ~= nil then return opts.seed end
    if type(opts) == "number" then return opts end
    return fallback or 1
end

-------------------------------------------------------------------------------
-- PongChallenge
-------------------------------------------------------------------------------
local Pong = {}
Pong.__index = Pong

function Pong.new(opts)
    local self = setmetatable({}, Pong)
    self.rng = new_rng(new_seed(opts, 1))
    self:restart()
    return self
end

function Pong:restart()
    self.field_w = 320
    self.field_h = 240
    self.pw, self.ph = 8, 44
    self.ball_r = 4
    self.left_x = 12
    self.right_x = self.field_w - 12 - self.pw
    self.left_y = (self.field_h - self.ph) / 2
    self.right_y = (self.field_h - self.ph) / 2
    self.player_speed = 220
    self.ai_speed = 165
    self.max_ball_speed = 360
    self.win_score = 5
    self.score_player = 0
    self.score_cpu = 0
    self.winner = nil
    self._prev = {}
    self:serve()
end

function Pong:serve(direction)
    local dir = direction or (rng_next(self.rng) < 0.5 and -1 or 1)
    local angle = (rng_next(self.rng) - 0.5) * 0.9
    local speed = 150
    self.ball = {
        x = self.field_w / 2,
        y = self.field_h / 2,
        vx = math.cos(angle) * speed * dir,
        vy = math.sin(angle) * speed,
    }
end

function Pong:update(dt, input)
    if self.winner then
        if pressed(self, input, "action") or pressed(self, input, "start") then self:restart() end
        remember_input(self, input)
        return
    end
    dt = math.max(0, math.min(tonumber(dt) or 0, 0.1))
    if input and input.up then self.left_y = clamp(self.left_y - self.player_speed * dt, 0, self.field_h - self.ph) end
    if input and input.down then self.left_y = clamp(self.left_y + self.player_speed * dt, 0, self.field_h - self.ph) end
    -- Opponent AI: tracks the ball while it approaches the right paddle, otherwise drifts to the center.
    local target
    if self.ball.vx > 0 then
        target = self.ball.y - self.ph / 2
    else
        target = (self.field_h - self.ph) / 2
    end
    local max_step = self.ai_speed * dt
    local dy = clamp(target - self.right_y, -max_step, max_step)
    self.right_y = clamp(self.right_y + dy, 0, self.field_h - self.ph)
    if dt > 0 then self:move_ball(dt) end
    remember_input(self, input)
end

function Pong:move_ball(dt)
    local b = self.ball
    local speed = math.sqrt(b.vx * b.vx + b.vy * b.vy)
    local steps = math.max(1, math.ceil(speed * dt / 3))
    local h = dt / steps
    for _ = 1, steps do
        local prev_x = b.x
        b.x = b.x + b.vx * h
        b.y = b.y + b.vy * h
        if b.y - self.ball_r < 0 then b.y = self.ball_r; b.vy = math.abs(b.vy) end
        if b.y + self.ball_r > self.field_h then b.y = self.field_h - self.ball_r; b.vy = -math.abs(b.vy) end
        if self:ball_hits_paddle(b, self.left_x, self.left_y) and b.vx < 0 then
            b.x = self.left_x + self.pw + self.ball_r
            self:bounce(b, self.left_y, 1)
        elseif self:ball_hits_paddle(b, self.right_x, self.right_y) and b.vx > 0 then
            b.x = self.right_x - self.ball_r
            self:bounce(b, self.right_y, -1)
        end
        if b.x + self.ball_r < 0 then
            self.score_cpu = self.score_cpu + 1
            if self.score_cpu >= self.win_score then self.winner = "cpu" else self:serve(1) end
            return
        elseif b.x - self.ball_r > self.field_w then
            self.score_player = self.score_player + 1
            if self.score_player >= self.win_score then self.winner = "player" else self:serve(-1) end
            return
        end
        -- keep the previous x available for debugging/tests
        b.prev_x = prev_x
    end
end

function Pong:ball_hits_paddle(b, px, py)
    return b.x - self.ball_r <= px + self.pw and b.x + self.ball_r >= px and
           b.y + self.ball_r >= py and b.y - self.ball_r <= py + self.ph
end

function Pong:bounce(b, py, dir)
    local rel = clamp((b.y - (py + self.ph / 2)) / (self.ph / 2), -1, 1)
    local angle = rel * (math.pi / 3)
    local speed = math.min(self.max_ball_speed, math.sqrt(b.vx * b.vx + b.vy * b.vy) * 1.05)
    b.vx = math.cos(angle) * speed * dir
    b.vy = math.sin(angle) * speed
end

function Pong:status()
    return { score_player = self.score_player, score_cpu = self.score_cpu, winner = self.winner }
end

M.Pong = Pong

-------------------------------------------------------------------------------
-- SnakeChallenge
-------------------------------------------------------------------------------
local Snake = {}
Snake.__index = Snake

function Snake.new(opts)
    local self = setmetatable({}, Snake)
    self.w, self.h = 24, 18
    self.rng = new_rng(new_seed(opts, 2))
    self:restart()
    return self
end

function Snake:restart()
    local cx, cy = math.floor(self.w / 2), math.floor(self.h / 2)
    self.cells = { { x = cx, y = cy }, { x = cx - 1, y = cy }, { x = cx - 2, y = cy } }
    self.dir = { x = 1, y = 0 }
    self.pending = {}
    self.score = 0
    self.step_seconds = 0.12
    self.acc = 0
    self.gameover = false
    self.won = false
    self.cause = nil
    self._prev = {}
    self:spawn_food()
end

function Snake:on_body(x, y)
    for i, c in ipairs(self.cells) do
        if c.x == x and c.y == y then return i end
    end
    return nil
end

function Snake:spawn_food()
    local free = {}
    for y = 1, self.h do
        for x = 1, self.w do
            if not self:on_body(x, y) then free[#free + 1] = { x = x, y = y } end
        end
    end
    if #free == 0 then self.food = nil; return false end
    self.food = free[rng_int(self.rng, 1, #free)]
    return true
end

function Snake:queue_direction(dx, dy)
    local last = self.pending[#self.pending]
    local rx, ry = self.dir.x, self.dir.y
    if last then rx, ry = last[1], last[2] end
    if dx == rx and dy == ry then return false end
    if dx == -rx and dy == -ry then return false end
    if #self.pending >= 2 then return false end
    self.pending[#self.pending + 1] = { dx, dy }
    return true
end

function Snake:step()
    if self.gameover then return false end
    if #self.pending > 0 then
        local d = table.remove(self.pending, 1)
        local rx, ry = self.dir.x, self.dir.y
        if not (d[1] == -rx and d[2] == -ry) then self.dir = { x = d[1], y = d[2] } end
    end
    local head = self.cells[1]
    local nx, ny = head.x + self.dir.x, head.y + self.dir.y
    if nx < 1 or nx > self.w or ny < 1 or ny > self.h then
        self.gameover = true; self.cause = "wall"; return false
    end
    local grow = self.food and nx == self.food.x and ny == self.food.y
    local body_hit = self:on_body(nx, ny)
    local last_idx = #self.cells
    if body_hit and not (not grow and body_hit == last_idx) then
        self.gameover = true; self.cause = "self"; return false
    end
    table.insert(self.cells, 1, { x = nx, y = ny })
    if grow then
        self.score = self.score + 10
        if not self:spawn_food() then
            self.won = true
            self.gameover = true
            self.cause = "full"
        end
    else
        table.remove(self.cells)
    end
    return true
end

function Snake:update(dt, input)
    if pressed(self, input, "start") or (self.gameover and pressed(self, input, "action")) then
        self:restart()
    end
    if not self.gameover then
        if pressed(self, input, "up") then self:queue_direction(0, -1) end
        if pressed(self, input, "down") then self:queue_direction(0, 1) end
        if pressed(self, input, "left") then self:queue_direction(-1, 0) end
        if pressed(self, input, "right") then self:queue_direction(1, 0) end
        dt = math.max(0, math.min(tonumber(dt) or 0, 0.1))
        self.acc = self.acc + dt
        while self.acc >= self.step_seconds and not self.gameover do
            self.acc = self.acc - self.step_seconds
            self:step()
        end
    end
    remember_input(self, input)
end

function Snake:status()
    return { score = self.score, length = #self.cells, gameover = self.gameover, won = self.won, cause = self.cause }
end

M.Snake = Snake

-------------------------------------------------------------------------------
-- TetraminosChallenge
-------------------------------------------------------------------------------
local Tetraminos = {}
Tetraminos.__index = Tetraminos

local TETRA_SHAPES = {
    I = { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 } },
    O = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } },
    T = { { 1, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } },
    S = { { 1, 0 }, { 2, 0 }, { 0, 1 }, { 1, 1 } },
    Z = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 2, 1 } },
    J = { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } },
    L = { { 2, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } },
}
local TETRA_ORDER = { "I", "O", "T", "S", "Z", "J", "L" }

local function tetromino_cells(kind, rot)
    local base = TETRA_SHAPES[kind]
    local cells = {}
    for _, p in ipairs(base) do cells[#cells + 1] = { p[1], p[2] } end
    if kind ~= "O" then
        rot = ((rot % 4) + 4) % 4
        for _ = 1, rot do
            for _, c in ipairs(cells) do
                local x, y = c[1], c[2]
                c[1], c[2] = 3 - y, x
            end
        end
    end
    return cells
end

function Tetraminos.new(opts)
    local self = setmetatable({}, Tetraminos)
    self.w, self.h = 10, 20
    self.rng = new_rng(new_seed(opts, 3))
    self:restart()
    return self
end

function Tetraminos:restart()
    self.board = {}
    for y = 1, self.h do
        self.board[y] = {}
        for x = 1, self.w do self.board[y][x] = nil end
    end
    self.score = 0
    self.lines = 0
    self.gameover = false
    self.gravity_interval = 0.8
    self.gravity_acc = 0
    self.bag = {}
    self.piece = nil
    self.next_kind = nil
    self._prev = {}
    self._left_repeat = 0
    self._right_repeat = 0
    self:spawn_next()
end

function Tetraminos:refill_bag()
    for _, k in ipairs(TETRA_ORDER) do self.bag[#self.bag + 1] = k end
    for i = #self.bag, 2, -1 do
        local j = rng_int(self.rng, 1, i)
        self.bag[i], self.bag[j] = self.bag[j], self.bag[i]
    end
end

function Tetraminos:pop_bag()
    if #self.bag == 0 then self:refill_bag() end
    return table.remove(self.bag)
end

function Tetraminos:collides(kind, rot, px, py)
    for _, c in ipairs(tetromino_cells(kind, rot)) do
        local x, y = px + c[1], py + c[2]
        if x < 1 or x > self.w or y > self.h or y < 1 then return true end
        if self.board[y][x] then return true end
    end
    return false
end

function Tetraminos:spawn(kind)
    self.piece = { kind = kind, rot = 0, x = 3, y = 1 }
    if self:collides(kind, 0, self.piece.x, self.piece.y) then
        self.piece = nil
        self.gameover = true
        return false
    end
    return true
end

function Tetraminos:spawn_next()
    if not self.next_kind then
        self.next_kind = self:pop_bag()
    end
    local kind = self.next_kind
    self.next_kind = self:pop_bag()
    self.gravity_acc = 0
    return self:spawn(kind)
end

function Tetraminos:move(dx, dy)
    if not self.piece or self.gameover then return false end
    local p = self.piece
    if self:collides(p.kind, p.rot, p.x + dx, p.y + dy) then return false end
    p.x = p.x + dx
    p.y = p.y + dy
    return true
end

function Tetraminos:rotate(dir)
    if not self.piece or self.gameover then return false end
    local p = self.piece
    local nrot = p.rot + (dir or 1)
    for _, kx in ipairs({ 0, -1, 1, -2, 2 }) do
        if not self:collides(p.kind, nrot, p.x + kx, p.y) then
            p.rot = nrot
            p.x = p.x + kx
            return true
        end
    end
    return false
end

function Tetraminos:lock_piece()
    local p = self.piece
    if not p then return end
    for _, c in ipairs(tetromino_cells(p.kind, p.rot)) do
        local x, y = p.x + c[1], p.y + c[2]
        if y >= 1 and y <= self.h and x >= 1 and x <= self.w then self.board[y][x] = p.kind end
    end
    self.piece = nil
    local cleared = 0
    local y = self.h
    while y >= 1 do
        local full = true
        for x = 1, self.w do
            if not self.board[y][x] then full = false; break end
        end
        if full then
            cleared = cleared + 1
            table.remove(self.board, y)
            local row = {}
            for x = 1, self.w do row[x] = nil end
            table.insert(self.board, 1, row)
            -- stay on this y: the row above shifted down into it
        else
            y = y - 1
        end
    end
    if cleared > 0 then
        local points = { [0] = 0, [1] = 100, [2] = 300, [3] = 500, [4] = 800 }
        self.score = self.score + (points[cleared] or 800)
        self.lines = self.lines + cleared
        self.gravity_interval = math.max(0.1, 0.8 - math.floor(self.lines / 10) * 0.07)
    end
    self:spawn_next()
end

function Tetraminos:hard_drop()
    if not self.piece or self.gameover then return 0 end
    local dist = 0
    while self:move(0, 1) do dist = dist + 1 end
    self.score = self.score + dist * 2
    self:lock_piece()
    return dist
end

function Tetraminos:gravity_tick()
    if not self.piece or self.gameover then return end
    if not self:move(0, 1) then self:lock_piece() end
end

function Tetraminos:update(dt, input)
    if pressed(self, input, "start") then
        self:restart()
    elseif self.gameover then
        if pressed(self, input, "action") then self:restart() end
    else
        if pressed(self, input, "left") then
            self:move(-1, 0); self._left_repeat = 0.16
        elseif input and input.left then
            self._left_repeat = self._left_repeat - (tonumber(dt) or 0)
            if self._left_repeat <= 0 then self:move(-1, 0); self._left_repeat = 0.06 end
        else
            self._left_repeat = 0
        end
        if pressed(self, input, "right") then
            self:move(1, 0); self._right_repeat = 0.16
        elseif input and input.right then
            self._right_repeat = self._right_repeat - (tonumber(dt) or 0)
            if self._right_repeat <= 0 then self:move(1, 0); self._right_repeat = 0.06 end
        else
            self._right_repeat = 0
        end
        if pressed(self, input, "action") or pressed(self, input, "up") then self:rotate(1) end
        if pressed(self, input, "back") then self:rotate(-1) end
        if pressed(self, input, "secondary") then self:hard_drop() end
        if not self.gameover and self.piece then
            local interval = self.gravity_interval
            if input and input.down then
                interval = 0.05
                if pressed(self, input, "down") then self:move(0, 1) end
            end
            dt = math.max(0, math.min(tonumber(dt) or 0, 0.1))
            self.gravity_acc = self.gravity_acc + dt
            while self.gravity_acc >= interval and not self.gameover do
                self.gravity_acc = self.gravity_acc - interval
                self:gravity_tick()
            end
        end
    end
    remember_input(self, input)
end

function Tetraminos:status()
    return { score = self.score, lines = self.lines, gameover = self.gameover }
end

M.Tetraminos = Tetraminos
M.tetromino_cells = tetromino_cells

-------------------------------------------------------------------------------
-- ChessChallenge
-------------------------------------------------------------------------------
local Chess = {}
Chess.__index = Chess

local PIECE_VALUE = { P = 100, N = 320, B = 330, R = 500, Q = 900, K = 20000 }
local KNIGHT_DIRS = { { -2, -1 }, { -2, 1 }, { -1, -2 }, { -1, 2 }, { 1, -2 }, { 1, 2 }, { 2, -1 }, { 2, 1 } }
local KING_DIRS = { { -1, -1 }, { -1, 0 }, { -1, 1 }, { 0, -1 }, { 0, 1 }, { 1, -1 }, { 1, 0 }, { 1, 1 } }
local ROOK_DIRS = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
local BISHOP_DIRS = { { -1, -1 }, { -1, 1 }, { 1, -1 }, { 1, 1 } }
local QUEEN_DIRS = { { -1, -1 }, { -1, 0 }, { -1, 1 }, { 0, -1 }, { 0, 1 }, { 1, -1 }, { 1, 0 }, { 1, 1 } }
local PROMOS = { "Q", "R", "B", "N" }

local function color_of(p)
    if not p then return nil end
    if p:match("%u") then return "w" else return "b" end
end

local function piece_type(p)
    if not p then return nil end
    return p:upper()
end

local function in_board(r, c) return r >= 0 and r < 8 and c >= 0 and c < 8 end

local function file_char(c) return string.char(97 + c) end
local function rank_char(r) return tostring(8 - r) end

local function alg(r, c) return file_char(c) .. rank_char(r) end

local function parse_square(v)
    if type(v) == "table" then
        local r, c = tonumber(v.r or v[1]), tonumber(v.c or v[2])
        if not r or not c then return nil end
        if r >= 1 and r <= 8 and c >= 1 and c <= 8 and v.r == nil then
            -- 1-based table input {r,c}
            return r - 1, c - 1
        end
        if r >= 0 and r <= 7 and c >= 0 and c <= 7 then return r, c end
        return nil
    end
    if type(v) == "string" then
        local f, r = v:match("^([a-h])([1-8])$")
        if not f then return nil end
        return 8 - tonumber(r), f:byte() - 97
    end
    return nil
end

function Chess.new(opts)
    local self = setmetatable({}, Chess)
    self.ai = true
    if type(opts) == "table" and opts.ai ~= nil then self.ai = opts.ai and true or false end
    self:restart()
    return self
end

function Chess:restart()
    self.b = {}
    local back = { "r", "n", "b", "q", "k", "b", "n", "r" }
    self.b[1] = {}
    self.b[2] = {}
    self.b[3] = {}
    self.b[4] = {}
    self.b[5] = {}
    self.b[6] = {}
    self.b[7] = {}
    self.b[8] = {}
    for c = 1, 8 do
        self.b[1][c] = back[c]
        self.b[2][c] = "p"
        self.b[7][c] = "P"
    end
    local white_back = { "R", "N", "B", "Q", "K", "B", "N", "R" }
    for c = 1, 8 do self.b[8][c] = white_back[c] end
    self.turn = "w"
    self.castling = { wk = true, wq = true, bk = true, bq = true }
    self.ep = nil
    self.halfmove = 0
    self.fullmove = 1
    self.history = {}
    self.state = "playing"
    self.winner = nil
    self.check = false
    self._prev = {}
    self.cursor = { r = 6, c = 4 }
    self.selected = nil
    self.promo_pending = nil
    self.ai_pending = false
end

function Chess:piece(r, c)
    if not in_board(r, c) then return nil end
    return self.b[r + 1][c + 1]
end

function Chess:set_piece(r, c, p)
    if in_board(r, c) then self.b[r + 1][c + 1] = p end
end

function Chess:find_king(color)
    local target = color == "w" and "K" or "k"
    for r = 0, 7 do
        for c = 0, 7 do
            if self.b[r + 1][c + 1] == target then return r, c end
        end
    end
    return nil
end

function Chess:is_attacked(r, c, by_color)
    -- Pawn attacks: a white pawn attacks upward (from r+1 to r), black downward (from r-1 to r)
    local pr = by_color == "w" and r + 1 or r - 1
    local pawn = by_color == "w" and "P" or "p"
    if in_board(pr, c - 1) and self.b[pr + 1][c] == pawn then return true end
    if in_board(pr, c + 1) and self.b[pr + 1][c + 2] == pawn then return true end
    local knight = by_color == "w" and "N" or "n"
    for _, d in ipairs(KNIGHT_DIRS) do
        local rr, cc = r + d[1], c + d[2]
        if in_board(rr, cc) and self.b[rr + 1][cc + 1] == knight then return true end
    end
    local king = by_color == "w" and "K" or "k"
    for _, d in ipairs(KING_DIRS) do
        local rr, cc = r + d[1], c + d[2]
        if in_board(rr, cc) and self.b[rr + 1][cc + 1] == king then return true end
    end
    local rook = by_color == "w" and "R" or "r"
    local bishop = by_color == "w" and "B" or "b"
    local queen = by_color == "w" and "Q" or "q"
    for _, d in ipairs(ROOK_DIRS) do
        local rr, cc = r + d[1], c + d[2]
        while in_board(rr, cc) do
            local p = self.b[rr + 1][cc + 1]
            if p then
                if p == rook or p == queen then return true end
                break
            end
            rr, cc = rr + d[1], cc + d[2]
        end
    end
    for _, d in ipairs(BISHOP_DIRS) do
        local rr, cc = r + d[1], c + d[2]
        while in_board(rr, cc) do
            local p = self.b[rr + 1][cc + 1]
            if p then
                if p == bishop or p == queen then return true end
                break
            end
            rr, cc = rr + d[1], cc + d[2]
        end
    end
    return false
end

function Chess:in_check(color)
    local kr, kc = self:find_king(color)
    if not kr then return false end
    return self:is_attacked(kr, kc, color == "w" and "b" or "w")
end

function Chess:add_pseudo_moves(out, color)
    local enemy = color == "w" and "b" or "w"
    for r = 0, 7 do
        for c = 0, 7 do
            local p = self.b[r + 1][c + 1]
            if p and color_of(p) == color then
                local t = piece_type(p)
                local function add(tor, toc, extra)
                    if not in_board(tor, toc) then return end
                    local cap = self.b[tor + 1][toc + 1]
                    if cap and color_of(cap) == color then return end
                    local mv = { from = { r = r, c = c }, to = { r = tor, c = toc }, piece = t, capture = cap }
                    if extra then for k, v in pairs(extra) do mv[k] = v end end
                    out[#out + 1] = mv
                end
                if t == "P" then
                    local dir = color == "w" and -1 or 1
                    local start_rank = color == "w" and 6 or 1
                    local promo_rank = color == "w" and 0 or 7
                    local fr, fc = r + dir, c
                    if in_board(fr, fc) and not self.b[fr + 1][fc + 1] then
                        if fr == promo_rank then
                            for _, pr in ipairs(PROMOS) do add(fr, fc, { promo = pr }) end
                        else
                            add(fr, fc)
                            local dr = r + 2 * dir
                            if r == start_rank and not self.b[dr + 1][fc + 1] then
                                add(dr, fc, { double = true })
                            end
                        end
                    end
                    for _, dc in ipairs({ -1, 1 }) do
                        local cr, cc = r + dir, c + dc
                        if in_board(cr, cc) then
                            local cap = self.b[cr + 1][cc + 1]
                            if cap and color_of(cap) == enemy then
                                if cr == promo_rank then
                                    for _, pr in ipairs(PROMOS) do
                                        add(cr, cc, { promo = pr })
                                    end
                                else
                                    add(cr, cc)
                                end
                            elseif self.ep and self.ep.r == cr and self.ep.c == cc then
                                add(cr, cc, { ep = true })
                            end
                        end
                    end
                elseif t == "N" then
                    for _, d in ipairs(KNIGHT_DIRS) do add(r + d[1], c + d[2]) end
                elseif t == "K" then
                    for _, d in ipairs(KING_DIRS) do add(r + d[1], c + d[2]) end
                    local home = color == "w" and 7 or 0
                    if r == home and c == 4 then
                        local k_side = color == "w" and "wk" or "bk"
                        local q_side = color == "w" and "wq" or "bq"
                        local rook = color == "w" and "R" or "r"
                        local opp = color == "w" and "b" or "w"
                        if self.castling[k_side] and self:piece(home, 7) == rook and not self:piece(home, 5) and
                           not self:piece(home, 6) and not self:is_attacked(home, 4, opp) and
                           not self:is_attacked(home, 5, opp) and not self:is_attacked(home, 6, opp) then
                            add(home, 6, { castle = "k" })
                        end
                        if self.castling[q_side] and self:piece(home, 0) == rook and not self:piece(home, 1) and
                           not self:piece(home, 2) and not self:piece(home, 3) and
                           not self:is_attacked(home, 4, opp) and not self:is_attacked(home, 3, opp) and
                           not self:is_attacked(home, 2, opp) then
                            add(home, 2, { castle = "q" })
                        end
                    end
                elseif t == "B" or t == "R" or t == "Q" then
                    local dirs = t == "B" and BISHOP_DIRS or (t == "R" and ROOK_DIRS or QUEEN_DIRS)
                    for _, d in ipairs(dirs) do
                        local rr, cc = r + d[1], c + d[2]
                        while in_board(rr, cc) do
                            local cap = self.b[rr + 1][cc + 1]
                            if cap then
                                if color_of(cap) == enemy then add(rr, cc) end
                                break
                            end
                            add(rr, cc)
                            rr, cc = rr + d[1], cc + d[2]
                        end
                    end
                end
            end
        end
    end
end

function Chess:_make(move)
    local fr, fc, tr, tc = move.from.r, move.from.c, move.to.r, move.to.c
    local undo = {
        piece = self.b[fr + 1][fc + 1],
        captured = self.b[tr + 1][tc + 1],
        ep = self.ep,
        castling = { wk = self.castling.wk, wq = self.castling.wq, bk = self.castling.bk, bq = self.castling.bq },
        halfmove = self.halfmove,
    }
    local p = undo.piece
    local color = color_of(p)
    if move.ep then
        local cr = color == "w" and tr + 1 or tr - 1
        undo.ep_piece = self.b[cr + 1][tc + 1]
        self.b[cr + 1][tc + 1] = nil
    end
    self.b[fr + 1][fc + 1] = nil
    if p == "K" then self.castling.wk = false; self.castling.wq = false end
    if p == "k" then self.castling.bk = false; self.castling.bq = false end
    if p == "R" and fr == 7 and fc == 0 then self.castling.wq = false end
    if p == "R" and fr == 7 and fc == 7 then self.castling.wk = false end
    if p == "r" and fr == 0 and fc == 0 then self.castling.bq = false end
    if p == "r" and fr == 0 and fc == 7 then self.castling.bk = false end
    if move.capture == "R" and tr == 7 and tc == 0 then self.castling.wq = false end
    if move.capture == "R" and tr == 7 and tc == 7 then self.castling.wk = false end
    if move.capture == "r" and tr == 0 and tc == 0 then self.castling.bq = false end
    if move.capture == "r" and tr == 0 and tc == 7 then self.castling.bk = false end
    local placed = p
    if piece_type(p) == "P" and move.promo then
        placed = color == "w" and move.promo:upper() or move.promo:lower()
    end
    self.b[tr + 1][tc + 1] = placed
    if move.castle then
        if move.castle == "k" then
            local rook = self.b[fr + 1][8]
            self.b[fr + 1][8] = nil
            self.b[fr + 1][6] = rook
        else
            local rook = self.b[fr + 1][1]
            self.b[fr + 1][1] = nil
            self.b[fr + 1][4] = rook
        end
    end
    if move.double then
        if color == "w" then self.ep = { r = fr - 1, c = fc } else self.ep = { r = fr + 1, c = fc } end
    else
        self.ep = nil
    end
    if piece_type(p) == "P" or move.capture then self.halfmove = 0 else self.halfmove = self.halfmove + 1 end
    return undo
end

function Chess:_unmake(move, undo)
    local fr, fc, tr, tc = move.from.r, move.from.c, move.to.r, move.to.c
    self.b[fr + 1][fc + 1] = undo.piece
    self.b[tr + 1][tc + 1] = undo.captured
    if move.ep then
        local color = color_of(undo.piece)
        local cr = color == "w" and tr + 1 or tr - 1
        self.b[cr + 1][tc + 1] = undo.ep_piece
    end
    if move.castle then
        if move.castle == "k" then
            local rook = self.b[fr + 1][6]
            self.b[fr + 1][6] = nil
            self.b[fr + 1][8] = rook
        else
            local rook = self.b[fr + 1][4]
            self.b[fr + 1][4] = nil
            self.b[fr + 1][1] = rook
        end
    end
    self.ep = undo.ep
    self.castling = undo.castling
    self.halfmove = undo.halfmove
end

function Chess:_is_legal(move, color)
    local undo = self:_make(move)
    local ok = not self:in_check(color)
    self:_unmake(move, undo)
    return ok
end

function Chess:legal_moves(color)
    color = color or self.turn
    local pseudo = {}
    self:add_pseudo_moves(pseudo, color)
    local out = {}
    for _, m in ipairs(pseudo) do
        if self:_is_legal(m, color) then out[#out + 1] = m end
    end
    return out
end

function Chess:legal_moves_from_square(r, c)
    local out = {}
    for _, m in ipairs(self:legal_moves(self.turn)) do
        if m.from.r == r and m.from.c == c then out[#out + 1] = m end
    end
    return out
end

function Chess:move(from, to, promo)
    if self.state ~= "playing" then return false, "game over" end
    local fr, fc = parse_square(from)
    local tr, tc = parse_square(to)
    if not fr or not tr then return false, "bad square" end
    local piece = self.b[fr + 1][fc + 1]
    if not piece or color_of(piece) ~= self.turn then return false, "no piece of the side to move" end
    local candidates = {}
    for _, m in ipairs(self:legal_moves_from_square(fr, fc)) do
        if m.to.r == tr and m.to.c == tc then
            if not m.promo or not promo or m.promo == promo:upper() then candidates[#candidates + 1] = m end
        end
    end
    if #candidates == 0 then return false, "illegal move" end
    local chosen = candidates[1]
    if #candidates > 1 and promo then
        for _, m in ipairs(candidates) do if m.promo == promo:upper() then chosen = m end end
    end
    local move_color = self.turn
    local undo = self:_make(chosen)
    self.history[#self.history + 1] = { move = chosen, undo = undo, color = move_color }
    if move_color == "b" then self.fullmove = self.fullmove + 1 end
    self.turn = move_color == "w" and "b" or "w"
    self:update_status()
    return true, chosen
end

function Chess:update_status()
    local moves = self:legal_moves(self.turn)
    self.check = self:in_check(self.turn)
    if #moves == 0 then
        if self.check then
            self.state = "checkmate"
            self.winner = self.turn == "w" and "b" or "w"
        else
            self.state = "stalemate"
            self.winner = nil
        end
    elseif self.halfmove >= 100 then
        self.state = "draw"
        self.winner = nil
    else
        self.state = "playing"
        self.winner = nil
    end
end

function Chess:needs_promotion(from, to)
    local fr, fc = parse_square(from)
    local tr, tc = parse_square(to)
    if not fr or not tr then return false end
    for _, m in ipairs(self:legal_moves_from_square(fr, fc)) do
        if m.to.r == tr and m.to.c == tc and m.promo then return true end
    end
    return false
end

function Chess:can_promote(from, to, promo)
    local fr, fc = parse_square(from)
    local tr, tc = parse_square(to)
    if not fr or not tr then return false end
    for _, m in ipairs(self:legal_moves_from_square(fr, fc)) do
        if m.to.r == tr and m.to.c == tc and m.promo == promo:upper() then return true end
    end
    return false
end

function Chess:evaluate()
    local score = 0
    for r = 0, 7 do
        for c = 0, 7 do
            local p = self.b[r + 1][c + 1]
            if p then
                local t = piece_type(p)
                local v = PIECE_VALUE[t] or 0
                -- centralization bonus
                local center = (3.5 - math.abs(c - 3.5)) + (3.5 - math.abs(r - 3.5))
                v = v + center * 2
                if color_of(p) == "w" then score = score + v else score = score - v end
            end
        end
    end
    -- Lightweight mobility term: difference in pseudo-legal move counts (cheap, no search recursion).
    local wm, bm = {}, {}
    self:add_pseudo_moves(wm, "w")
    self:add_pseudo_moves(bm, "b")
    score = score + (#wm - #bm) * 2
    return score
end

function Chess:search(depth)
    if self.state ~= "playing" then
        if self.state == "checkmate" then
            return self.winner == "w" and (100000 + depth) or -(100000 + depth)
        end
        return 0
    end
    if depth == 0 then return self:evaluate() end
    local moves = self:legal_moves(self.turn)
    local maximizing = self.turn == "w"
    local best = maximizing and -1e9 or 1e9
    for _, m in ipairs(moves) do
        local undo = self:_make(m)
        local color = self.turn
        self.turn = color == "w" and "b" or "w"
        self:update_status()
        local val = self:search(depth - 1)
        self.turn = color
        self:_unmake(m, undo)
        self.state = "playing"
        self.winner = nil
        self.check = self:in_check(self.turn)
        if maximizing then if val > best then best = val end
        elseif val < best then best = val end
    end
    return best
end

function Chess:ai_move()
    if self.state ~= "playing" then return false, "game over" end
    local moves = self:legal_moves(self.turn)
    if #moves == 0 then return false, "no legal moves" end
    local color = self.turn
    local best_move, best_val = nil, nil
    local maximizing = color == "w"
    for _, m in ipairs(moves) do
        local undo = self:_make(m)
        self.turn = color == "w" and "b" or "w"
        self:update_status()
        -- Two plies total: this candidate move plus the opponent's best reply, then static evaluation.
        local val = self:search(1)
        self.turn = color
        self:_unmake(m, undo)
        self.state = "playing"
        self.winner = nil
        self.check = self:in_check(self.turn)
        if not best_move or (maximizing and val > best_val) or ((not maximizing) and val < best_val) then
            best_move, best_val = m, val
        end
    end
    local promo = best_move.promo
    local from = { r = best_move.from.r, c = best_move.from.c }
    local to = { r = best_move.to.r, c = best_move.to.c }
    -- apply directly; self.turn is unchanged after the search loop
    local undo = self:_make(best_move)
    self.history[#self.history + 1] = { move = best_move, undo = undo, color = color }
    if color == "b" then self.fullmove = self.fullmove + 1 end
    self.turn = color == "w" and "b" or "w"
    self:update_status()
    return true, { from = from, to = to, promo = promo, move = best_move }
end

local function promo_index(c)
    for i, p in ipairs(PROMOS) do if p == (c and c:upper()) then return i end end
    return 1
end

function Chess:update(dt, input)
    if pressed(self, input, "start") then
        self:restart()
        remember_input(self, input)
        return
    end
    if self.state == "playing" and not self.ai_pending and not (self.ai and self.turn == "b") then
        local cur = self.cursor
        if self.promo_pending then
            if pressed(self, input, "left") then
                self.promo_pending.idx = ((self.promo_pending.idx - 2) % 4) + 1
            elseif pressed(self, input, "right") then
                self.promo_pending.idx = (self.promo_pending.idx % 4) + 1
            elseif pressed(self, input, "action") then
                local pp = self.promo_pending
                self.promo_pending = nil
                local ok = self:move(pp.from, pp.to, PROMOS[pp.idx])
                if ok and self.ai and self.turn == "b" then self.ai_pending = true end
            elseif pressed(self, input, "secondary") then
                self.promo_pending = nil
            end
        else
            if pressed(self, input, "up") then cur.r = math.max(0, cur.r - 1) end
            if pressed(self, input, "down") then cur.r = math.min(7, cur.r + 1) end
            if pressed(self, input, "left") then cur.c = math.max(0, cur.c - 1) end
            if pressed(self, input, "right") then cur.c = math.min(7, cur.c + 1) end
            if pressed(self, input, "secondary") then
                self.selected = nil
            elseif pressed(self, input, "action") then
                if self.selected then
                    local s = self.selected
                    if s.r == cur.r and s.c == cur.c then
                        self.selected = nil
                    elseif self:can_promote({ r = s.r, c = s.c }, { r = cur.r, c = cur.c }, "Q") then
                        self.promo_pending = { from = { r = s.r, c = s.c }, to = { r = cur.r, c = cur.c }, idx = 1 }
                    else
                        local ok = self:move({ r = s.r, c = s.c }, { r = cur.r, c = cur.c })
                        self.selected = nil
                        if ok and self.ai and self.turn == "b" then self.ai_pending = true end
                    end
                else
                    local p = self:piece(cur.r, cur.c)
                    if p and color_of(p) == self.turn and #self:legal_moves_from_square(cur.r, cur.c) > 0 then
                        self.selected = { r = cur.r, c = cur.c }
                    end
                end
            end
        end
    elseif self.ai_pending or (self.ai and self.turn == "b" and self.state == "playing") then
        if pressed(self, input, "start") then self:restart() end
        self.ai_pending = false
        if self.state == "playing" and self.ai and self.turn == "b" then self:ai_move() end
    end
    remember_input(self, input)
end

function Chess:status()
    return {
        turn = self.turn, state = self.state, winner = self.winner, check = self.check,
        in_check_w = self:in_check("w"), in_check_b = self:in_check("b"),
    }
end

M.Chess = Chess
M.CHESS_PROMOS = PROMOS

-------------------------------------------------------------------------------
-- MinesweeperChallenge
-------------------------------------------------------------------------------
local Minesweeper = {}
Minesweeper.__index = Minesweeper

function Minesweeper.new(opts)
    local self = setmetatable({}, Minesweeper)
    self.w = 9
    self.h = 9
    self.mines = 10
    if type(opts) == "table" then
        self.w = clamp(math.floor(tonumber(opts.w) or self.w), 2, 32)
        self.h = clamp(math.floor(tonumber(opts.h) or self.h), 2, 32)
        self.mines = clamp(math.floor(tonumber(opts.mines) or self.mines), 1, self.w * self.h - 1)
    end
    self.rng = new_rng(new_seed(opts, 4))
    self:restart()
    return self
end

function Minesweeper:restart()
    self.cells = {}
    for r = 1, self.h do
        self.cells[r] = {}
        for c = 1, self.w do
            self.cells[r][c] = { mine = false, revealed = false, flag = false, adj = 0 }
        end
    end
    self.placed = false
    self.first_click = true
    self.gameover = false
    self.won = false
    self.lost = false
    self.cause = nil
    self.flags = 0
    self.revealed_count = 0
    self.cursor = { r = 1, c = 1 }
    self._prev = {}
end

function Minesweeper:cell(r, c)
    if r < 1 or r > self.h or c < 1 or c > self.w then return nil end
    return self.cells[r][c]
end

function Minesweeper:neighbors(r, c)
    local out = {}
    for dr = -1, 1 do
        for dc = -1, 1 do
            if not (dr == 0 and dc == 0) then
                local rr, cc = r + dr, c + dc
                if rr >= 1 and rr <= self.h and cc >= 1 and cc <= self.w then
                    out[#out + 1] = { r = rr, c = cc }
                end
            end
        end
    end
    return out
end

function Minesweeper:place_mines(safe_r, safe_c)
    local candidates = {}
    for r = 1, self.h do
        for c = 1, self.w do
            if not (r == safe_r and c == safe_c) then candidates[#candidates + 1] = { r = r, c = c } end
        end
    end
    for i = #candidates, 2, -1 do
        local j = rng_int(self.rng, 1, i)
        candidates[i], candidates[j] = candidates[j], candidates[i]
    end
    for i = 1, self.mines do
        local p = candidates[i]
        self.cells[p.r][p.c].mine = true
    end
    for r = 1, self.h do
        for c = 1, self.w do
            local n = 0
            for _, p in ipairs(self:neighbors(r, c)) do
                if self.cells[p.r][p.c].mine then n = n + 1 end
            end
            self.cells[r][c].adj = n
        end
    end
    self.placed = true
    self.first_click = false
end

function Minesweeper:reveal(r, c)
    if self.gameover or self.won then return false end
    local cell = self:cell(r, c)
    if not cell or cell.revealed or cell.flag then return false end
    if not self.placed then self:place_mines(r, c) end
    if cell.mine then
        cell.revealed = true
        for rr = 1, self.h do
            for cc = 1, self.w do
                if self.cells[rr][cc].mine then self.cells[rr][cc].revealed = true end
            end
        end
        self.gameover = true
        self.lost = true
        self.cause = "mine"
        return true
    end
    local stack = { { r = r, c = c } }
    while #stack > 0 do
        local p = table.remove(stack)
        local cur = self.cells[p.r][p.c]
        if not cur.revealed and not cur.flag and not cur.mine then
            cur.revealed = true
            self.revealed_count = self.revealed_count + 1
            if cur.adj == 0 then
                for _, n in ipairs(self:neighbors(p.r, p.c)) do
                    local nc = self.cells[n.r][n.c]
                    if not nc.revealed and not nc.flag and not nc.mine then
                        stack[#stack + 1] = { r = n.r, c = n.c }
                    end
                end
            end
        end
    end
    if self.revealed_count >= self.w * self.h - self.mines then
        self.won = true
        self.gameover = true
        self.flags = self.mines
        for rr = 1, self.h do
            for cc = 1, self.w do
                local cur = self.cells[rr][cc]
                if cur.mine then cur.flag = true end
            end
        end
    end
    return true
end

function Minesweeper:toggle_flag(r, c)
    if self.gameover or self.won then return false end
    local cell = self:cell(r, c)
    if not cell or cell.revealed then return false end
    cell.flag = not cell.flag
    if cell.flag then self.flags = self.flags + 1 else self.flags = self.flags - 1 end
    return true
end

function Minesweeper:update(dt, input)
    if pressed(self, input, "start") then
        self:restart()
    elseif self.gameover then
        if pressed(self, input, "action") then self:restart() end
    else
        if pressed(self, input, "up") then self.cursor.r = math.max(1, self.cursor.r - 1) end
        if pressed(self, input, "down") then self.cursor.r = math.min(self.h, self.cursor.r + 1) end
        if pressed(self, input, "left") then self.cursor.c = math.max(1, self.cursor.c - 1) end
        if pressed(self, input, "right") then self.cursor.c = math.min(self.w, self.cursor.c + 1) end
        if pressed(self, input, "action") then self:reveal(self.cursor.r, self.cursor.c) end
        if pressed(self, input, "secondary") then self:toggle_flag(self.cursor.r, self.cursor.c) end
    end
    remember_input(self, input)
end

function Minesweeper:status()
    return {
        flags = self.flags, remaining = self.mines - self.flags, revealed = self.revealed_count,
        gameover = self.gameover, won = self.won, lost = self.lost, cause = self.cause,
    }
end

M.Minesweeper = Minesweeper

return M
