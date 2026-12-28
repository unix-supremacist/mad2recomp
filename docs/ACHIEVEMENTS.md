# Achievements

82: the 49 of the Xbox 360 game with their names, texts and points, then 33 from the players' set for the PS2 game on RetroAchievements. That set has 47; the 14 left out are the same thing as one of the 49 (11 finished levels, all
monkeys, all coins, Sun-Tzu). The PlayStation 3 version has none: there is no trophy data on its disc, and the lists of "PS3 trophies" around are the Xbox list.

In the game: a notice at the top of the picture; the list with date or progress is in the recomp menu (` key), page Achievements.

## Files

| | |
|---|---|
| `source/runtime/native_achlist.h` | the list, one line each |
| `source/runtime/native_achievements.h` | everything else: unlocking, the file, the notice, the page, the Lua table |
| `source/patches/ScriptInfoLib.achievement.edit` | the hook in the engine's setter |
| `saves/achievements.txt` | what is unlocked: id, time, how far. One file for all profiles. `MAD2_ACH_FILE` names another one |

`MAD2_ACH=0` switches all of it off, `MAD2_ACH_LOG=1` says in the log what is found in each level, `MAD2_ACH_GIVE=id,id` unlocks for a test.

## How the game awards them

The scripts of the PC game still set `System.Game Achievement` to a number from 1 to 49 (except 44, Arcade Emperor, which no script gives), and nobody read it. The setter now reports the number.

Many of these places stand behind `IF System.Hardware Platform == 0`, the Xbox 360 (1 PS3, 2 PC, 3 Wii, 4 PS2), and so do the notes of the best difficulty in soccer, Hot Durian and diving. Other checks of the same kind choose
buttons and screen sizes, so the platform cannot simply be changed. When a level is there, its scripts are searched, and a check is opened only when the steps it guards contain an award or a `BestDifficulty_*`: `== 0` becomes
`>= 0`, `!= 0` becomes `< 0` in the memory of the running game. The golf ball's checks are opened all three, one of them notes that the ball touched the ground.

## Tests

The rest is looked up while a level is played (`ach_t_*`):

- variables of the saved game (monkeys, coins per level, best results, finished levels). These also find what an old saved game has reached
- variables of a script in the level, found by the script's name: soccer, Juicy Juicy, the race, diving, golf, the clinic, Monkey Match, peppers, bananas

Dambusters is the one level an old saved game does not remember having finished: play its end again. Cheats do not keep anything from being unlocked.

The first game's levels run inside this game's and are left alone.

## Adding one

A line in `native_achlist.h`: a new id that never changes, name, text, points, 0, and a test. For a number in the saved game that is enough:

    A("frequent_flyer", "Frequent Flyer", "Jump 5000 times.", 5, 0, ach_t_least, "SavedStats_Jumps=5000")

(its name also goes into `ach_gn`). Anything else gets an `ach_t_` function. Mods can add their own without touching this: `achievements` in [MODS.md](MODS.md).
