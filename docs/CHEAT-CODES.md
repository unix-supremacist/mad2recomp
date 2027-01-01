# Madagascar 2 cheat codes

Codes are entered in the title's Options > Cheats > Enter Cheat: eight icons, in order. A correct code unlocks the cheat and switches it on; it then appears in Toggle Cheats.
Icon numbers are the engine's symbol ids (0-10).

## Symbol ledger
| Id | Icon | Id | Icon |
|---|---|---|---|
| 0 | Flower (Red Flower) | 6 | Pawprint |
| 1 | Giraffe (Melman) | 7 | Penguin (Skipper) |
| 2 | Hippo (Gloria) | 8 | Zebra (Marty) |
| 3 | Leaf | 9 | Pink (Pink Flower) |
| 4 | Lion (Alex) | 10 | Lady (Hula Girl) |
| 5 | Monkey | | |

## Original game cheats
| Cheat | Code | Symbol ids | Source |
|---|---|---|---|
| Infinite Sprint | Zebra, Zebra, Leaf, Leaf, Flower, Leaf, Flower, Leaf | `8 8 3 3 0 3 0 3` | decoded from script. Recomp: needs no carrot for the first sprint any more, and also works in Waterhole (build_sprint.py) |
| Alex Invulnerability | Lion, Lion, Leaf, Giraffe, Pawprint, Pawprint, Lady, Flower | `4 4 3 1 6 6 10 0` | decoded from script |
| Gloria Invulnerability | Hippo, Hippo, Flower, Leaf, Pink, Lady, Monkey, Hippo | `2 2 0 3 9 10 5 2` | decoded from script |
| Marty Invulnerability | Zebra, Zebra, Pawprint, Leaf, Flower, Flower, Pawprint, Pink | `8 8 6 3 0 0 6 9` | decoded from script |
| Pepper at Will | Flower, Penguin, Flower, Leaf, Lady, Lady, Pink, Monkey | `0 7 0 3 10 10 9 5` | decoded from script |
| Giant Frogs | Leaf, Leaf, Flower, Pink, Monkey, Pawprint, Giraffe, Zebra | `3 3 0 9 5 6 1 8` | decoded from script |
| Swim Backwards | Zebra, Pawprint, Zebra, Lady, Hippo, Penguin, Giraffe, Zebra | `8 6 8 10 2 7 1 8` | decoded from script |
| Invisible New York | Pink, Penguin, Pawprint, Monkey, Zebra, Giraffe, Hippo, Leaf | `9 7 6 5 8 1 2 3` | decoded from script |
| Fast Mangoes | Lady, Hippo, Hippo, Flower, Penguin, Pawprint, Pink, Lady | `10 2 2 0 7 6 9 10` | decoded from script |
| Ball Slow (Golf Ball Stop) | Giraffe, Leaf, Giraffe, Giraffe, Pawprint, Monkey, Lady, Lady | `1 3 1 1 6 5 10 10` | decoded from script |
| Golf Hole 12 | Penguin, Pawprint, Monkey, Monkey, Flower, Leaf, Flower, Zebra | `7 6 5 5 0 3 0 8` | also buyable in Duty Free (Bonus Hole 3). Since 2026-12-23 the code sets `Cheat_Golf_Hole12`, so the toggle really takes the hole away again |
| Golf Hole 10 | Pink, Pink, Pawprint, Pawprint, Monkey, Monkey, Lion, Lion | `9 9 6 6 5 5 4 4` | also buyable in Duty Free |
| Golf Hole 11 | Leaf, Leaf, Hippo, Hippo, Giraffe, Giraffe, Flower, Flower | `3 3 2 2 1 1 0 0` | also buyable in Duty Free |
| A Head of the Game | Pawprint, Monkey, Lion, Leaf, Hippo, Giraffe, Flower, Pink | `6 5 4 3 2 1 0 9` | verified in game |
| Super Mangoes | Flower, Flower, Flower, Flower, Flower, Flower, Flower, Flower | `0 0 0 0 0 0 0 0` | verified in game |
| Penguin Projectile | Giraffe, Giraffe, Giraffe, Giraffe, Giraffe, Giraffe, Giraffe, Giraffe | `1 1 1 1 1 1 1 1` | verified in game |
| Super Butt Bounce | Hippo, Hippo, Hippo, Hippo, Hippo, Hippo, Hippo, Hippo | `2 2 2 2 2 2 2 2` | verified in game |
| Unlock Levels | Lion, Lion, Lion, Lion, Lion, Lion, Lion, Lion | `4 4 4 4 4 4 4 4` | verified in game |
| Debug | none | | no code on PC (platform-gated); the DEBUG Menu level select stays available |
| Buddy Pointer | none | | no code on PC (platform-gated) |

