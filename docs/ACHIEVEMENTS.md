# Achievements

116: the 49 of the Xbox 360 game with their names, texts and points, then 33 from the players' set for the PS2 game on RetroAchievements. That set has 47; the 14 left out are the same thing as one of the 49 (11 finished levels, all
monkeys, all coins, Sun-Tzu). The PlayStation 3 version has none: there is no trophy data on its disc, and the lists of "PS3 trophies" around are the Xbox list. Then 34 of this version's own; the last four are about the first game's minigames and are only listed when the player's copy of that game is set up.

In the game: a notice at the top of the picture, and a window of its own with the list, dates and progress. **Tab** on the keyboard or **Select** (Back / View) on a controller opens and closes it. In it: Up / Down or a stick and
the D-pad scroll, Left / Right or LB / RB choose all, unlocked or still to get, N or Y switches the notices, Esc or B closes. The game gets no input meanwhile, but it goes on: pause first if that matters. `MAD2_ACH_KEY` names another
key, `MAD2_ACH_PAD=0` leaves Select alone.

## Files

| | |
|---|---|
| `source/runtime/native_achlist.h` | the list, one line each |
| `source/runtime/native_achievements.h` | everything else: unlocking, the file, the notice, the window, the Lua table |
| `source/patches/ScriptInfoLib.achievement.edit` | the hook in the engine's setter |
| `saves/achievements.txt` | what is unlocked: id, time, how far, and what is only counted there. One file for all saved games. `MAD2_ACH_FILE` names another one |

`MAD2_ACH=0` switches all of it off, `MAD2_ACH_LOG=1` says in the log what is found in each level, `MAD2_ACH_GIVE=id,id` unlocks for a test.

## How the game awards them

The scripts of the PC game still set `System.Game Achievement` to a number from 1 to 49 (except 44, Arcade Emperor, which no script gives), and nobody read it. The setter now reports the number.

Many of these places stand behind `IF System.Hardware Platform == 0`, the Xbox 360 (1 PS3, 2 PC, 3 Wii, 4 PS2), and so do the notes of the best difficulty in soccer, Hot Durian and diving. Other checks of the same kind choose
buttons and screen sizes, so the platform cannot simply be changed. When a level is there, its scripts are searched, and a check is opened only when the steps it guards contain an award or a `BestDifficulty_*`: `== 0` becomes
`>= 0`, `!= 0` becomes `< 0` in the memory of the running game. The golf ball's checks are opened all three, one of them notes that the ball touched the ground.

## Tests

The rest is looked up while a level is played (`ach_t_*`):

- variables of the saved game (monkeys, coins per level, best results, finished levels). These also find what an old saved game has reached
- variables of a script in the level, found by the script's name: soccer, Juicy Juicy, the race, diving, golf, the clinic, Monkey Match, peppers, bananas, butterflies, Musical Chairs, Hot Durian

Dambusters is the one level an old saved game does not remember having finished: play its end again. Cheats do not keep anything from being unlocked.

## This version's own

What exactly counts:

| | |
|---|---|
| Out of Africa | from when Welcome to Africa has loaded until The Watering Hole is opened, by the last scene or by the way out in a replay. Scenes count, the pause menu does not. From the start of the level, not from a checkpoint; once the level is finished it always starts at its beginning |
| Small but Swift | the same for Mort's Adventure, until the level is won |
| Through the Looking Glass | nine parts, in any order: each level from its start to its end with Mirror Mode on in every moment of play. Prepare to Launch and the plane behind it are one part, Penguin Caper and Penguin Getaway two. Rites of Passage, Water Caves and Wooing Gloria have to be finished, leaving early does not count. A saved game in which Rites of Passage or Wooing Gloria is finished opens them in another way: these two need a newer one, or Checkpoint Select in Wooing Gloria |
| Goal Oriented | all 94 goals of the game in one saved game |
| Four of a Kind | all 101 monkeys and all 1600 coins in each of the four saved games. Each is noted when it is loaded and played; one that is started anew has to be done again |
| Good With Monkeys | is 101 now, with Pietro (Volcano Rave, Samba de Amigos). Who had it already keeps it |
| Monkey Mosh Pit | 3 monkeys caught in songs on hard, over all. A monkey that is caught does not come back in that saved game, a new one has them again |
| Samba King | one player, every note, normal or hard |
| Mango Harvest, Fruit Stand, Doctor of the Century | counted over all saved games. The mangoes that the dodgeball game hands back do not count |
| Butterfly Catcher | 30 real butterfly-net catches in Island Fever, counted over all saved games from the butterfly capture master's own counter (spawns/resets and non-net touches do not count) |
| Durian Devourer | 100 durians caught by Gloria in Juicy Juicy, counted over all saved games from increases of Gloria's veg total; rival hippos and knocked-off losses do not count |
| Diving Veteran | 30 scored dives, counted over all saved games when a diving controller marks a dive complete; starting, retrying or aborting a dive does not count. Any board, difficulty or player count |
| Musical Chairs Marathon | 30 completed Musical Chairs rounds (not games), over all saved games; every finished round counts, won or lost, once per round result |
| Hot Durian Marathon | 30 completed Hot Durian rounds (not matches), over all saved games; each explosion/elimination round counts once, won or lost. The first game's Shuffleboard reuse does not count |
| Mini-Golf (2005) Champion | complete all nine holes of the first game's Mini-Golf (2005) course (mode 1), any difficulty or player count; quitting or restarting before the last hole's result does not count |
| Best of Both | complete the full 2+1 Mini-Golf round: this game's own course and then the first game's nine holes in the same round (mode 5 reaches its last hole's result); either half alone or quitting early does not count |
| Cheat Sheet, Nothing to Declare | only the shared buyable list (`tools/content/shop_catalog.py`): every buyable cheat and shop good. Codes, purchases and unlock-all count equally; code-only cheats such as Free Camera are excluded from both requirement and progress. Cheats that Chaos Mode lends do not count, here and for He Cheated (which still notices any cheat switched on) |
| Hard Currency, Not So Fast, Cub Catcher, Stubborn Durian, Hot Pursuit, Carrot Thief, Mango Tango | collect a coin, monkey, cub, durian, pepper, carrot or mango while the matching repulser (Coin, merged Monkey family or merged Fruit family) is switched on and not lent. A repulser merely switched on does not unlock them; the collection events are the game's real pickups/catches |
| Monkey Stylist | every one of the 101 monkeys has something in its room or something on |
| Technoblade Never Dies | beat the Technoblade AI on Jungle Chess: a human win (either side) against who_controls = 14; AI-vs-AI/self-play, draws, losses, test grants and other difficulties do not unlock it. Its defeat also counts toward BestDifficulty_AnimalChess / Arcade Emperor (who_controls >= 12) |
| Monkey Match Marathon | 10 completed Monkey Match rounds (not games), counted over all saved games; every finished single-player win/tie/loss and multiplayer win/tie counts once, while starting a round or leaving before the cards are exhausted does not |
| I Like to Move It | a song counts when it is finished, on medium or hard |
| Smooth Slider | one player against the computer on hard, once on each of the three boards |

With the Randomizer a level leads somewhere else, so Out of Africa and the mirrored Penguin Caper need an ordinary game.

`MAD2_ACH_VARS="Script.ai:variable=value@step;list:Name/first/every=value@step"` sets values for a test.

The first game's levels run inside this game's and are left alone; only their own achievements (I Like to Move It, Smooth Slider, Mini-Golf (2005) Champion, Best of Both) watch them.

## Adding one

A line in `native_achlist.h`: a new id that never changes, name, text, points, 0, and a test. For a number in the saved game that is enough:

    A("frequent_flyer", "Frequent Flyer", "Jump 5000 times.", 5, 0, ach_t_least, "SavedStats_Jumps=5000")

(its name also goes into `ach_gn`). What no saved game knows is counted in the file: test `ach_t_count` or `ach_t_bits`, and `ach_add` or `ach_mark` where it happens (`ach_watch` looks in every step). Anything else gets an `ach_t_` function. Mods can add their own without touching this: `achievements` in [MODS.md](MODS.md).
