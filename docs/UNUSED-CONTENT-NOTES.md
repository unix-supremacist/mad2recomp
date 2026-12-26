# Cross-version scan for unused / cut content (2026-12-20, read-only, nothing patched)

> **Correction (2026-12-22): "no audio built" below is wrong.** A pak entry with `_streamArchiveHash` 0 has its recording inside the .pak itself (FSB3 clip, size in `_data`). 522 of the English lines
> work like that, all other 3324 are streams and every one is found in its level's .arc. So no voice line is missing in retail: Mort's own voice, the durian lines, tourist yelps, hurt sounds and Alex's
> General_BalanceBeam1..6 lines all have audio. The balance-beam lines are in BraveNewWild, Prepare2Launch_Plane, RitesOfPassage and Waterhole; BraveNewWild and Waterhole never play them.
> Data check only, not listened to in game.

Compared every level of four versions by the names inside them (asset paths, object/script names from `level.bld` and the
other inner files, plus the stream-file list of each `.arc`):
- PC retail `mad2/Content/Streams/win`
- PS3 `DreamWorks Madagascar - Escape 2 Africa (USA) (En,Fr) (2)/.../PS3_GAME/USRDIR` (BE IGZ, same IGA container)
- Wii `mad2-consoles/wii_root/DATA/files` (BE; no `global.bld` there)
- PS2 `mad2-consoles/ps2/LEVEL_*` (8.3 names, e.g. `WATERH1`)

Tools: `tools/costumes/scan_all.sh` -> `scan.py` (per level `.str`/`.arc` sets in `/dev/shm/unused/sets/<plat>`), `diff.py OTHER [pc]`.
Name matching only: it finds content that is *named* on one version and not on another, not differences inside shared objects.

## PS3 vs PC (closest version; PS3 audio is identical except credits/title)
1. **Costumes** (13 clothing levels): PS3 has the real meshes, clothing actors and spawn blocks; PC has none. **Restored on PC 2026-12-21** (in `patches/new-cheats`, incl. the PS3 swimsuit bottom). Details: `COSTUMES-NOTES.md`.
2. **Credits**: PC `Credits.bld` plays `Movies/Mad2Credits3.bik` (+ `credits_text_master`). PS3/Wii/PS2 run a real-time credits scene in
   Waterhole (`Levels/Waterhole/Scripts/credits_master.ai`, `credits_castMember.ai`, `credits_text_master.ai`; `Credits_Alex/Melman.mdl`,
   `Hippo_Hat_Red.mdl`, `ChimpOutfits_MasonTux/PhilHat.mdl`, the whole cast with visemes/dance anims) and ~237 voice streams in
   `CREDITS.ARC` (general_peppers_*, vr_mp*, rop_musicalchairs_lastchair*, pr_slots_return*, wh_comments*, ...). The PC movie is presumably
   a capture of that scene, so restoring it is a large port (whole level, BE) for little visible gain.
3. Platform-only: `ControllerMonitor_PS3/SaveGameManager_PS3/VideoOptions_PS3/diskMonitor_PS3.ai` in global, PS3 button icons,
   a Kung Fu Panda trailer (`Movies/ps3/KFP_ps3.bik`) in title. Not cut content.
4. Stray single sound references present only on PS3: `JeepChase` `General_GettingHurt_8/11_MELMAN.wav`, `Map`
   `DB_Section3_Laugh4/5_NANA.wav`, `Prepare2Launch_Plane` `MA_General13_MORT.wav`. Minor; not checked whether PC has them in other levels.

## Cut on every version (only a saved variable exists, no reader, no assets)
No PC level's external table references these `DF_*` vars, PS3's per-variable references are identical to PC's for all of them
(`tools/costumes/ext_be.py` + `ps3_global_keys.json`; only the 5 costume vars differ), and no version has assets named after them:
`DF_Mort_Viking`, `DF_Penguin_Gear`, `DF_Coin_Magnet`, `DF_Monkey_DowsingRod`, `DF_Photo_Album`, `DF_Secret_Code`, `DF_Concept_1..3`,
`DF_Video_3`, `DF_Minigames_Minigolf_Hole_4..6`, `DF_Minigames_Minigolf_Pitch`, `DF_Minigames_{CardMatch,Chairs,DrMelman,Durian,Soccer}_Extra_1/2`,
`DF_Monkey_Floatie`, `DF_Monkey_Tux`, `DF_Julien_Crown`. Nothing to restore beyond inventing new behaviour.
Shop leftovers with some data on all versions: `lemurLoot_item_CardMatch_1/2` (StringInfos, never listed), `lemurLoot_Media_ConceptArt1`
(no image/movie anywhere), `cost_video_5`, `Julien_Crown.mdl` + `cost_c_Julien_Crown` (the model Julien wears in the shop).
(Already restored earlier: the DF gameplay cheats - Giant Frogs, Invincible *, Invisible Zooster, Swim Backwards, Fast Mango, Pepper,
Buttbounce - have real readers in levels and are in `patches/new-cheats`.)

## Full list of unused shop items (PC retail; PS3 identical)
Source: members of global's `PurchasedItems` set (95 `DF_*` vars) vs the 4 shop lists (Apparel 4, Media 4, Minigames 9,
Monkey gear 47) and per-level external references.
- Shop entry exists but is never listed, content exists: the 5 costumes (`DF_Alex_Fruit_Hat`, `DF_Gloria_Swimwear`, `DF_Marty_Hat`,
  `DF_Melman_Clockhead`, `DF_MotoMoto_Mustache`); `lemurLoot_item_Minigolf_Hole3` (`DF_Minigames_Minigolf_Hole_3`, Golf Bonus Hole) and
  `lemurLoot_item_Minigolf_Stop` (Ball Stop), both read by the golf levels and unlockable by cheat code; Ball Stop is in the shop via `patches/new-cheats`.
- Shop entry exists, no content: `lemurLoot_item_CardMatch_1/2` (`DF_Minigames_CardMatch_Extra_1/2`, Card Match never reads them),
  `lemurLoot_Media_ConceptArt1` (no image/movie anywhere; probably `DF_Concept_1`).
- Partial: `DF_Julien_Crown` (model `Julien_Crown.mdl` + `cost_c_Julien_Crown` in DutyFree, no shop entry; **added to the shop and to playable Julien in Wooing_Gloria 2026-12-21**, see COSTUMES-NOTES "Julien Crown");
  `DF_Video_3` (`cost_video_3` only; the 4 listed videos use `DF_Video_1/2/4/5`, the 5th movie does not exist).
- Save variable only: `DF_Mort_Viking`, `DF_Penguin_Gear`, `DF_Coin_Magnet`, `DF_Photo_Album`, `DF_Secret_Code`, `DF_Concept_2/3`,
  `DF_Minigames_{Chairs,DrMelman,Durian,Soccer}_Extra_1/2`, `DF_Minigames_Minigolf_Hole_4/5/6`, `DF_Minigames_Minigolf_Pitch`,
  `DF_Monkey_DowsingRod`, `DF_Monkey_Floatie`, `DF_Monkey_Tux`.

### Follow-up details (PC retail, 2026-12-20)
- **Julien Crown**: `Julien_Crown.mdl` + an ActorInfo `Julien_Crown` in DutyFree (referenced from `DutyFree_master.ai` pc107 next to
  `DutyFree_Julien`). Attach node **`dutyfree - crown`** (bone `g_head`) is on the base `Julian.mdl` body, so it exists wherever that model is
  loaded: BraveNewWild, Dam_Busters, DutyFree, FixThePlane, IslandFever, map, Prepare2Launch, Prepare2Launch_Plane, Waterhole, Wooing_Gloria.
  Julien is never playable: Soccer `Soccer_Julien` = `Soccer_NPC.ai` (`JulianSoccer.mdl`, no crown node), Diving = `Dive Judge Lemur Julien`,
  Animal Chess = `AC_Julian.mdl`. A restore would show the crown on NPC/cutscene Julien in those 10 levels.
- **Moto Moto mustache**: `clothing - mustache` (bone `J_Head`) is also on his minigame models (`motoDiver.mdl` in all 4 DivingLocation
  levels, `MotoMoto_HotDurian.mdl`, `MotoMoto_VolcanoRave.mdl` in map), so playable Moto (Diving, Hot Durian) could get it too; PS3 only spawns
  it in the 6 story levels.
- **Card Match**: 17 card faces (`Match_Card_{Bird,cage,Chimp,Coin,Croc,Dino,double,Doughnut,egg,frog,Ingredient(Fern),Ken,Ring,Scorpion,
  Shroom,tfb,Turn90}.mdl`, textures card01-04/06-08/10-19); same set on PC/PS3/Wii; all are dealt in some of the 11 deck layouts
  (`Match_Card_Game.ai`, `All Match Cards` per round). Never dealt: actor pairs `Match_Card_Scorpion_SWAP_2A/B` (ID 8) and
  `Match_Card_Turn90_SWAP_1A/B` (ID 9), reusing the Scorpion/Turn90 models. **`Match_Card_20.mdl` + `card20.png` exist only in DutyFree** as
  `SpriteInfo Item_Icon_Card_Match` (set `Minigame_Icons`), the icon of the unlisted Card Match items: card 20 is the only card art not in the game.
  Shop text: "Card Match - bonus card 1" / "... 2". `DF_Minigames_CardMatch_Extra_1/2` are not read by Card_Match_Game.
- **Card Match bonus card: restored 2026-12-23** (`tools/content/build_card.py`, in the pack's FixThePlane; `build_shop.py`, `pausepage.py`, `build_title.py`). `lemurLoot_item_CardMatch_1` is in the shop (after Bonus
  Song 4) and in the pause page's Minigames with the game's own text, icon and price (25); code Monkey, Monkey, Leaf, Leaf, Monkey, Monkey, Leaf, Leaf. While `DF_Minigames_CardMatch_Extra_1` > 0, each of the 11 decks deals
  the never-dealt pair `Match_Card_Turn90_SWAP_1A/B` (number 9) with DutyFree's `Match_Card_20.mdl` (white arrow) in place of one pair of blanks (one pair more to match: round 1 has 12 cards instead of 10) or of the
  deck's first pair where there are no blanks. No card of the game has an effect of its own, so what else it might have done is unknown. Seen in game: Normal round 1, Hard, arrow flipped, shop and pause list. The code was entered in the title
  (2026-12-23: name shown, save changed). Matching the pair (scratch copy dealing only it): score 2, the round ends, Continue offered; the round ends when both scores add up to the cards dealt, so the extra pair counts by itself. `CardMatch_2` stays the Julien Crown's text slot.
- **Minigame extras** (Chairs/DrMelman/Durian/Soccer Extra_1/2): no shop entry, no shop text (DutyFree ENGLISH.pak has text only for the shipped
  extras + Card Match bonus cards + Concept Art), no reader. Pattern from the shipped ones: 2 unlockables per minigame (Diving "new location 1/2",
  Golf bonus holes, Rave bonus songs). Only lead: Soccer's top-level ScriptSet `Soccer_ExtraPlayers` is referenced by nothing, and two of its
  actors exist only there: `Soccer_Lion` (outfield) and `Goalie Template_Zuba` (the other members are used). Nothing similar in
  RoP_MusicalChairs / DrMelman / Minigame_HotDurian (only `Pick_Player_UI_actor` / `Player UI Controller` leftovers).