Note: the codes marked "decoded from script" were read from the title script, and their mapping to cheat names comes from the wiki ordering; confirm each in game before relying on it.

## Cheats added by the new-cheats mod
Variables live in `global.bld` and start **locked** (a profile keeps whatever it saved, so old test profiles may still have them on). State is saved per profile in `saves/save_gameN.cheats`; the game's own saves are not touched.

| Cheat | Code | Symbol ids | Effect |
|---|---|---|---|
| Melman's Trash | Flower, Flower, Giraffe, Giraffe, Hippo, Hippo, Leaf, Leaf | `0 0 1 1 2 2 3 3` | debug inputs in the Fix The Plane level (effect not yet verified). 10 coins; also in Duty Free and the pause page |
| Song Skip | Lion, Lion, Monkey, Monkey, Pawprint, Pawprint, Pink, Pink | `4 4 5 5 6 6 9 9` | debug inputs in Volcano Rave (effect not yet verified). 10 coins; also in Duty Free and the pause page |
| Checkpoint Select | Giraffe, Leaf, Monkey, Pink, Flower, Hippo, Lion, Pawprint | `1 3 5 9 0 2 4 6` | LB/RB checkpoint select on the title |
| Upwarp | Pawprint, Pawprint, Lion, Lion, Hippo, Hippo, Flower, Flower | `6 6 4 4 2 2 0 0` | native recomp only: walking off an edge snaps you back up (MAD2_OOBWARP=1 forces it always on). 10 coins; also in Duty Free and the pause page |
| Forced Story Mode | Pink, Monkey, Giraffe, Pawprint, Hippo, Lion, Flower, Leaf | `9 5 1 6 2 4 0 3` | native recomp only: clears the stuck Minigame Launch Mode flag outside real minigames |
| Debug Mode | Pink, Pink, Pink, Pink, Flower, Flower, Flower, Flower | `9 9 9 9 0 0 0 0` | shows the title screen's DEBUG Menu; no Toggle Cheats row; built, not yet verified in game |
| Character Switch | Lion, Zebra, Hippo, Giraffe, Lion, Zebra, Hippo, Giraffe | `4 8 2 1 4 8 2 1` | adds pause > Character Switch where a switcher totem is awake (nowhere else); after it, O opens Select Character, but only near a switcher totem (its script sleeps when you are far away). Only in levels that have the switcher script. Also in Duty Free |

