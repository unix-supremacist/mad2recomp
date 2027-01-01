-- Challenge achievements (item 10.9): one achievement per challenge, unlocked on the first
-- inactive-to-active activation of its common Chaos Mode effect. Loading this mod, defining the
-- achievements, settings changes, Clear and expiry never unlock; activating a challenge that
-- cannot start (for example a missing core or ROM) does not emit effects.activated either.
-- The ids are the stable names under the dedicated challenges.* namespace.
local mod = { id = "challenges", name = "Challenge Achievements", version = "1.0" }

local LIST = {
    { id = "challenges.nes", name = "Emulator: Super Mario Bros.",
      text = "Activate the Super Mario Bros. challenge once.", points = 5 },
    { id = "challenges.nes_lost_levels", name = "Emulator: Lost Levels",
      text = "Activate the Super Mario Bros: The Lost Levels challenge once.", points = 5 },
    { id = "challenges.n64_sm64", name = "Emulator: Super Mario 64",
      text = "Activate the Super Mario 64 challenge once.", points = 5 },
    { id = "challenges.pong", name = "Pong Challenge",
      text = "Activate the Pong challenge once.", points = 5 },
    { id = "challenges.snake", name = "Snake Challenge",
      text = "Activate the Snake challenge once.", points = 5 },
    { id = "challenges.tetraminos", name = "Tetraminos Challenge",
      text = "Activate the Tetraminos challenge once.", points = 5 },
    { id = "challenges.chess", name = "Chess Challenge",
      text = "Activate the Chess challenge once.", points = 5 },
    { id = "challenges.minesweeper", name = "Minesweeper Challenge",
      text = "Activate the Minesweeper challenge once.", points = 5 },
}

local BY_EFFECT = {
    NesChallenge = "challenges.nes",
    NesLostLevelsChallenge = "challenges.nes_lost_levels",
    N64Sm64Challenge = "challenges.n64_sm64",
    PongChallenge = "challenges.pong",
    SnakeChallenge = "challenges.snake",
    TetraminosChallenge = "challenges.tetraminos",
    ChessChallenge = "challenges.chess",
    MinesweeperChallenge = "challenges.minesweeper",
}

for _, a in ipairs(LIST) do
    achievements.define { id = a.id, name = a.name, text = a.text, points = a.points }
end

function mod.init()
    modloader.on("effects.activated", function(effect)
        local id = BY_EFFECT[effect]
        if not id then return end
        local ok, fresh = pcall(achievements.unlock, id)
        if not ok then
            modloader.log("challenges: unlock " .. id .. " failed: " .. tostring(fresh))
        elseif fresh then
            modloader.log("challenges: unlocked " .. id)
        end
    end)
end

return mod