- **Minigolf Pitch**: save var only; no text, no asset, no reader. Golf "pitch" names are aim/camera angle variables (`swing_pitch`,
  `ARROW_PITCH_*`), unrelated. `DEBUG_extra_balls` exists in every golf level.
- **Monkey decorations Dowsing Rod / Floatie / Tux**: no model, texture or name anywhere (all 47 shipped decorations have models
  `01_beads.mdl`..`06_tinawning.mdl`, `MonkeyClothing_*`, `01_UW_*`). Nearest existing asset for a Tux: `ChimpOutfits_MasonTux.mdl` (FixThePlane;
  console credits). Gallery slot 7 signs (`07_go_away`, `07_keep_out`, `07_realty_a/b/c`) are used by the gallery script (`Position 7` subset).

- Correction: Julien *is* playable in story Wooing_Gloria (one of the 10 crown-node levels), so the crown can show on playable Julien there.

### Photo album (`DF_Photo_Album`) - half-built system in global (PC, PS3 global script is the same)
- **Restored 2026-12-23** (`tools/content/build_global.py` + `pausepage.py` + `source/runtime/native_photos.h`), on the game's own variable `DF_Photo_Album`, as cheat, shop item and pause page item:
  - pause > Extras > Take a Photo / View Photos (only while it is on): closes the menu, `Photo_Request` 1 / 2, TakePictureMaster does the rest with the game's own page and question.
  - The question comes for the player's own pictures only. The safari (6 animals, 6 places) and the photo shoot judge theirs (`photo_quality_value` 1 bad, 2 good) and go on after 3 s by a clock of their own,
    so the good ones are kept without a question and the bad ones not. Tested by setting the two variables in IslandFever, not by playing the safari.
  - Fixed on the way: "Loading..." on pictures nobody judged; the 28 spaces in front of the question (Dutch and Swedish had none); the small picture stood behind the sign, now beside the buttons.
  - How the capture works: the property x145 of a sprite makes the engine do CreateOffscreenPlainSurface(window size) -> GetRenderTargetData -> LockRect in the same frame, shrunk to a 256x256 RGB565 texture that
    lives as long as the game runs (it survives level changes). Nothing of it goes into the save.
  - Files: `Photo_Kept` = 1 makes the runtime write the frame it copied at GetRenderTargetData to `<saves>/photos/photo-DATE-TIME.png` (window size, no HUD). At the next start the newest six go back through the same
    call, one at a time (`Photo_Stored`, protocol in native_photos.h). All save files share the album. A seventh picture takes the place of the oldest; its file stays.
  - The PNG code was tested on its own with sanitizers: sizes 1x1 to 3840x2160 identical after another reader, files of other writers read, 300 damaged files refused without harm. Trap: hooks in mad2_native_dispatch before
    `after_invoke:` run BEFORE the real call.
  - Slot trap: the incoming picture of a full album must be marked "used" too (x4d), or the next new one takes its place instead of the oldest one's. Seen on the real path as well (title > New Game > Extras > View Photos: all six files in order).
- `global` actor `take_picture_master` (`Includes/Global/scripts/TakePictureMaster.ai`, set `Take Picture Actors`) is the shared camera
  back end. On start-up it spawns `max_num_photos` album slots (6; 4 or 3 depending on a platform value) from `Photo_Template_Sprite`
  (texture `photo_blank.png`) into `photo_sprite_set`, plus a `scratch_photo` from `Photo_Frame_Template_Sprite`.
- Shipped path: Waterhole Photo Safari / Wooing Gloria photoshoot (`Photoshoot_camera.ai`) do `FIND-VAR "take_picture" = 1` and set
  `Photo_Quality_Value` on it -> the photo is shown (flash, scale 233x200 -> 133x100), quality text (`generic_good/bad_photo_string`).
- **Never switched on:** variable `offer_to_save_picture?` -> after the photo, a Yes/No menu "Do you want to keep this picture?"
  (`Prompt_Take_Picture_Keep`, `Menu_Yes/No`); Yes copies the picture into the first free album slot (slot `ID` 0 -> 1).
  Variable `show_pictures` -> shows every album slot as a thumbnail (scale 100*3.6/5.6 x 100*3/5.6) with a `Paused_Opt_Continue` prompt,
  closes on button. No level and no global script sets either variable; nothing reads `DF_Photo_Album`.
- `SavedStats_Photos` is in the `SaveGame`/`SavedStats` sets (saved to disk) but no script reads or writes it.
- The captured image survives a level change (seen), not the end of the game (no
  script saves image data; see above). The capture flag on the photo sprite is an unnamed property (PC key 0x145, hash 0x81352339).
- Separate, shipped: IslandFever's Julien photo reward (`PhotoSpinReward.ai`, `PhotoRewardSequence`, spawned from the butterfly goal) uses
  its own `my photo` sprite + Julien "Photo##_Success" lines; it does not go through take_picture_master.
- Restore idea: set `offer_to_save_picture? = 1` on take_picture_master when `DF_Photo_Album` is owned (global or the photo minigames),
  and set `show_pictures = 1` from a menu entry (pause menu / DutyFree) to view the album.

### Dodgeball (RitesOfPassage, `RoP_DodgeballMaster.ai`, PC)
- Shipped: `RoP_DodgeballStage` 1 = survive 30 s (`Stage1Countdown`); 2 = hit 5 lions; 3 = hit 10 more (`LionTargetCount = hits + 10`);
  4 = hit 15 more; then `Dodgeball_Complete`. 8 lion actors `DodgeballLion(1..8)` in `Dodgeball_Lions`. Only goal text used:
  `DodgeballLionsHitGoal` "Hit @ lions!".