| Mirror Mode | Penguin, Penguin, Lady, Lady, Monkey, Monkey, Penguin, Penguin | `7 7 10 10 5 5 7 7` | mirrors the 3D world; left/right of controller, keys and mouse follow. Starts locked since 2026-12-22. Also in Duty Free |
| Coin Magnet | Pink, Monkey, Pink, Monkey, Flower, Lion, Flower, Lion | `9 5 9 5 0 4 0 4` | coins nearby fly to the player. Also in Duty Free |
| Monkey Magnet | Monkey, Pink, Monkey, Pink, Lion, Flower, Lion, Flower | `5 9 5 9 4 0 4 0` | the collectible monkeys come from 50 away and are collected, several at once too. Not in Volcano Rave. Also catches cubs in Rites of Passage (old Cub Magnet code `4 6 4 6 0 4 0 4` unlocks the same cheat; old Cub Magnet saves migrate). Also in Duty Free and the pause page (`Cheat_MonkeyMagnet`, `tools/content/build_magnet.py`, `build_pull.py`) |
| Marty's Kick | Zebra, Monkey ×4 | `8 5 8 5 8 5 8 5` | B kicks as in the first game (back to the nearest enemy, a slide towards it, a hit behind him), with Mad2's own unused kick animation and sounds. It hurts what roar, spin or butt bounce hurt; boulders and rivets stay Gloria's and Melman's. Not in the air and not while sprinting. Works with and without First Game Marty. Also in Duty Free and the pause page (`Cheat_MartyKick`, `tools/content/build_kick.py`) |
| Fruit Magnet | Leaf, Zebra, Leaf, Zebra, Flower, Lion, Flower, Lion | `3 8 3 8 0 4 0 4` | peppers within 50 feet fly to Gloria, carrots (blue grass) to Marty, and durians in Juicy Juicy come to Gloria (old Durian Magnet code `2 3 2 3 0 4 0 4` unlocks the same cheat; old Durian Magnet saves migrate). Only to the one who can eat them, carrots only while the sprint meter is not full. A pepper that was eaten grows back after five seconds and comes again two seconds later. 10 coins. Also in Duty Free and the pause page (`Cheat_FruitMagnet`, `tools/content/build_pull.py`, `build_durian.py`) |
| Coin Repulser | Lion, Flower, Lion, Flower, Monkey, Pink, Monkey, Pink | `4 0 4 0 5 9 5 9` | coins the player comes close to (8 m) run away over the ground, slower than somebody running and at most 12 m from their place: they can be run down or cornered, and go back when the player is gone. The code of the magnet backwards; of a magnet and its repulser only the one switched on last works. 10 coins. Also in Duty Free and the pause page (`Cheat_CoinRepulser`, `source/runtime/native_objects.h`) |
| Monkey Repulser | Flower, Lion, Flower, Lion, Pink, Monkey, Pink, Monkey | `0 4 0 4 9 5 9 5` | the same for the collectible monkeys and the cubs in Rites of Passage (old Cub Repulser code `4 0 4 0 6 4 6 4` unlocks the same cheat; old Cub Repulser saves migrate). The code of the magnet backwards; of a magnet and its repulser only the one switched on last works. 10 coins. Also in Duty Free and the pause page (`Cheat_MonkeyRepulser`, `source/runtime/native_objects.h`) |
| Fruit Repulser | Lion, Flower, Lion, Flower, Zebra, Leaf, Zebra, Leaf | `4 0 4 0 8 3 8 3` | peppers, carrots (blue grass), durians and other lions' thrown mangoes keep away from the player (old Durian Repulser code `4 0 4 0 3 2 3 2` unlocks the same cheat; old Durian Repulser saves migrate). The code of the magnet backwards; of a magnet and its repulser only the one switched on last works. 10 coins. Also in Duty Free and the pause page (`Cheat_FruitRepulser`, `source/runtime/native_objects.h`) |
| Free Camera | Penguin, Giraffe, Penguin, Giraffe, Penguin, Giraffe, Penguin, Giraffe | `7 1 7 1 7 1 7 1` | code-only (not sold, issue #1): the debug camera without the rest of Debug Mode: hold LT + RT and press A |
| Alex's Claws | Lion, Leaf, Lion, Leaf, Lion, Leaf, Lion, Leaf | `4 3 4 3 4 3 4 3` | B swipes, up to three times in a row; in the air a dive at somebody near. Hurts targets with the first attack response their script reads (`attacked_roared`, `attacked_spin`, `attacked_kicked`, `attacked_buttbounced_knockdown`); swipes and dives stop at walls |
| Skip Monkey Scenes | Monkey ×8 | `5 5 5 5 5 5 5 5` | collectible monkeys are taken in passing: no scene, no stop, the sound and the counter stay (build_magnet.py). Also in Duty Free and the pause page |
| Mort Projectiles | Giraffe, Monkey ×4 | `1 5 1 5 1 5 1 5` | Alex throws Mort: the penguin of Penguin Projectile with another figure, in Waterhole, Brave New World and Rites of Passage (build_mort.py). With both on, Mort. Also in Duty Free and the pause page |
| Give Coins | Lady, Pink ×4 | `10 9 10 9 10 9 10 9` | a joke: costs 100 coins in Duty Free or on the pause page and gives 1 back (so 99 are gone). Nothing else; the coins of the levels and the progress stay as they are |
| First Game Alex | Lion, Pink ×4 | `4 9 4 9 4 9 4 9` | Alex: run, turn, fall and jump like in the first game. Also in Duty Free and the pause page |
| First Game Marty | Zebra, Pink ×4 | `8 9 8 9 8 9 8 9` | Marty: the same, and jump again in the air = long jump, Y while running = slide, crawling, ledges. Also in Duty Free and the pause page |
| First Game Gloria | Hippo, Pink ×4 | `2 9 2 9 2 9 2 9` | Gloria: the same, and ledges. Also in Duty Free and the pause page |
| First Game Melman | Giraffe, Pink ×4 | `1 9 1 9 1 9 1 9` | Melman: the same, and ledges. Also in Duty Free and the pause page |
| Photo Album | Leaf, Monkey ×4 | `3 5 3 5 3 5 3 5` | the album the game never switched on: pause > Extras gets Take a Photo and View Photos, good safari and photo-shoot pictures go in by themselves. Every kept picture is also a PNG in `photos/` next to the saves. Also in Duty Free (10 coins) and the pause page |
| Fast Mort | Hippo, Monkey, Hippo, Monkey, Hippo, Monkey, Hippo, Monkey | `2 5 2 5 2 5 2 5` | Mort's Adventure with the faster rolling, stronger boosters, bumpers and see-saws of the European PlayStation 2 version (25 fps), at any frame rate. 10 coins; also in Duty Free and the pause page |
| Ball Speed (72 fps) | Penguin, Hippo ×4 | `7 2 7 2 7 2 7 2` | the golf Ball Stopper does what the original does at 72 frames per second, at any frame rate: holding it makes the ball faster instead of stopping it. Needs the Ball Stopper itself switched on. Nothing else of the golf changes. Also in Duty Free and the pause page |
| Ball Stop | Penguin, Hippo, Hippo, Penguin, Penguin, Hippo, Hippo, Penguin | `7 2 2 7 7 2 2 7` | the golf ball stops at once (button Y). The three ball cheats have a button each and work alone or together: Ball Slow B, Ball Speed X, Ball Stop Y |
| First Game Mini-Golf | Flower, Pink ×4 | `0 9 0 9 0 9 0 9` | the first game's nine holes appear in Minigames: "Mini-Golf (2005)" alone, "Mini-Golf (2+1)" after Mad2's own course. Needs First minigames in the launcher. Also in Duty Free, 25 coins |
| Monkey Match bonus card | Monkey, Monkey, Leaf, Leaf, Monkey, Monkey, Leaf, Leaf | `5 5 3 3 5 5 3 3` | also in Duty Free and the pause page (10 coins); not in Toggle Cheats, it is simply owned |
| Unlimited Mangoes | Lion, Lion, Zebra, Zebra, Monkey, Monkey, Lady, Lady | `4 4 8 8 5 5 10 10` | Alex's mango throws cost none and work at 0 mangoes in every playable Alex level (Waterhole, Brave New World, Rites of Passage, Island Fever, Prepare to Launch ground and plane, Fix the Plane); in Island Fever the butterfly-net branch stays vanilla while the net is active. Dam Busters has no playable Alex (the Marty soccer level; the Player_Alex gates there are harmless). Pickups still add, dodgeball still takes all and gives back the same, and the count saved is what was collected. Reusable throw/HUD/model/sound assets live in global.bld (Waterhole, Brave New World and Rites keep their local copies; the other levels bind their unresolved mango slots to global). Also in Duty Free and pause > Extras > Alex (`Cheat_UnlimitedMangoes`, `tools/content/build_mango_global.py`, `tools/content/build_mango.py`, `tools/content/build_unlimited.py`) |
| Invulnerability - Mort | Monkey, Giraffe, Monkey, Giraffe, Hippo, Penguin, Hippo, Penguin | `5 1 5 1 2 7 2 7` | Mort ignores hurts in Mort's Adventure (`DF_Invincible_Mort`, `tools/content/build_invincible.py`). Also in Duty Free and pause > Extras > Mort, 25 coins |
| Invulnerability - Melman | Giraffe, Lion, Giraffe, Lion, Penguin, Lady, Penguin, Lady | `1 4 1 4 7 10 7 10` | Melman ignores hurts in every level where he walks (Waterhole, Brave New Wild, Rites of Passage, Island Fever, Prepare to Launch, Prepare to Launch plane, Fix the Plane, Wooing Gloria; `DF_Invincible_Melman`, `tools/content/build_invincible.py`). Also in Duty Free and pause > Extras > Melman, 25 coins |

Until 2026-12-22 the codes of the five new cheats and golf holes 10/11 switched on the wrong variable (one place off, see NEW-CHEATS.md): Upwarp and Forced
Story Mode did nothing useful. Fixed; verified in game: Song Skip -> VolcanoRave, Upwarp -> Upwarp.

Every buyable cheat can also be bought and switched on or off while playing; pause -> Extras groups rows under **Cheats** (general gameplay), one submenu per character (**Alex**, **Marty**, **Melman**, **Gloria**, **Mort**), **Cosmetics** (Giant Frogs, Swim Backwards, Super Mangoes, Penguin Projectiles, Mort Projectiles), **Costumes**, and **Minigames** (golf and minigame unlocks). Code-only cheats (Free Camera, A Head of the Game, Checkpoint Select, Forced Story Mode, Debug Mode and the golf hole / debug toggles) are never sold; some appear in pause only once their code was entered. Super Mangoes is one of the game's own Duty Free cheats (25 coins) and is also sold in pause > Extras > Cosmetics (its eight-flower code still works too). In normal story levels the pause menu's **Exit** item contains **Restart**, **Exit to Map** and **Exit Story**, reusing the original handlers and confirmation dialogs; Checkpoint Select still changes Restart into the checkpoint list, and the Convoy Chase replay mode and launch-level halves are preserved. Minigame, tournament, map and demo pause menus are unchanged. Checkpoint Select also changes pause -> Restart: it asks which checkpoint.

The four penguin hats (Skipper, Private, Kowalski, Rico) are **Costumes**, not cheats or codes: they are only under Costumes / Duty Free, cost 10 coins, and old `Cheat_Hat_*` saves act as internal costume flags. Since issue #1, All Cheats / All Shop count only buyable cheats and goods; unlock-all unlocks exactly the buyable cheat set (old merged Cub/Durian codes map onto Monkey/Fruit).

In Convoy Chase, Restart keeps what was being played (chase, monkey hunt or free roam). In the free roam Y (E on the keyboard) starts the monkey hunt, or the chase once every monkey is caught.

The debug camera (Debug Mode or the cheat Free Camera on, hold LT + RT and press A) ends with B; A drops the player at the camera, Y goes back to where the player was. It flies equally fast at every frame rate. With the mod Character Switcher, F5 also brings the player back at the camera.

Until 2026-12-23 there was one cheat for the moves of all four (`Cheat_Mad1Moves`, code 8 1 2 4 8 1 2 4) and one costume for the hats (`DF_Penguin_Gear`). `native_cheatvars.h` hands their state on to the
new ones the first time a profile is used (block 3a and `mad2_cv_read_file`); the old code does nothing any more.

Pause > Extras lists every row of Toggle Cheats under its group (general Cheats, the character submenus, Cosmetics and Minigames); the hats are under Costumes. Only behind their codes: Unlock Levels and Debug Mode (Golf Hole 10/11/12 are sold under Minigames).

## Master code
| Cheat | Code | Symbol ids | Effect |
|---|---|---|---|
| All Cheats Unlocked | Flower, Giraffe, Hippo, Leaf, Lion, Monkey, Pawprint, Pink | `0 1 2 3 4 5 6 9` | unlocks and enables exactly the 40 buyable cheats from `tools/content/shop_catalog.py` (including the merged Monkey/Fruit families, First Game Moves and the new Mort/Melman invulnerability cheats); code-only cheats (Free Camera, Checkpoint Select, Forced Story Mode, Debug Mode, golf debug holes, ...) stay as they were (issue #1) |

## Adding a code
1. Pick eight symbol ids that match no code above (any of ids 0-10).
2. Add a line to the rows file used by `tools/igzedit/cheat-pipeline/build_codes.sh` (`record key stringinfo-addr name | s0,s1,...,s7`), rebuild, and add the code to this file.

## Duty Free shop unlocks (Minigames list, after Ball Stop's slot)
Each of these cheats can also be bought in Duty Free > Minigames (the item labels reuse unused Monkey Gallery fun-fact lines, Fact(00)-Fact(14)).
All buyable cheats and goods cost 10, 25 or 50 coins, except Give Coins at 100 (99 net after its 1-coin return): Photo Album, Fruit Magnet, all repulsers, Monkey Match bonus card, Melman's Trash, Song Skip, Fast Mort and Upwarp are 10. The complete permanent buyable set (40 buyable cheats and 32 goods) costs exactly 1600 coins, matching the 1600 coins in the 18 levels (1599 net after Give Coins' 1-coin return), so fair play can buy everything. A purchase sets the cheat's variable to 1 (unlocked, off); it then appears in Extras where it is switched on (2). Codes still work too.
Infinite Sprint, Invulnerability - Alex/Gloria/Marty/Mort/Melman, Peppers at Will, Giant Frogs, Swim Backwards, Invisible New York Pals, Fast Mangoes, Super Mangoes,
Penguin Projectiles, Gloria Super-Buttbounce (Super Butt Bounce), Melman's Trash, Song Skip, Upwarp. Since 2026-12-22 also Character Switch, Coin Magnet and Mirror Mode.

Notes on two of them (2026-12-26):
- **Gloria's peppers cheat under water**: she took the direction of the last pepper she had eaten and kept swimming that way (the original does it too). A charge from the cheat now forgets that pepper first (`build_voices.py`, `peppers()`); chains of real peppers are unchanged.
- **Upwarp** does nothing in the first half second after the player arrives in a level or is put somewhere else by a script (a checkpoint after a restart): the ground there may not be loaded yet, and that is not "walked off an edge".