- Unused (in `RoP_Dodgeball.lvl`, nothing references them):
  - `DodgeballStageSpriteStrings` with `Dodgeball_Stage 1..5` ("Stage 1".."Stage 5"): a **5th stage**, no logic exists for it.
  - `DodgeballMoreLionsHitGoal` "Hit @ more lions!" + singular variants `DodgeballLionHitGoal(singular)` "Hit @ lion!",
    `DodgeballMorLionsHitGoal(singular)` "Hit @ more lion!" (the shipped stages 3/4 count cumulatively but show "Hit @ lions!").
  - Lose screens `Dodgeball_PlayerLose_LionCount` / `...LionCountTarget` ("This time you hit @ lions!" / "You need to hit @ lions to
    advance!") and `Dodgeball_PlayerLose_Stage1Time` / `...Stage1TimeTarget1/2`; `Dodgeball_LionCount`, `Dodgeball_PlayerWin`.
  So "more than 10 lions" = stage 4 (15 more, 30 total) is in the game; the cut parts are stage 5 and the per-stage result screens.
- Other RoP leftovers (unreferenced actors): `Durian_ProxMine`, `Durian_Roller` (GameElement_Durian includes), `Canyon_TopRushingRiver`,
  `Ring Template` (ring.mdl), `Zuba_DurianInstructions`, debug/TEMP actors. Not checked whether the durian types are used elsewhere.
- Tools: `tools/costumes/varnames.py LEVEL.bld SCRIPTDUMP.json OUT.bld` (copy whose script-pretty shows variable names instead of
  `OpCreateVariable("create variable||with|members")`; analysis only, never ship it); `tools/costumes/orphans.py LEVEL.tree`
  (objects only held by `*.lvl` sets; filter against script-pretty names, many hits are editor folders).

### Prepare2Launch + Prepare2Launch_Plane (PC; `orphans.py` on both trees, cross-checked)
- Not cut: Prepare2Launch carries the cutscenes `CS_MortSlingshot_Intro`, `CS_Rivet_Intro`, `CS_VinePull_Intro`, `CS_AlexPlat_Intro`
  (PL_MortSlingshot / PL_Rivets / PL_VinePull anims) unreferenced, but Prepare2Launch_Plane plays all four (`_Slingshot_Master`,
  `StartRivet.ai` / `Ambo_Melman.ai`, `_Pepper_Charge_Master`, `_Platforming_Master`). Leftovers from splitting the level in two.
- Unused in both halves:
  - Goal icons `GOAL_Julien`, `GOAL_Skipper`, `GOAL_RivetCollect` (shipped uses `GOAL_Rivets`; "Talk to Julien/Skipper" goal text exists).
  - Slingshot "bonus loot" counter: `Slingshot_bonus_loot` ("bonus loot"), `Slingshot_counter_string`; `Slingshot_Bonus` is only ever reset
    to 0. Bonus targets are `Slingshot_bonus(4..6)` (give coins) and `Slingshot_target(2..4)`, so lower-numbered ones were deleted.
  - Plane: `Level_Load_Go` / `Level_Load_Stay` ("Go Down" / "Stay"), a cut choice to go back down to the ground level ("Go Down" is Skipper's prompt up there since 2026-12-25);
    sounds `Rivet_UseYouHead`, `RivetPulloout`; `SpriteInfo TEST`, `___READ_ME___`.
  - Goal strings `Goals_CollectRivets`, `Goals_Riveter`, `Goals_Slingshot`, `Goals_PepperGame`, `Goals_Elevator` (Plane) are not named
    by scripts (the `_ingame` variants are); may still be shown via the `Goals` set, not verified.
- Prepare2Launch only: `Stop the Supply Thieves!` (the used ones are `Stop 5/10 Supply Thieves`); suitcase-game sounds
  `LuggageLostPoints`, `SuitcaseWinned`, `Riv_Gold`, `RoundBell`, `SuitCaseOpenBackupPartial` (a scoring/losing-points layer that
  isn't there); `Marty_LoadDurians`; `TempLoad_P2LUPPER`; `Clothing_MotoMoto` (costume script only, no mesh on PC, see COSTUMES-NOTES).
  The suitcase/durian scripts come from a `Levels/RivetTest/` prototype folder.
- Split check (asset-path + actor comparison of both `level.bld`):
  - World geometry is split cleanly: each half has its own `Prepare2Launch[_Plane]_coalesce.wld`. Ground has none of the plane-area
    textures (`DI_AirPlane*`, `DC_newrunway*`, `BambooTower_RADAR*`, palm leaves), Plane has none of the ground ones (waterfall `falls_*`,
    `JG_HeroTree*`/rock lightmaps, conveyor, elevator). The 30 shared level textures are generic (baobab trunk, bamboo platform, vines,
    rocks, sky). So neither half contains the other's level mesh, and gameplay models stay on their own side too (slingshot/rivet models only in Plane;
    conveyor/elevator/luggage models only in ground; Plane does have the `Slingshot_elevator` actor).
  - Shared leftovers from the single level: all 7 P2L cutscenes (scripts, 35 `.hkt` anims, the 14 `CutsceneMDLs_Prepare2Launch` models,
    60 actors in common, mostly cutscene/player/global includes) are in both halves, each playing only its own. Ground keeps the Plane
    cutscenes (slingshot, rivets, vine pull + 3 peppers, Alex platforming), the Plane goal strings and slingshot UI sprites/values;
    Plane keeps the ground cutscenes (level intro, suitcase Gloria smash, Marty kick, mole/lemur/suitcase cutscene actors) and
    `RivetTest/SuitCaseMaster.ai` with no actor using it.
  - Layout (`mad2repack2 bob-level-inventory` actor positions + mesh bound unions): both halves use one shared coordinate system.
    Ground playfield is around the origin (actors X -58..65, Z -30..68, ground elevator `Elevator_hero` at (-1.5, 0.4, 61.8)).
    The Plane area is a separate section offset ~1380 units in X and 63 up (actors X -1495..-1377, Y ~63; mesh bounds reach X -1690),
    like the Waterhole subsections. Ground still has an `Elevator_plane` actor at (-1379.2, 63.1, 18.8), next to the Plane's start
    (`_LEVEL_Startpoint` (-1379.6, 63.1, 8.3), present with the same coordinates in both halves), so the elevator rose about 63 units and
    then moved the player to the far section. The meshes do not physically join; ground mesh bounds stop at X -894 (backdrop).
    41 shared actors have the same coordinates in both files (4 cutscene dummies differ only in Y).
  - Evidence of the original link: masters `_P2L_Level_MasterLower.ai` (ground) / `_P2L_Level_MasterUpper.ai` (Plane),
    `P2L_End_LOWER_Level.ai`, `Elevator_Lower.ai`, `TempLoad_P2LUPPER`, and the unused Plane prompt "Go Down" / "Stay" (going back down).

### MartyRace (PC; scripts from a `Levels/SimpleRace/` prototype folder)
- Shipped field is 5 racers: Marty + `EnemyRacer1`, `EnemyRacer2`, `EnemyRacer3_Mel` + `RhinoRacer` (`Rhino.mdl`, `RhinoRacer.ai`, own
  lap/checkpoint logic, bee gag via `BeesBeesBees`). All start at (-403..-396, 0.1, -906). Placement counts every
  `Enemy_Racer_Waypoints` member (incl. `Rhino_Waypoint`) ahead of `Player_Waypoint` and shows `1st`..`5th`.
- Unused:
  - `6th` (StringInfo/sprite text "6th", in the `Race` set, never shown): placement UI was built for a 6th racer that isn't there.
  - `YouWin!` sprite/string "You Win!" (the `Finish` set's "You Lost" and "Try Again" are used; winning uses other UI).
  - `UI_CarrotGhost`: a third sprint-meter sprite (`CarrotFill.png`) next to the used `UI_CarrotBack`/`UI_CarrotFill`, probably a
    "ghost"/drain preview of the carrot meter.
  - Sounds `Marty_Sprint_Boost`, `Bees!` (the bees use their own swarm loop), `marty_kick(_whiff)`, generic leftovers.
  - Template/temp actors: `Toad_template`, `ButterflyTemp`, `_temp_MonkeySpawner`, `StartMinigame` (at origin), empty sets
    `PlayerRacers`, `Teleporters`.
- Placed and self-running (not cut, unless they are inactive in game, not verified): `WaterTrap1..3`, `PoolToad1..7`, the
  `TopShortcutButterfly` 1..4 / race start/end butterflies, `Monkey_01(2)`, `Monkey_01(3)`, `Monkey_02` on the top route
  (~(-205, 12, -1015)).

### IslandFever (PC; same on PS3/Wii/PS2 except costumes and PS2 dev scripts)
- Goal text (StringInfos, order matches the pak text order, so the text mapping is inferred): `Goal01` Grab Silver Coin, `Goal025` Beat Mort,
  `Goal03` Kick Balloons, `Goal04`/`Goal0401` Roar Birds, `Goal05` Ride Zipvine, `Goal055` Beat Julien, `Goal06` Bust Boulder,
  `Goal07 - Bounce High`, `Goal07 - Do a Flip`, `Goal08` Score Goals, `Goal09` Rescue Lemurs, `Goal10` Win Game, `Goal_Pepper_Chain`
  Gloria Pepper Chain. Unused: `Goal04`/`Goal0401` (the birds goal uses `Goal String Bird Attack`), **`Goal07 - Do a Flip`** (a dropped
  version of the Bounce High goal) and **`Goal_Pepper_Chain`** (the Gloria pepper chain itself is in the game, `PepperChain_IF` +
  `CoinGold_PepperChain`, but is not a listed goal).
- `AlexBirds_Goal Sprite` (OstrichEgg.mdl) unused; the birds goal shows `Goal Icon Egg`.
- Unreferenced actors: `Lemur_Follower_A/B/C` (Lemur_Ambient.ai), `GreenPepperHint`, `Activate_MortRace` (the race starts some other way),
  `DEBUG_activateWaterForRace`, `DEBUG_NPC_COUNT`, `SplashTester`, ~40 `temp`/`TEMP_` actors. Unused sounds: `Julien: SwimRaceInstructions`,
  `Camera Click`, `LemurAwwGroup`, `Boo`, `MortFallRoll`, `Pose Start`, `Not_Unlocked`.
- Not cut: the Toys for Bob credits in IslandFever (`Credits_00_PaulReiche`..`Credits_17_AdiTaylor`, headings, "Thanks a lot for playing")
  are run by `Credits_Fake`, which `CS_IF_Level_Outro.ai` switches on (deactivation buffer 0) once 70% of the outro remains.
  All 25 `CS_*` cutscene actors are triggered.

### Brave New Wild (PC)
Method as for P2L (orphans.py + varnames.py script-pretty, ScriptInfo addresses labelled with their .ai path from the tree).
Small level, little cut content:
- **Voice lines and recordings (corrected):** voice SoundInfos have no data in `level.bld`. Their recordings are `SoundDataInfo`s in the
  language `.pak` (with `_streamArchiveHash` into the `.arc`), in the same order as the level's data-less SoundInfos (BNW: 153 = 153,
  names line up throughout). `level-tree` works on the `.pak`.
  Unused but **recorded**: set `Alex Generic` = `Whoa` (General_BalanceBeam1_ALEX), `EasyNow` (BalanceBeam2), `EasyTiger` (BalanceBeam3),
  `Gotta be careful` (BalanceBeam5), `Steady Now` (BalanceBeam6), `Scorpion No take Bones` (BNW_BallRolling_ScorpionPit3_SCORPION);
  set `Alex Balance Beam Lines` = `Alex_BalanceBeam_1..5` (General_BalanceBeam1..5_ALEX; `_6` points at General_GettingHurt_6_ALEX);
  `Alex Fall-to-Death Scream` (GettingHurt_6_ALEX), `Melman Fall-to-Death` (GettingHurt_12_MELMAN). The General_BalanceBeam lines are
  Alex's balance-beam comments ("Whoa", "Easy now", ...) that the shared balance-beam code never plays (same in Waterhole).
- Other unused sounds: `Bird_Flap` (BNW's own `Bird_Flap.wav`), `Baby Scorpion Scared Shriek` (reuses `Levels/C2WH/Sounds/Crab_Surprise.wav`;
  `C2WH` = "Crash to Waterhole", BNW's old name, see Waterhole `Load_Name_Crashtowaterhole`), and generic include leftovers (`marty_kick`, `Generic_Teleport`, `Melman_LemurToss_PowerBarLoop`,
  `SoundInfo274..277` footsteps).
- Actors: `TEMP-TELE` at (-988, -13, -914) running `TEMP_Teleport.ai` (moves the player when within 6 units; dev shortcut, not checked whether
  it is active in game); `EndingCSMonkey(2)`: the ending cutscene (`ACTIVATOR_BNW.ai`) shows monkeys (0) and (1), and the third is placed
  but never shown; `DF_MelmanTarget` near the scorpion path; `MangoDummy.ai` is an empty script. Template actors at the origin
  (`Durian_ProxMine`, `Durian_Roller`, `Melman_FlingPadTemplate`, `Boulder_`, `TEMP`) are the same ones RoP has.
- Text: all level text is used. The cave menu (`BNW_Load_Replay.ai`) is titled "The Hidden Cave", with "Replay Level" (Alex only),
  "Monkey Cliffs" and "Stay". The 12 unreferenced StringInfos are generic prompt/switcher templates.
- Not cut: `Gloria-NoWay`/`Melman-NoWay` = BNW_LevelEnteredLater_GLORIA/MELMAN, used by the cave menu.

### Waterhole (PC)
Same method; voice recordings mapped through ENGLISH.pak order (315 level slots vs 314 pak entries; the order holds through the
lines below and drifts by one only at the end, in the fishing lines).
- **Unused recorded voice lines:**
  - `Thug A Scared`, `Thug B Scared`, `Thug C Scared` = WH_ScaredByAlex1_TeasingLION1, ScaredByAlex1_TeasingLION2, ScaredByAlex2_TeasingLION3
    (the teasing lions scared by Alex; their `Cower` lines are used).
  - `Nana_Photo` = WH_TakingNanasPicture_NANA (Nana reacting to her photo; the Nana photo subject itself is used).
  - `Rhino Bee Scream 2/3` = WH_Bees3/4_RHINO (only Scream 1 is played).
  - `Gloria_Screem_At_Crocs` = WH_InWaterBeforeCrocsCleared1_GLORIA (the "...Cleared2" line is used).
  - `Wirecutters_ricoreminder` = WH_wirecuttershint_KOWALSKI.
  - The same Alex balance-beam/fall lines as BNW.
  - `Outro_Race` (WH_Race_Outro 5.1 audio) plus the WH_Race_Outro animations: leftover from before Marty Race was split off;
    MartyRace plays that cutscene.
- **Was Marty Race part of Waterhole?** Partly. Evidence it belonged to Waterhole: the race cutscenes are Waterhole cutscenes
  (`Cutscenes/WateringHole/WH_Race_Intro`, `WH_Race_Outro`); Waterhole still carries the outro animations and its audio slot, and only
  MartyRace plays it; the race is Waterhole goal `GL_WH_Goal(04)_MartyRace`; global numbers it `16_MartyRace`, in the late split-off block
  (14 WaterCaves .. 18 P2L Plane); the build tool lists it on the Water Hole row; MartyRace reuses Waterhole files (`WH_Level_Intro` anims,
  `Levels/Waterhole/Scripts/Bees.ai`, the Waterhole skydome and water textures).
  Coordinates (per-mesh `igAABox`es; tree address + 8 = min vec3, +0x14 = max): the track geometry is at X -487..-118, Z -1101..-770,
  about 500 units south of Waterhole's map (X -302..335, Z -277..275). In 20-unit XZ cells the two overlap only at the origin, where
  both have local-space model boxes. So the two could have shared one space with the track parked off to the side, the same pattern
  as Island Fever's far sections and the P2L plane. Being off-map is not evidence against a merge.
  Missing for proof: unlike P2L, nothing in Waterhole points into the track area (no Waterhole actor outside its ±300 map), and no
  shared actor sits at the same non-origin position. MartyRace's own assets come from a separate `Levels/SimpleRace/` prototype folder
  (35 textures, 16 scripts, 8 sounds). The race is launched from Waterhole's zebras (`Activator Race` (-96, 1, 10),
  `Race Activator.ai` plays `Intro_Race` there), and `Post_Race_Giraffe(1)` sits beside them. Waterhole's `Marty Race` set is the
  zebra crowd (`Zebra_Crowd.ai`, Zebra_line_*, Bump*), which ships.
  Verdict: consistent with the track having been part of the Waterhole build and split off, but not proven.
- **Unused text:** `Goal_Find Bees` "Find Bees" (no matching global goal), `Goal_Fish` "Catch Fish" (the shipped fishing goal is
  global `GL_WH_Goal(08)_Fishing`), "Photographed". Global's Waterhole goal list skips **(10)**: 01..09, then 11 Follow Moto Moto,
  12 Volcano Mystery, 13 Mort's Adventure. That is a cut goal slot, possibly "Find Bees" (guess).
  Prompt fragments `Adventure` "Adventure?", `Again?`, `Cure_more` "Cure more", `Drive the`/`Drive the_No Monkeys` "Hunt more" were replaced by
  whole-sentence strings ("Enter Mort's Adventure?", "Cure more Patients?", "Hunt Monkeys?", "Drive Again?").
- **Unused level-select set `Levels`:** "Enter the" / "Visit the" + `Load_Name_*` with internal names: Crashtowaterhole = "BraveNewWild",
  DrMelman, FixthePlane, Jeep "JeepChase", MartyRace, MortsAdventures "Morts_Adventure", Penguins, RitesofPas "RitesofPassage",
  Volcano = placeholder "Item", WG_CAves "Watercaves". Probably an early hub menu that listed levels by build name. It also confirms
  **C2WH / Crash to Waterhole = Brave New Wild** (also called "Welcome to Africa" in the shipped prompt `TheWild`).
- Unused sprites `Motomoto Photo`, `Photo_Complete_Name`; sound `Gloria_Water_PushTimeSuccess`; Wii-only `Camera_Good_Focus_Wii`.
- Actors are mostly placed, self-running ones (Mango Powerup(0..6), Julien's throne `Throne_Julian.mdl`, `Cutscene Melman_two` giraffe
  crowd, `Airplane_Repair_Gate_Keeper` Private), so probably shipped; not checked in game. `TempScriptPlacement` has no script.

### Watercaves (PC)
Small level; voice slots and pak recordings match exactly (78 = 78). Same method as BNW/Waterhole (a throwaway script combined
orphan/used tracing, VO order mapping and actor positions; not kept).
- **Unused recorded voice lines:** Moto Moto `Missed_Peppers_1..5` = WG_WC_MissPepperChain1..5_MOTO (his reactions to breaking a pepper
  chain). Nothing plays them; the pepper goal's script `Activator_Pepper_Endgame.ai` only plays `Beat_Croc_Reminder` / `Peppers_End_Win`.
  `Pepper_Reminder` is an unused second slot holding the same Beat10Crocs_Reminder recording.
- The pepper goal's recordings are named Beat10Crocs; that matches the shipped goal (you defeat crocs to get the peppers), not cut.
- Dev placements: `Gloria Activator_debug` (-35, -15, -1198) and `beepbeep` (-156, -16, -1050), both running
  `ActivateGloriaHere_Underwater.ai` (debug "start Gloria here underwater" points). `Waypoints_WaterTunnelHippo(1..3)` sit in the
  `Save Points` set with no script.
- Text: all used except `Load_Level_Name` "Wooing_Gloria" and `Load_Name_Waterhole` "Waterhole" (raw level names, replaced by
  "Enter The Watering Hole?" on the exit back to Wooing Gloria).
- Other unused: generic `Geyser`, `MotoLook` (alex_grab_lemur_01.wav), the usual player-include sounds, and 10 HUD frame sprites/models
  (`UI_Frame_*_BLK/GRN/YEL`).
- Placed self-running actors (clams `Clam_Gator1..5` on Clam.ai, ambient fish, monkeys, coins, plants, hint triggers, the two exits
  `Level_Transition_Waterhole` and `Level_transition` at the tunnel end) are presumably shipped; not checked in game.
- Nothing relates to "Swimming Hole".

### Gloria bubble-shot ammo (cut limited ammo + refill bubbles; user-flagged, confirmed)
In the final game Gloria's bubble shot is unlimited. Left over: `Includes/Player_Gloria/scripts/Gloria_AirBubble.ai` + actor
`Gloria_AirBubble` (`AirBubble.mdl`), in IslandFever, Prepare2Launch, Waterhole, Watercaves and Wooing_Gloria (PC). On touch it does
`FIND-VAR "swimming bubbleshot ammo"` += 3, capped at `"swimming bubbleshot ammo max"`, and plays `Gloria_Water_AirBubblePop`
(`Player_Gloria/sounds/balloon_pop_04.wav`). Those two variable names exist in no other script on any PC level, so the swim code no
longer has an ammo counter or a meter, and the refill has nothing to fill. The actor sits at the template spot near the origin and
no script spawns it (checked Waterhole, Watercaves, Wooing_Gloria). `Generic_NoAmmo` (Boost_None.wav) is a generic player-include
sound present in every level, not Gloria-specific.

### Wooing Gloria (PC; `tools/costumes/level_unused.py`)
Voice: 236 slots vs 232 recordings. The order mapping holds through slot 154; four `Rumble:` slots (155..158) have no recording and
shift the rest. All unused lines below are in the aligned part.
- **Cut goal "Smash Gophers"** (`Goal_SmashGophers`): goal text with no script, no assets (no "gopher" anywhere else in the level or
  in global), and no global goal (`GL_WG_Goal(1..6)`: Diving, PumpSprayer, WaterGarden, JuicyJuicy, Bowling, Photos).
- **An earlier dive-naming/scoring system:** unused texts and sprites for real dive names (`Gainer`, `Inward`, `Pike`, `Cannonball`,
  `Backflop`, `Bellyflop`, `Bounce`, `Jump`, `Dive`, `1/2`, "Back Flip", "Front Flip", `xx flip`/`xx twist`) and judging
  ("Nice Bounce!", "Too Early!", "Late Release!", "Perfect!", "Splash Size:", "Standings", `Strike pose 2`; sprites `Gainer`, `Inward`,
  `Pike`, `Cannonball`, `Bounce`, `1/2`, `Nice Bounce`, `Too Early!`, `ScoresheetBackground`, `DEBUG NUMBER SPRITE 1..4`). The
  shipped dive game uses the Flips/Twists/Height/Entry scorecard and joke pose names ("Chillin'", "Kung Fu!", ...).
- **Photoshoot (Moto Moto posing):** Moto's lines for two unused pose spots, **Cliff** (`MotoVOCliff1..4` = WG_Photoshoot_Cliff1..4_MOTO)
  and **Lounge A** (`MotoVOLoungeA1..4`). Bar, HotTub A/B/C and Lounge B are used. The Cliff recordings are reused in Waterhole as
  `Moto_Random_Pickup`. Also unused: Melman photoshoot intro lines 1, 3, 5, 7, 8 and hints 3, 4, 8 (the intro is now the
  `WG_HippoResort` 5.1 cutscene); girl-hippo responses GirlResponse2_HIPPO2 and GirlResponse1_HIPPO3 (other responses play through
  `GirlHippoGen*` slots); Moto "moving on" lines 1, 2, 8.
- Bowling: `Gloria_PostWin4` (WG_Bowling_PostWin4_GLORIA) and `Bowling_Skipped` (WG_Bowling_Intro_Skipped_HIPPO2) unused.
- Juicy Juicy copy inside WG: the multiplayer menu pages (1..4 players, options, instructions, end game) are unused here (the story
  version only uses start/quit/difficulty). Also `Collect_Fruit_Fifteen` "Collect 15 Fruits" unused (rounds use 7/10/12; `Round One`
  unused), "You Win"/"You Lost"/"Destroyed Fruit" texts and sprites unused.
- Raw-name leftovers replaced by prompts: `Load_Name_Waterhole`, `Load_Name_Ravenous`, `Enter_the`, `Bowl`/`Bowling`/`Goal_Bowl`/
  `Prompt_Bowl`, `Diving`/`Prompt_Dive`, `Photographed`. Wii-only motion prompts (expected on PC).
- **Unused mesh section under the level** (user-spotted; located from per-mesh `igAABox`es): X -10..31, Y -8..7, Z 26..94, below the
  main level (floor here about Y 12-15, 144 mesh boxes above it). It is a small grassy patch: ground `WG_Sec2_Ground_grass_dirt_DUP`
  (42 x 68 units), a quiver tree (`QuiverBark_DUP`, `QuiverBranch`, `QuiverLeafAB/D_ASHLI`), palm plants (`PalmPlantA1_ASHLI` x3) and
  `Tfb_GrassA`. The same meshes are used at level height elsewhere (Sec2 ground at Y 15.3). No actor is placed down there
  (only `Boulder_chunk1` at (-5.6, 0.6, 15.4), just outside its edge). Looks like a dropped or moved copy of a Section 2 patch.
  WG's far section at X ~970..1030 is the **Juicy Juicy arena** (user's recollection, confirmed): the 35 actors there are the
  hungry-hippos game (`Hungry_Hippo_Start_Menu_Master`, `Eunice (Hippo1)`, `Violet (Hippo2)`, `Motto (Hippo3)`, `Master (Gloria)`,
  `fruit stacker`, `Veggie`, Hippo Spectators, cutscene dummies). The standalone `HungryHippo` minigame level uses the same coordinates
  (mesh X -1..1054), and 35 of its 40 positioned actors sit at identical positions. Same pattern as the P2L halves: one arena, played
  inside WG for the story goal and also built as its own level for the minigame menu. That is why WG carries the unused multiplayer
  menu strings.
- Actors not named anywhere (placed, may still self-run): `SplashTester` (42, 3.5, -36), `TEMP BOARD PLACEMENT FROG` (0, 28, 0),
  `Cine_HippoResortIntro` (set `Cines`), `HippoHatMoto` prop, `Reset_AfterCrocWrestling`, `Diving_BoardLocation`.

### Fix the Plane (PC)
- Voice: the order mapping does NOT hold here (271 slots vs 266 recordings, names diverge from slot ~17), so only slot names are
  reported. Unused voice slots: Crushing Ball (rhino garbage ball) Skipper `Skipper_hint_1`, `_2`, `_Barrier`, `_Next` and
  `Skipper_Lose_1..5` (set `Skipper_Hints`); Card Match `Mason_Outro`, `Outro_Marty`; `Private_ComeBackSoon`; `Rumble`.
- Text/sprites: `Copter_Landing_Hard`, `Copter_Landing_WrongTarget` (test-pilot lander feedback), `TestPilot`, `Punch`, `Enter Plane`,
  `Total Collected` + Garbage Ball goal sprites `Goal_Sprite_IBeam` / `Goal_Sprite_Metal` / `Job_Done`, Card Match `Card Stack _AI`,
  `Card Stack_player`, `Matchup_player`, `cardMatch_menu_title_setTeam` / `endGame` (team-select page), `Debug_Sprite(2)`/`Debug_String(2)`.
- Sounds: `Lander_Engine` (thrust.wav), `Lander_Success` (yes.wav), `CS_RocketIntro` (FP_RocketLaunch.wav), `Card_Woosh`, `Hurt_player`,
  `Thunk`.
- Actors: `TempScriptPlacement`, a third `Level Transition`; the three `Sign_*` boards are placed (probably shipped).

### Fix the Plane slot machine (`Slot_Machine_Controller_3.ai`, PC) - static reading + LIVE TESTS (recomp, Dec 2026)
**Live tests** (native recomp, direct boot into FixThePlane, Lua driver teleports to the machine, writes the coin count and presses
A; logs each `OpCheckValue`'s live cached LHS and every reel stop's roll, table and score; scratch driver, not kept):
- Confirmed: `<= 8` forces every reel to 2 (monkey face, "Triple Match", +10). A pull costs nothing (17 + double 5 = 22). Each reel
  reads the coin count **live, every frame while it creeps to a stop**, so changing coins mid-spin changes the later reels' table.
- Confirmed: 40 pulls at 17 coins: left reel scores 1/2/4/5/6/7 only, never 3 (its 9-45 table has no 113/114 window); doubles 9,
  durians 11, one triple, no jackpot. **No jackpot at 9-45 holds for the real count.**
- Confirmed: the machine reads `Level_CoinCount` (0x1D2) through the reference live. Re-pointing the `Level_CoinCount`
  ScriptReference target (+0x24) mid-spin from FTP's counter (17) to `04_Waterhole_Coin_Collected` set to 130 made every reel use
  the `> 118` table: 3-3-3, Super Jackpot, while FTP's own counter still read 17. So **whatever counter the reference points at
  decides the band**, not the FTP count.
- Not a cause: a float-tagged count (type pointer at ValueInfo +0x20; int 8006F71C, float 8006F6E4). `OpCheckValue` compares
  type-aware, float 17.0 still uses the 9-45 tables.
- HUD vs machine: the HUD shows its own `money remembered` copy and counts up to the real value when it notices a change, so the
  number on screen can lag. The machine never uses the HUD.
**The speedrun** (PC AMAC run speedrun.com/run zq5lnnxz, YouTube sQcjWNrdaXs; runner Hazel): first visit as Gloria, one pull at
about 7 coins -> monkey-face triple (score 2, the `<= 8` rule); "Play again? No"; leaves into the Dam Busters load, pauses, returns
to the map, re-enters FTP as Alex, one pull -> hula-girl 3-3-3, Super Jackpot; HUD shows 17 and counts up to 387. With FTP's
counter at 17 the left reel cannot make 3, so at that pull `Level_CoinCount` must have resolved to a counter above 118. The runner
had exactly 122 coins in Waterhole, and per Hazel the jackpot needs 120+ (stuck at 119 a few times).
**Evidence the machine read Waterhole's 122:** Hazel's HUD after the jackpot reads 17 -> 23 -> 102 -> 125 within about a second,
then climbs +1-2 per step (127, 128, 129, 131 ...). The fast part is the HUD rolling from its stale remembered 17 up to the real
counter; the slow part matches the payout rate measured live (120-coin jackpot: +10 per 2 s to 236, one +154 jump to 390, about
+270 automatic, 414 = +294 after walking over the rest). So the real count at payout start was about 122-125 (Waterhole's 122).
Hazel finished the payout at exactly 403: 403 - 122 = +281, in line with the +294 measured; from FTP's 17 it would need +386. Leading theory: some load path (map
cursor over Waterhole, map return, or the Dam Busters load from inside FTP) leaves `Level_CoinCount` pointing at Waterhole's
counter while the HUD keeps FTP's 17. Not yet reproduced through the real menus.
**Pointer log, real menus (100% speedrun.com save, log-only probe):**
- Picking a level points `Level_CoinCount` at that level's counter and zeroes it, so the counter is this visit's count; the saved
  total comes back on leaving.
- The map and the title screen clear the pointer (nil); loading the save points it at the last level saved (Dam Busters).
- Title -> Dam Busters, Map -> Waterhole -> Map -> Penguins -> Map -> FTP: always the right counter.
- Inside FTP, starting the Dam Busters exit switched the pointer to 12_DamBusters (0) while still in FTP.
- Re-entering FTP after the Dam Busters exit (user's play) pointed it back at FTP's own counter, so no stale pointer there either.
- Still to check: other route orders; slot checks in a menu-loaded FTP (the probe's slot lookup failed, 0/4); the 100%
  save has probably already won the jackpot (save flag ext 0x303 removes the machine).
How the pointer is set: global "Change Level" clears the `Level_CoinCount` ReferenceStack, then picks `CoinCollectedVals[i]` by the
loaded level's filename (FTP = 5 `06_PlaneRepair_Coin_Collected`, Waterhole = 3, Dam Busters = 11); a direct `startLevel` boot uses
`DEBUG_BuildAndLaunchCoinCounts`. The Map and DutyFree take an early exit before that block.
`Level_CoinCount` is the per-level count (paired with 0x1F8 `Level_CoincountMax`), not overall money. FTP has only 8 placed coins,
so the first pull in a normal or speedrun route is always at 8 or fewer coins.
- Pull (accept) starts all three reels; they spin +5 deg/tick for about 4 s (`Time` = timer + 1 + 3), then stop one at a time,
  0.5 s apart. A stopping reel creeps +3 deg/tick until its roll hits a face window, which gives the symbol. 8 faces at 45 deg:
  23/24 = 1, 68-70 = 2, 113/114 = 3 (jackpot), 158/159 = 4 (durian), -158/-159 = 5, -113/-114 = 2, -68/-69 = 6, -23/-24 = 7.
- The window table used depends on **coin count when the reel stops** (siblings `IF coins <= 8` / `> 118` / `<= 45`, else default):
  - **coins <= 8:** windows 66-68 and -113..-111 only, so every reel lands on 2: **guaranteed triple, payout 10** (pity rule).
  - **coins >= 119 (> 118):** window 111-115 only, so every reel lands on 3: **guaranteed Super Jackpot.** Confirmed live:
    119 and 120 each gave 3-3-3 on the first pull (all reels `> 118` table, stops at 111/112); 118 uses the default table
    (double, then no win). Hazel recalls needing 120 and getting stuck at 119; on PC retail 119 is enough, so a "119" that failed
    was probably 118 or less in the counter the machine actually read.
  - coins 9-45: the left reel's table has no 3, so **no jackpot possible** (confirmed live, 40 pulls); durian about 30%.
  - coins 46-118: full table; jackpot about 0.06% per pull (by simulation, assuming uniform reel position). After **35 pulls**
    (`Number of Spins`, reset on level load) the right reel's table drops the durian.
- Faces of width 2 can be skipped by the 3-degree creep depending on roll mod 3, so the normal odds are lopsided: symbols 1 and 2
  about 25% each, 5 about 16%, 3/4/6/7 about 8% each. By band (sim): 9-45 = 30% durian, 3.8% triple, 34% double; 46-118 = 23% durian,
  0.06% jackpot, 3.8% triple, 37% double (16% durian / 40% double after 35 pulls).
- Payouts: any durian = "Bad Durian" (Auto Lose, no payout); two matching = `Payout` 5 ("Double Match"); three matching = 10
  ("Triple Match"); three 3s = "Super Jackpot": `Machine Broken`, releases the uncollected `Lander_Coin_B_*` / `ZCoin_Special_B_*`
  coins plus `Coin_Slot_Jackpot_S_0/S_1/B_1/B_3/G_0`, sets Game Achievement 29 and save flag ext 0x303 (the machine is removed on
  later visits), saves the game.
- Not found in this script: where the pull's coin cost is taken (`Coin Difference from Start` is only a local counter).
  The `<= 8` and `>= 119` checks therefore apply to whatever the total is after any cost.
- Dialogue: Mason's lines cycle through 7 variants each for no match / double / triple / return; first durian gets
  `First_Time_Durian`.
- **Consistent methods:** `<= 8` = guaranteed triple (+10). Guaranteed Super Jackpot needs the counter the machine reads to be
  119 or more (tested); with FTP's own counter that is impossible on a normal route (8 placed coins),
  so a first-try jackpot needs `Level_CoinCount` resolving to another level's high counter (see the speedrun note above).

### Method and shared notes for Dr Melman, Volcano Rave, Dam Busters, Penguins, Penguins 2 (PC, 2026-12-20)
- `tools/costumes/level_unused.py` per level. It now **skips rumble slots** (controller-vibration SoundInfos have no recording) when
  pairing voice slots with ENGLISH.pak recordings. With that, all five levels map exactly: Melman 47 = 47, Volcano 97 - 1 rumble = 96,
  Dam 118 - 9 = 109, Penguins 142 - 4 = 138, Penguins 2 80 - 2 = 78. Checked by speaker suffix (`_Skipper` slot = `_SKIPPER` take).
  Wooing Gloria's "four `Rumble:` slots shift the rest" was the same thing. Fix the Plane has a `Rumble` slot too, so its "mapping
  does not hold" may now be fixable (not redone).
- Text: ENGLISH.pak strings follow StringInfo address order, except runtime-filled ones (numbers, timers) that have no text.
- **A third category besides used/unused: scripted lines whose audio was never built.** The pak entry exists but its
  `_streamArchiveHash` is 0 and no PC archive holds the clip (all 47 .arc listings indexed). PS3's archives lack them too. Scripts
  still call these slots, so the line is presumably silent in game (not tested). Listed per level below as "no audio built".
- Template actors present in every level (Attention Getter, Edge Climber, hurt 101/102, `viewportSettings_*`, `_SaveInfoManager`,
  `Cam_SideToSide`, HUD frame sprites `UI_Frame_*`, generic `Prompt_*` texts, generic player sounds) are left out below.

### Dr Melman (PC)
- **Unused recorded voice lines (Julien):** `Win_1..5` = WH_DrMelman_Cured1..5_JULIEN (per-cure lines; only `Win_outro` = Win1 and the
  7 `Lose_*` lines play); `Red_Potion_8` = Mid_GetRed8 (0..7 play).
- **No audio built:** `Out_of_Red_Potion` = Mid_OutOfRed (also unused), `Patient_Six_intro` = Mid_CloserView (scripted).
- Unused sounds: `Pour_Super Purple` (TC_WH_DrMelman_PourSplash_1; the other `Pour_*` play), `Win` DR-Win.wav, `Lose` DR-Lose.wav.
- Text: `Illness: None` and `Butterflys` have no text. `Load_Name_Waterhole` "Waterhole" (raw level name). Patient names
  `Albert`..`Squiggy` = "Patient One".."Patient Fifteen", `ZSixteen` = "Patient Unknown"; story mode ends after 4 cures (`Game Level`
  4, `Win_outro`), then "Cure More Patients?" continues; the higher names are probably reached there (inference, intros run up to
  Patient Eleven; not checked in game).
- Party-mode copy inside the story level, like Wooing Gloria's Juicy Juicy: the `drMelman_menu_*` pages (players, options, team,
  instructions, end game) are unused in story. The menu code uses its own variables named `Card Match AI Difficulty` / `Card Match
  Players`, so the clinic menu was probably copied from the Monkey Match (Card Match) menu.
- Sprite `Girraffe` (model `Giraffe_Waterhole.mdl`) unused. Actors: `Game_Boundaries` (724, -10, -38), `_temp_MonkeySpawner`.

### Volcano Rave (PC)
- **RESTORED 2026-12-22** as the shop item "Volcano Rave Bonus Song 4", with its own note chart and the 101st monkey Pietro (`tools/content/build_rave.py`).
- **Cut song "Samba De Amigos"** (`Rave_SongTitle_Samba`, in a set literally named `Rave Song Titles_UNUSED`). Its music
  `RaveMus_SambaDeJaniero` (SambaDeJaniero.ogg) ships complete in VolcanoRave.arc: **1:44, stereo Vorbis 44.1 kHz** (1.6 MB). None of the
  other five songs is stored there (only their fills), so this is the only full song in the level archive. It has no `Track_*`
  actor (chart/choreography): the six tracks are Angel, Dance Like An African, Iko Iko, Hule Lam, Shango, Tutorial. Its fill
  `RaveMus_SambaDeJaniero_Fill(1)` survived as the fill for Dance Like An African, Iko Iko and Hule Lam. Present on PS3
  (`sambadejaniero.snds`), Wii (`sambadejaniero_wii.snds`) and PS2 (by name in VOLCAN1). Extract with `mad2repack snd-extract`.
- **Unused recorded voice lines: 21 multiplayer win comments**: `Win_Alex_Comment(1..5)` = VR_MPWin1..5_ALEX,
  `Win_Julien_Comment(1..9)` = VR_MPWin1..9_JULIEN, `Win_Melman_Comment(1..7)` = VR_MPWin1..7_MELMAN. No script in the level (story or
  party mode, same file) names them. `Win_Moto_Comment(1..5)` reuse Moto's lose lines. `Croc_RoundBegin` is a second slot for the
  1stRoundBegins2_CROC take that the intro plays.
- **No audio built (tutorial):** the tutorial plays `TutorialVO_Moto` (8) and `TutorialVO_Melman` (5) by index, but only 3 of the 13
  takes exist (VR_Instructions2/7_MOTO, FollowInstructions8_MOTO). VR_Instructions1,3..6_MOTO and VR_FollowInstructions2..6_MELMAN have
  hash 0 and no clip on PC or PS3. The on-screen `Rave_Tut_*` text carries the tutorial.
- Multiplayer menu: only 1-2 players are offered. Unused: "3 Players", "4 Players", "Competitive", "Cooperative", "Team Madagascar",
  "Team New York", "Pick Type of Game", "Player 1 Pick Team", "End Game".
- Other text: `Rave_Tut_(5)` "Now try matching a few moves"; the `Feedback_Good(1..9)` "Nice!".."Unbelievable!" and `Feedback_Bad(1..3)`
  "Oops"/"Ouch"/"Whoops" popups (no script names them).
- Sounds: DJ turntable set `Turntable(1..7)` (spin-up, twitter, slide, scratch), `Turntable_Start(1..3)`, `Turntable_Fail(2,3)` (only
  `Turntable_Fail(1)` plays); `Pillar_Fall`; `Rave_RumbleBeat` is a rumble slot. Sprite `Rave_Arrow`.
- Actor `___TEMP_AccessControllMan` (-14.6, 0, 2.2).

### Dam Busters (PC)
Layout: X about -1400 = balloon section (Marty power-kicks durians), origin = the dam, X about +1450 = tourist village (Alex's plane).
- **Unused recorded voice line:** `Dodge_Granny_Hint(6)_notagain` = DB_Section3_SkipperHints6_SKIPPER.
- **No audio built (all scripted):** `Durian Powerup Ready(1..5)` = DB_Section2_Durian1..5_JULIEN; `tourist_yelp(1..8)` =
  DB_Section3_Scream1..6 (TOURIST1/2/5); `Dam_Smashed(1..8)` = GloriaHints5/6/6A..6F; `Dodge_Granny_Hint(3)`, `(4)`, `(4)a..e` =
  SkipperHints3/4/4A..4E; `Marty Hurt (2..5)` = General_GettingHurt_20..23_MARTY; `Bonus_Balloons` = L1_Kickball_BonusBalloon_JULIAN,
  which exists only in **IslandFever.arc** ("L1" = Level 1 = Island Fever, its Julien kickball).
- **Soccer minigame inside the level:** Dam carries the `GameElement_SoccerBall` include (Marty's power kick uses it) plus the whole
  Soccer match: `Soccer Master NEW GOALIES.ai`, goals, goalies, ball, scorekeeper, `GOAL_fanfare`, player switcher, `Soccer_NPC`,
  `UI_Soccer_Master`, pick-player UI (`golf_pickPlayer*` texts "Pick Golfer 1".., `UI_SoccerHead_*` sprites), control-help sprites/texts
  (Bend Shot, Steal, Tackle, Sprint, Shoot, Jump (Avoid Tackle)), `soccer_menu_endGame`, `viewportSettings_Soccer_*`, and rumble slots
  "ball stolen from me" / "slide tackle" (unused). Compared with `Soccer.bld`: 36 of its 123 positioned actors sit at identical spots in
  Dam, and the field group (Goal_1/2, goalies, ball, Soccer Master, ...) has the same X/Z but about 3 units lower, under the dam
  section. Only the soccer scripts reference these. `TEMP___ActivateSoccer`, `TEMP___AwardsPodium`, `TEMP___ActivatePodium(1)`,
  `TEMP_player_number` sit at (1492-1494, -10, 94) in both levels, below the village ground. `ActivateSoccer.ai` comes from
  `Levels/Mad_LEVEL1/` (Island Fever). Looks like Soccer's prefab copied in for the power-kick code; not checked in game.
  (Side note: Soccer.bld itself carries Wooing Gloria's diving actors: `Diving_*`, `SplashTester`, `TEMP BOARD PLACEMENT FROG`.)
- Durians `Durian_ProxMine` / `Durian_Roller` (near the origin) are unreferenced, but they are part of the generic
  `GameElement_Durian` include (also in BraveNewWild, RitesOfPassage, Minigame_HotDurian), not Dam-specific.
- Other: sound `WIN` = DB_Win_TEMP.wav (placeholder win jingle), `banana_peel_launch` (set `plane`), `Not_Unlocked` (TC_Not_Enough_Loot),
  `marty_kick`, `Goalie Throw`, `Boo`; sprites `Plane_Health_Icon`, `Damage_Container`, `Target Balloon Sprite` (Balloon_Jungle.mdl),
  `Locked` (padlock.mdl), `TEST`. Dev markers `_Find_me_Balloons` (-1293, 18, -30), `_Find_me_Village` (1497, 0, -15) and
  `_Village_READ_ME` (an empty actor; the note itself is not in the file).

### Penguins (= Penguin Caper, `05_PenguinSafari`, PC)
Layout: jungle start at the origin (Y about 0) with a second jungle area 214 units below it (lizard trench war / candy game, X 0..70,
Z 0..100, Y -214), the gift shop interior at X 100..250, Z -600..-250, and the compound yard + fishing house at X 1000..1200, Y -214.
- **Unused recorded voice lines:** `GiftShopIntro_3..7` = PS_CrocCageOpened2..6 (Skipper/Private exchange after the croc cage opens;
  slots 1-2 play); `Fish_MidCS_3_BigGuy` = FishingGame_Midcutscene3_BIGGUY; `Skipper_GetItems` / `Skipper_NowGetTheseItems` =
  Midgame_NowGetTheseItems; `Skipper_Orders` = Midgame_EveryoneFollowsOrders; `Fish_OpenCS_8_Skipper` (local FishingGame_Intro8).
- **No audio built:** fishing intro lines `Fish_OpenCS_1`, `_3..7` (there is no slot 2) and `Fish_MidCS_5` (the 5.1 cutscene stream
  replaced them); Private's hit grunts `Hit01..06` = PS_PrivateHit1..5,7 (also silent in Penguins 2); `Tourist_Hit_02..06` = Dam Busters'
  DB_Section3_Scream takes (also unbuilt there); `PostCandyGameKawalski` = PS_PenguinMortar_Midgame_Yessir_KOWALSKI (named after the
  mortar game, but no archive has the clip, Penguins 2's included). **Guard lines** `Guard Scream01..05`, `Tourist_Hit_01`, `Guard01 Hey`/`What The?`, `Guard02 Real?`/`Come Back`,
  `Guard01 Where?` = 1stGuardEncounter2..9 / CrocOutOfCage3..6: unbuilt here, but 8 of them ship in **penguins2.arc**.
- Text (checked against the raw pak order; the one text-less name is `Lures_Left`): `GameOver_Text1..3` "Good Job, Private!" /
  "Press BACK to" / "return to Menu" and `PlayTest_End01/02` "Congratulations!" / `Press the "Back" Button` (end screens for a
  standalone/playtest build; BACK is the 360 button); `Level Load String` "penguins2" (unused); `Level Load String_PM`
  "penguinmortar" is only named in the level control's save-restore loop at index 6, i.e. when loading save point 7 or higher,
  which are Penguins 2's numbers (see the split). Old goal names `PPBall_Goal` "Give the Guides Some Candy" (PPBall = the candy launcher's internal name), `Throw Rocks In Box` "Free
  the Gator", `Scare_The_Guards`, `Steal Some/More Tools` "Steal Some/More Stuff", `Clean Out the Store`; objective texts also present in
  Penguins 2 (`Clear_the_Path`, `Enter/Exit_the_Gift_Shop`, `Find a Way In/Up`, `Get To The Platform`); `Find a Way Out` = "Testing".
- **Cut beehive** (both levels): `Beehive_Get` "Grab Beehive", sprite `BeeCountdown` in `Penguin_UI` and timer text `Bee_CountdownTimer`
  (no script); Penguins 2 adds "Get The Beehive" (no text), "Buzz the Guards" and sound `Bee_Spawn` (waspAttack.wav).
- Sounds: lizard `Lizard_Hiss01..03`, `Lizard_Suprise01..03`; `CandySplat03..05`; `Fish_DogChew2`; `Teeth(GS)`.
- Actors: `CS_PostCandy` (1102, -212, -4) beside `BetweenStart` (see split); `TWBlocker(1)`, `TWPTarget` (trench war); `Candy04`,
  `HealthPowerup01..03`, `ResetPoint_Pit` in the Y -214 jungle; gift-shop `CashRegister`, `GS_Bag`; `SafariHat`/`SafariPith`; croc-include
  templates (`Crocodile Land/Water Start`, spewables `Croc_Cabbage`, `Croc_Shoe`); `TEMP GUIDE` (-7, 102, 12). Some coins in set `Coins`
  are unnamed by scripts but placed (probably live).

### Penguins 2 (= Penguin Getaway, `17_PenguinGetaway`, PC)
Layout: compound yard at X 1000..1200, Y -214 (same space as Penguins 1), garage/mortar area at X -400..-150, Z 50..300, truck
platform near the origin.
- Unused slots whose takes play nowhere in this level: `OPENNING_CUTSCENE` = PS_Opening_Intro.wav, `FISHING_GAME_ENTRANCE` =
  PS_FishingGame.wav, `ScareTourists_Intro` = PS_ScareTourists_Intro.wav, `Intro_SodaToss` = PS_SodaLobbing_Intro.wav: **mono
  PCM 44.1 kHz versions of the Penguins cutscene audio, built into penguins2.arc** (Opening 32.0 s, same length as Penguins 1's
  6-channel `_5point1` Vorbis; Fishing Game 50.0 s, Scare Tourists 13.8 s, Soda Lobbing 40.5 s). Penguins 1 plays the `_5point1`
  versions; this level plays only the SodaLobbing/Outro 5.1 streams. Also Skipper's lizard lines `Guidance01_Lizards`, `Rebuke`, `Rebuke01/02_Lizard` = Guidance_Lizards1..4,
  and Penguins 1's guard set `BeOnLookout`, `Crok Out01/02`, `Caughtya(2/3/7/8/9)`, `Guard Scream01..05` (several takes are used here
  by the mortar game's `Badguy*_Hit*` slots).
- Text (raw pak order checked; text-less: `Bee_CountdownTimer`, `Number`, `slash`, `Get The Beehive`): `PlayTest_End01/02`
  "Congratulations!" / `Press the "Back" Button` (same playtest end screen as Penguins 1); `Level Load String` "JeepChase";
  `Meet Skipper At The Jeep` "Follow Skipper"; `PM_BigBomb_Button` "] Durian" (a durian bomb next to `PM_SmallBomb_Button` "[ Soda"),
  `PM_Goal2` "Can The Guard!"; the Penguins 1 objective texts above; `PPBall_Goal` "Scare the Guides"; `Toss the Bone`, `Toss the
  Private`, `Get the Items`, `Get Past the Big Guard`, `Buzz the Guards`, `Thrower_Launch/Spinning`; `Find a Way Out` = "Testing".
- Actors: `Cutscene_Intro3` (-199, 0, 197), `Catwalk_CameraAdjustment`, `TEMP`, `TEMP GENERIC`, `TEMP_Rock`, `TEMP PENGUIN` (runs
  Penguins 1's `Rock_Pick-Up.ai`), `Temp_ScriptPlacement`; `PM_Private` runs a script named `tempdelete.ai`.

### Were Penguins and Penguins 2 one level? (2026-12-20)
**Very likely yes**, split late, with the mortar game coming from a third prototype folder. Evidence:
- **Same world space.** The compound yard is at X 1000..1200, Y -214 in both. 142 mesh boxes are identical by name and box (most of
  the rest differ by numbered material names, e.g. `CorragatedMetal5` vs `6`, so the yard was re-exported per level). Penguins 2 also
  keeps 2 tree billboards from Penguins 1's Y -214 jungle, and the ground piece `TFB_ASHLI` (X -141..0, Z 0..128) from Penguins 1's
  Y 0 start jungle, at the same coordinates. Same-position actors include the penguin hats and
  `A_Penguin_HEALTH_CONTROLLER` at (22..26, -214, 75..78), in Penguins 1's underground jungle, where Penguins 2 also puts its
  `Activator LEVEL CONTROL` and `TEMP PENGUIN`.
- **The handoff point.** `BetweenStart` is at (1120, -214, -3) in both. In Penguins 1 it is a member of `StartPositions` (with
  `Openning_Start_Position`, `PreTruckStart`, `InTheTruckStart`, `ResetPoint_Pit`, `GiftShopStartPosition`, `CompoundBYStartPosition`),
  but no restore branch names it (one stray `set value` opcode near `PS_GiftShopEndCSProps.ai` holds it as a position). In Penguins 2 it
  is the only `StartPositions` member, and `A_LEVEL_CONTROL_Penguins2.ai` spawns the player there, next to `Between_Guide01/02`, `Between_BigGuide`, `Between_Spike`,
  `Between_Barrier`. Penguins 1's unused `CS_PostCandy` cutscene actor is 18 units away.
- **Continuous save points.** Penguins 1's scripts set `Save Point` 1, 2, 4, 5, 6 (no direct write of 3 found); Penguins 2 sets 7 on
  start and 8 at the mortar game entrance (`MortarGameEntrance.ai`), then 0 when the mortar game ends. Penguins 1's save-restore loop
  still has a branch for save point 7+: it points at `Level Load String_PM` "penguinmortar". So Penguins 1 was written to send a
  save at point 7 to a separate "penguinmortar" level, and Penguins 2 starts at exactly 7.
- **One goal list.** Global has a single list `GL_PS_Goal(01..11)`: Clear a Path, Defeat Lizards, Steal Some Stuff, Defend the Truck
  (internal `CandyGame`), Steal More Stuff, Fish for Even More Stuff, Free the Gator, Scare the Guides, Clean out Gift Shop, Find a Way
  In (`GetAroundGuide`), Soda the Guards (`SodaBombing` = the mortar game). Waterhole's goal `(09)_PengSafari` "Penguin Caper" covers
  both. Which level completes which goal was not traced.
- **Numbering.** `05_PenguinSafari` sits in the original story order. `17_PenguinGetaway` is in the late split-off block
  (`14_WaterCaves`, `15_DrMelman`, `16_MartyRace`, `17_PenguinGetaway`, `18_PrepareForLaunchPlane`), with Marty Race and the P2L Plane half.
  Only Penguin Safari has a load screen (`loadScreen_PenguinSafari`); there is none for Getaway or the P2L Plane.
- **Shared folders and cutscenes.** Both levels' scripts come from `Levels/Penguins/Scripts/` (63 in Penguins 1, 23 in Penguins 2,
  including `A_LEVEL_CONTROL_Penguins2.ai` and `Viewportsettings_Penguin2_*`). The fishing game came from `Levels/Fishing/` (23) and the
  mortar game from `Levels/PenguinMortar/` (19). Penguins 1 has both `"penguinmortar"` (save-restore branch) and an unused
  `"penguins2"` load string. Each level holds the penguin animation tracks for all five Penguins cutscenes (`Cutscenes/Penguins/...`), and
  Penguins 2 holds mono copies of Penguins 1's three intro cutscenes' audio in voice slots with the same names (`OPENNING_CUTSCENE`, ...).
- **Leftover audio and text.** Penguins 2 carries Penguins 1's guard/lizard voice sets. Penguins 1's guard lines were left unbuilt
  but ship in Penguins 2's archive. Penguins 1 has a PenguinMortar take (`PostCandyGameKawalski`). Each level carries the other's
  objective texts and the cut beehive. Both carry the same unused playtest end screen ("Congratulations! Press the Back Button");
  Penguins 1 also has "Good Job, Private! Press BACK to return to Menu".
- Build tool v1.07 already lists "Penguin Safari" and "Penguin Safari 2" separately, so the split predates that tool.
- Possible order (inference): one Penguins level whose story ran to save point 6 and then, at `BetweenStart`, handed over to a
  separate "penguinmortar" prototype level (save point 7). That second part was later rebuilt as Penguins 2 from a copy of the
  Penguins level, keeping the shared objects listed above and the save-point numbering.

### Mort's Adventure (`Morts_Adventure`, `11_MortsAdventures`, PC, 2026-12-20)
Same method as the section above (`level_unused.py` with the rumble fix, string order, hash-0 = no audio built).
- **Mort's own voice is not built.** All 22 voice slots (`MortJump1..7`, `MortOuch1..4`, `MortRoll1..9`, `MortDrowns`, `Mort_Flies`)
  point at `MA_General*_MORT` takes with `_streamArchiveHash` 0, and no archive holds them. The only copy of any of them is
  `ma_general11_mort` in Prepare2Launch.arc. The Wii and PS3 Mort archives have no `ma_general` name either (string search only).
  So the scripts call these lines in the shipped level, but no sound plays.
- `Mort_Flies` is also never called (a flying line, with no flying in the level).
- Unused sounds: `Croc Burp` (Belch.wav), `Lizard_Suprise01..03` (the Penguins lizard surprise sounds), `Mort_Jump_Sound2/3`
  (TC_MA_Mort_Jump_2/3; only jump sound 1 is played).
- Strings: 18 names, 18 texts, all used except `Try_Again` (TryAgainSprite) and the generic prompts. In-level goal texts: "Escape!",
  "Kick the Mushrooms", "Hit 2 Targets", "Get the Pepper". Prompts: "Press [ to Bounce", "Move onto Teeter-Totter to Use",
  "Press ] to Spin", "Press ] For Flippers".
- Global's pause-menu goal list for Mort (`GL_MA_Goal(1..3)`, read through `GoalLists`) is different: "Kick Mushrooms",
  "Survive the Honeycomb", "Win at Pinball". So pinball is a real Mort goal, not a golf course (correction to the build-tool section).
- Pinball is live: `Pinball_Game` / `Pinball2` / `a temp` sets at about (-175, -8, 148): `StartBall` (Pinball_Test.ai), three
  `Spinner`s, `_Pinball_Launcher`, `Paddle_Left/Right`, `PinBall_camera`, two `PinBall_Resetter`s. The set named `a temp` and the
  script `Pinball_Test.ai` are dev names on shipped objects.
- Other dev-named but placed and scripted (live): `TreeBridge_small1/2` run `testbridge.ai` / `testbridge2.ai`; `Jeep_Window_Unbroken`,
  `_Cracked` and `_Broken` (set `Jeep`, at (-39, 1.5, 43)) all run `Jeep_Window_Unbroken.ai`; `Roller_Trail` (Fading_mort.ai).
- 106 actors are named by no script, but almost all are placed actors that run their own scripts (crocs, teeter-totters with camera
  changers, floatables, ambience, 9 `Gold_Coin`s, `Anti_Jumper`, boosters). No actor is parked outside the level. Archive: 8 files,
  all referenced. Nothing here looks cut beyond the voice and the sounds above.

### Mini-Golf (`Golf_minigame` + 11 `golf_*` courses, `13_Minigolf`, PC, 2026-12-20)
- **Structure.** Each file holds one hole (one `Hole_Info_*` actor). The script sets `Current_Hole` = hole-info value - 100 and
  names the hole from `Golf_Name_Hole_01..12`: 01 Juju Tikis, 02 Down Hill (3holes), 03 Bag Check, 04 Craters, 05 Thatch
  (crossedpaths), 06 Foosa Ball, 07 Hippo Panic (ravenousRhinos), 08 Junkyard, 09 The Maze, 10 Mounds (lovelylumps), 11 Cake,
  12 Bullseye (targetTree). A round is 9 holes, plus up to 3 more gated by three values the dump leaves unresolved
  (`EXTERNAL 0xE4/E5/E6`; the menu has "Play Bonus Holes" On/Off). Not tied here to the `Hole_4/5/6` shop variables.
- **Enchanted Tikis is not cut: it is `Golf_minigame`.** Its only hole actor is `Hole_Info_enchantedTikis`. It has
  `tiki_breath_1..4_enchantedTikis` and `ball_bird_*_enchantedTikis` (scripted), `viewportSettings_enchantedTikis_*` and
  `viewportSettings_tiki_*`, and `Golf_Name_Hole_01` = "Juju Tikis" (global `levelname_golf_enchantedtikis` = "Juju Tikis" too).
  Golf_minigame also carries the intro and menus (6 more voice slots: `Golf_Instructions_*`, 64 strings against 35 on the other courses).
  Only the standalone `filename_/levelname_/loadScreen_golf_enchantedtikis` entries and PS2 `GOLF_07` are orphaned.
- `golf_pinball` is only a name: `filename_`/`levelname_golf_pinball` (the level name is untranslated, "golf_pinball") and
  `loadScreen_golf_pinball(_169)` sprite entries, with no load-screen image (Enchanted Tikis has its pngs), no hole name in the
  12-hole list, and no file on any platform.
- **Unused commentary, same on all 12 files** (80 Julien slots = 80 recordings, all built):
  - `general_comment_01..08` (MG_GeneralComments1..8): set `sound_set_general_comments`, never played.
  - `after_3/6/9_holes_01..03` (MG_AfterHoleThree/Six/Nine 1..3): the standings screen after holes 3, 6 and 9 exists (multiplayer
    only), and shadow sets for them are declared, but only the in-hole sets (par, birdie, ...) are ever filled and played.
  - `summary_AND...`: a joining word slot ("... and ...") wired to a copy of MG_MotoInSecond1. The pak holds that take twice.
- Wiring oddities (used slots): `summary_3rd_melman_02` plays MelmanInThird1 again (pak has it twice; no MelmanInThird2 exists in any
  archive). `summary_3rd_julian_01/02` play MotoInThird1/2 (slot names only, with no other Julien-as-golfer trace).
- Unused on every file: `golfball_testing` (set `DEBUG`), `invisible_dude` (set **`NOT YET IMPLEMENTED`**), `limbo`, `cupcam`,
  `additional_pause_menu_item`; sounds `ball_hits_wall`, `rebound` (golfball_hit.wav); strings `prompt_wii_hit_ball` /
  `prompt_wii_start_swing` (PC uses the non-Wii pair). `DEBUG_extra_balls` is in every file (see the shop section).
- Golf_minigame only: `___TEMP_AccessControllMan`, `test_activate_pickPlayerUI`, `tiki_head_small_1..4` and `tiki_pot` (placed
  around the tiki pot, unscripted), sound `Game_begins_flourish`, string `Players`.
- Per-course "unused" actors (conveyors, hippos, foosa rods, pools, candles, teleporters, `Hole_Info_*`) are placed and run their own
  scripts. Live, not cut. `Hole87_Goal` (fieldgoal_goal.wav) sits in every file but only Foosa Ball plays it; the "87" is unexplained.
- Layout: each hole sits at its own offset (e.g. Juju Tikis at the origin, Down Hill around X 180..280, Craters X 320..450, Hippo Panic
  X -400..-270, Cake Z -320..-280). No scenery mesh is shared between any two files. Some footprints overlap, so they were not laid
  out as one shared map. Archives: every clip is referenced.

### Idol Minds "Madagascar 2: Batch Build Interface" v1.07 screenshots (`~/Downloads/madagascar2_build_tool/`)
VB6 tool (`Mad2_BBI.vbp`) that rewrites `startLevel =` in `C:\TFB\Content\Streams\Ps2\alchemy.xml` and batch-builds levels, so it is the
PS2 port's build tool (Idol Minds did the PS2 version). Mapping of its checkboxes to shipped files:
- Island Fever = IslandFever, Soccer = Soccer, **Swimming Hole = no file or string on any platform** (see below).
- Prepare To Launch (- Plane), Brave New Wild, Fix The Plane, Jeep Chase (= ConvoyChase/JeepCh1), Morts Adventure, Rites of Passage,
  Wooing Gloria, Volcano Rave, Dam Busters, Map, DutyFree, Title, Global, Animal Chess: as named.
- Water Hole row: Marty Race, Dr Melman, Diving (= `filename_diving`, the Minigame_Diving level; PS2 `MINIGDIV` = `Minigame_Diving_coalesce`).
- Monkey Match = Card_Match_Game (its title text is "Monkey Match"). Penguin Safari / Penguin Safari 2 = penguins / penguins2
  (global calls the second `PenguinGetaway`). Musical Chairs = RoP_MusicalChairs, Hot Durian = Minigame_HotDurian,
  Juicy Juicy = HungryHippo ("Juicy Juicy!", `GL_WG_Goal(4)_JuicyJuicy`). Test Collision: a test level, not shipped
  (global also lists `99_PlayerTestMesh`).
- Not in the tool: Watercaves, the 4 DivingLocation_* levels + location menu, Credits, MultiplayerTourneyFinish, Golf_minigame,
  golf_pinball. So the tool predates those (or they were built another way).
- **Mini Golf: Enchanted Tikis** is in the tool. No platform ships a file named `golf_enchantedtikis`, but the course itself ships as
  `Golf_minigame` (hole 1, "Juju Tikis"; see the Mini-Golf section). Global still has `filename_/levelname_/
  loadScreen_golf_enchantedtikis` and the load-screen images `loadscreen_golf_enchantedTikis(_169).png`. `filename_golf_pinball` is a
  name-only Pinball course. (`GL_MA_Goal(3)_Pinball` is Mort's Adventure's pinball goal, not golf.) On PS2, `LEVEL_13/GOLF_07` sits alphabetically between crossedpaths and foosaBall
  (the Enchanted Tikis slot): `GOLF_07.BLD` is an 8 KB stub (lights only, Sep 2008) and `GOLF_07.ARC` (Jun 2008) holds the 78 English
  Julien mini-golf lines at 44.1 kHz (shipped golf ARCs have the same takes at 16 kHz).
- Swimming Hole, best guess: a standalone Gloria swimming minigame split from Island Fever, like Soccer was. In IslandFever:
  `Gloria Swimming Minigame Start Location` (unreferenced), lily pads `Lily_Pad(1..9)`/`LilyPad_main(1..5)` with
  `Mad_LEVEL1/scripts/mgswim_lilypad.ai` + `mgSwim_bump.wav` (the "mg" prefix marks minigame scripts), `Coins_GloriaSwimArea`,
  `TC_L1_SwimRace_GloriaWins_3.wav`, unused `Julien: SwimRaceInstructions`, unused set `Cutscene_BoatRace_Success`. The swim race
  with Julien ("Beat Julien") shipped inside IslandFever. Alternative: an early name for the Island Fever diving location
  (its dive pond). Not provable from the data.
- Watercaves as Swimming Hole (suggested by the user; at least as likely):
  - For: Watercaves is the only shipped story level missing from the tool, while the other split-off levels (Marty Race, Dr Melman,
    P2L Plane, Penguin Safari 2) are listed. It is a Gloria swimming level (goals `GL_WC_Goal(1)_Pearls`, `(2)_Swim`, `(3)_Peppers`,
    `(4)_Boulder`; music `Gloria_Swims.ogg`).
  - Global has two numberings: an old single-member set `10_WaterCaves` (with `12_VolcanoRave`, `13_MortsAdventures`) right after
    `09_WooingGloria`, and the current `14_WaterCaves`, grouped with the late split-offs `15_DrMelman`, `16_MartyRace`,
    `17_PenguinGetaway`, `18_PrepareForLaunchPlane`. The world map lists `08_WooingGloria`, `09_Watercaves`.
  - Against: the tool groups sub-levels on their parent's row, and Swimming Hole is on the Island Fever row. The rows are not strict,
    though: Diving, a Wooing Gloria goal (`GL_WG_Goal(1)_Diving`), sits on the Water Hole row.
  - All Watercaves assets come from `Levels/Wooing Gloria/...` (textures, scripts, `Level_Load_WG.ai`). Nothing comes from
    Island Fever except the generic `Cam_SideToSide.ai`. Unlike the P2L halves, Watercaves shares no layout with Wooing Gloria or Island
    Fever (only the standard template actors at the origin match). The only cave leftover in Wooing Gloria is `Reset_AfterCrocWrestling`.
  - If Watercaves was still part of Wooing Gloria when v1.07 was made, it would have no entry of its own, and Swimming Hole would be something else.
- Search for "swimming hole" / "swim hole" / "swimminghole" / "swim_hole" (ASCII, UTF-16LE and UTF-16BE, any case): no hits in
  all 1,226 PC files (including archive contents), nor in the global .bld/.arc contents and executables of PS2 (SLUS_218.40),
  PS3 (EBOOT.BIN) and Wii (main.dol; Wii ships only global.arc). Console level files other than global were not searched.

## Wii vs PC
Mostly platform design, not cut content: 5.1 cutscene audio streams per level (`wh_*_5point1_wii.snds`), pointer/remote assets, the same
real-time credits. Wii has none of the 5 costume meshes (gated off on Wii).
**Correction (2026-12-20):** `wii_root/DATA/files/IslandFever.{bld,arc}` are symlinks to `Watercaves.{bld,arc}` (a local swap; the only
renamed link in wii_root). The earlier "Wii IslandFever carries Watercaves/Wooing Gloria scripts, croc/clam assets" was that swap, not a
real difference. The real file is `mad2-consoles/wii/DATA/files/IslandFever.bld`; scan that one.

### Per-level platform check (2026-12-20; IslandFever, Prepare2Launch(+_Plane), MartyRace, RitesOfPassage, Waterhole, Wooing_Gloria,
Card_Match_Game, Soccer, global; `scan_all.sh` sets, then all identifier strings per level compared, keeping names found on only one
of PC/PS3/Wii/PS2 after filtering binary noise; the throwaway diff script was not kept)
- No gameplay content exists on only one platform in these levels. Script lists, actors, text and sound names match across all four.
- PS3 only: the costume meshes/textures (incl. `collectible_fruit_pineapple` textures for the Fruit Hat) in the clothing levels.
- PS2 only: `GlobalTextures/load/Load_{Alex,Gloria,Marty,Melman}.png` load screens in every level, `DummyActor/black.png`,
  `MISSINGTEXTURE.png` (P2L_Plane), Waterhole `FishingPole/Textures/fishPoleColor(Alpha).png`, Wooing_Gloria `sky7.png`, plus the dev
  scripts listed below.
- Wii only: Wii texture variants (`textures/wii/...`), `C:/TFB/bin/shaders/gray.png`, RitesOfPassage `Player_GenericStuff/scripts/Teleporter.ai`
  (a generic teleporter include not in the other RoP builds), two extra Island Fever sound refs (`TC_Alex_Mango_Windup_1.wav`,
  `TC_Gloria_Land_Hard_Wood_2.wav`).
- PC only (global): `VideoOptions_PC.ai`, `autosave_icon.png`, `powerMetre_bar/frame.png`, `Movies/logo-1280x720.bik`, "Main-5: Quit".
- Limit: name-level only. Values inside shared objects (e.g. dodgeball targets, race racer count) were not compared per platform.

## PS2 vs PC
Different build (13 golf levels, 8.3 names, dummy costume meshes). Dev leftovers only on PS2: `SignTest.lvl`, `ActivateGloriaHere_JimmyMethod.ai`
(IslandFever), `Arrow_Helper_Interactive.ai`, `Cutscene_MartyIntro_ExplorationBlocker.ai`, `IdolRemoveSlotMachine.ai` (FixThePlane),
`chimp_static.mdl` (JeepChase), `truck.mdl` (map). Small, PS2-format; not worth porting.

## Verdict
The only substantial content PC lacks that another version ships is the costume set (meshes + spawn blocks, incl. Gloria's swimsuit
bottom) and the real-time credits. Everything else is platform-specific or was cut on every version.

## Voice lines put back (2026-12-23, `tools/content/build_voices.py`; always on, no cheat)
- Dr Melman: `WH_DrMelman_Cured1..5` (Julien) when a patient is cured: 2, 3, 4 for the first three, nothing extra at the fourth (`WH_DrMelman_Win1` is there, the same recording as Cured1), 5, 1, 2 ... if you go on. Not while
  Julien is busy carrying something; the next patient waits until he is done. Traced in the running game: 2, 3, 4 each once, no overlap with the next intro.
- Mini golf: `MG_AfterHoleThree / Six / Nine` at the standings after those holes with two or more players, before the comments about the places (they wait). Traced: holes 3, 6, 9; hole 4 and one player unchanged. The game's own block for
  these holes only did `$temp = 1`.
- Balance beams (Waterhole, Rites of Passage, The New Wild, Up to the Plane): one of Alex's six `General_BalanceBeam1..6` when he is about to tip; the game only played a warning sound there. Copied from the idle line block (random line,
  "Current Dialogue", clock), at most one in 12 s. Traced on the first beam of Up to the Plane: once, right before the fall.
- By ear nobody has checked them yet.
- Looked at and left: Volcano Rave's "you won" lines (the end sequence never knows a winner), golf `general_comments` (no silent case to put them in), Watercaves `Missed_Peppers` (no event for a miss), Dodgeball "more lions", Soccer's extra
  players, dive names, beehive, bubble ammo: each needs new game logic, not a missing trigger.
