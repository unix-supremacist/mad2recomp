# Things from the first game (Madagascar, 2005)

Same studio, same script system one generation earlier: `Levels/*.stream` (RenderWare Studio chunks), scripts readable with all names and comments. Tools: `tools/mad1/`.

## Cheats "First Game Alex / Marty / Gloria / Melman" (`Cheat_Mad1Moves_*`, CHEAT-CODES.md, pause > Extras > Cheats and Duty Free, 25 coins each)
Alex, Marty, Gloria and Melman run, turn, fall and jump with the first game's numbers (`source/runtime/native_mad1moves.h`; `MAD2_MAD1MOVES=1` forces it on).
Where the numbers are: object `CProtoActor` "<Name> Actor", attribute 1 (272 bytes), offset = the exe's field - 0x1ac; checked against the exe's property table
(names -> getters: ground top speed 0x54, turn 0x58, jump velocity 0x6c, down acceleration 0x78, down top speed 0x7c, ground accel/decel 0x88/0x8c, air speed/accel/decel 0x90/0x94/0x98, air turn 0xb4).
Unit in both games: feet and seconds (Mad2's `ActorInfoLib` says so; Alex 30 ft/s = the measured 9.14 m/s; body sizes agree). So the numbers go over 1:1.

| | Mad2 speed / jump speed / gravity | First game | Jump height computed / measured |
|---|---|---|---|
| Alex | 30 / 52 / 150 | 40 / 58.7 / 140 | 3.75 m / 3.4..3.7 (30..90 fps) |
| Marty | 30 / 51 / 150 | 40 / 38 / 125 | 1.76 m / 1.75 |
| Gloria | 23 / 45.85 / 155 | 40 / 45.7 / 120 | 2.65 m / 2.3..2.5 |
| Melman | 25 / 45.85 / 155 | 40 / 45.7 / 120 | 2.65 m / 2.3..2.5 |

Speed measured with Alex: 12.2 m/s (= 40 ft/s) at 30, 60 and 90 fps. Special moves (Marty's race and sprint, Gloria's charge, Melman's flight) have settings of their own and stay Mad2's. Special moves are in the next section.
Special moves keep this game's numbers **as a group** (2026-12-23): Melman's glide sets speed 20 and grip 80 itself and counts on Mad2's air brake 16; with the first game's 140 left in place he stood still in the air.
So when the speed or the grip of a group (ground, air) is neither game's normal value, brake and turn of that group are Mad2's too. Tested: glide with the cheat on moves off at 22 m/s2 as without it.
On a ledge the left stick is hidden from the game and all grips are 0; before that the stick dragged a hanging body up to 2 m along the wall (a resting body ignores the position written every frame, so a stray is also made up by speed).

### The moves (2026-12-23): `source/runtime/native_mad1moves.h`, `native_mad1pose.h`
| Move | Who | Button (pad / keyboard as pad) | First game's numbers |
|---|---|---|---|
| Ledge: grab, hang, climb | Marty, Gloria, Melman (Alex has Mad2's own) | falls along a wall and faces it: grabs by itself; A / Space climbs; B, Y / B, C lets go | hangs 4.2 ft below the edge (Alex's number), within 45 degrees |
| Long jump | Marty | jump again in the air | 100 ft/s (40 + 60), 20 degrees up, air brake 50, turn 60; half speed at the landing |
| Slide | Marty | Y / C while running | +100 ft/s, brake 250, at least 0.25 s, next one after 0.5 s |
| Crawl | Marty | hold Y / C | 12 ft/s, turn 250 |

- Rules read from `Marty_RunAsPlayer.AI` and `pr_edge_climb_master.AI`. In Mad2 only Alex's script knows ledges; the others only declare the variables. So this is a native state machine that runs once per frame on the game's
  clock (`mad2_game_clock`, native_timestep.h: runs on behind the pause menu, see mad2_paused()).
- Edge search: `igHavokFramework::CastRay` (0x5a033670; returns **meters**, not a fraction; writes the normal only on a hit). Reach, depth, headroom and distances per character: `m1_reach`. Only level geometry counts, no moving actors.
- On the ledge the position and speed are written every frame. A **resting body ignores its position**, so the climb also gives it its real speed. A/B/X/Y are hidden from the game until let go (`mad2_m1_hold`, native_xinput.h), else the game's own
  double jump, Gloria's stomp or Melman's helicopter start as well. Let go by itself: teleport (> 1.6 m), pushed (> 3 m/s), another controller (scene). The collision body does not get smaller while crawling or sliding: no gaps for small bodies (in the first game's own story levels it does: `mp_crouch`).
- **Melman gliding into a ledge** (2026-12-23 late): one press in the air starts his flight and only the ground ends it (the script asks ScriptInfoLib 0x1000d630 "my height over the contact" == 0), so he hung there and kept spinning.
  `source/patches/ScriptInfoLib.ledge.edit` answers 0 for the thing in `mad2_m1_ground` (set by `m1_land` while he hangs with the flight's fall speed 6.5). Values the script changed meanwhile are not put back (`m1_unset`), "pushed" counts only after 0.15 s.
- **Keyboard and mouse** count for these moves too (`mad2_m1_keys`, `mad2_m1_mouse`, from DirectInput's GetDeviceState in linux_runtime.c) and are hidden while hanging like the pad's. Before, Space on a ledge started the flight instead of climbing.
- Pose: `source/patches/ModelInfoLib.pose.edit` calls `mad2_pose_hook` in `PhysicsCombiner::concatenateBones` (0x460042f0) before the bones are chained, for one combiner only (`mad2_pose_for`). Face and ears keep the game's animation.
- Animations: from the player's own first game (launcher row **First game**, `launcher/mad1.go`, 0.02 s) into `~/.config/mad2recomp-launcher/first-game-moves-1.bin` (`MAD2_M1CLIPS`). Nothing of it is in the repo. Without it the moves work with Mad2's own poses.
  Format, little endian: `M1AN`, u32 version 1, u32 clips; per clip char who[8], name[16], u32 bones, mapped, frames, f32 fps, offset[3], u8 bone[mapped] (padded to 4), frames x (f32 root[3], mapped x f32 quat[4]).
- Transfer: R2 = rest2 * rest1^T * R1(t) per joint, joint table in `launcher/mad1rig.go` (made by `tools/mad1/moves/rigtable.py`), scale .0258 (Gloria .0253). Rest of the first game = model pose, Melman = first frame of `melman_idle` (his model is stored walking).
  `mad1Clips` holds small shifts so that hooves meet the edge or the ground. Skeletons of the three are the same in every retail level that has them. Python prototype: `tools/mad1/moves/mkclips.py`; `MAD1_DIR=.. MAD1_REF=moves1.bin go test -run Mad1` compares (3e-6).
- Tests: `MAD2_M1LOG=1` prints states, `MAD2_M1SCAN=1` lists ledges around the player, `MAD2_M1PUT="s:x,y,z,dx,dz"` puts the player in front of one, `MAD2_M1CLIP=name` loops a clip. Waterhole: Marty/Gloria -33.7,-0.7,-24.49,-1,0; all three 108.29,4.8,-60.49,1,0.
  Checked: Marty 30/90/240 fps, Gloria at 2 and Melman at 3 ledges, 15 s hanging, pause while hanging, letting go, no clip file, cheat off.

## Minigolf: the nine holes of the first game (done 2026-12-23)
`Levels/golf.stream` holds one world with all holes, thousands of units apart: 11 separate islands (9 holes, 2 more to identify). `tools/mad1/world.py` reads it (vertices, triangles, texture names, object positions):
plain RenderWare geometry (not pre-instanced), collision as its own mesh (`golf_21_Col`, 14,357 triangles in all), three visible meshes (`Opaque`, `NoShadow`, `Trans`), 226 textures with an Xbox build path
(their pixel format is not checked yet). Per island: 525..2,753 collision vertices, about 3,000..20,000 visible ones, 1,300..5,200 units long.
Same order of size as the Mario level that an earlier tool turned into a playable BraveNewWild (1,060 collision triangles without a MOPP), so the route is:
(route as built: see "The holes in the game" below)
The result contains the first game's data: it cannot be shipped, only built on the user's machine from their own copy (a step of the launcher like the extra languages).

### The holes in the game (2026-12-23): `tools/mad1/golf_hole.py LEVEL.level.bld golf.stream HOLE OUT.level.bld`
All nine convert and load in Mad2's minigolf (what has been played: see "Played" below). Contains the first game's data: built on the player's machine, never shipped.
- **Donor `golf_foosaBall`** for all: only level with room for hole 3 (4,213 triangles); its own meshes are hidden (index counts 0), the table football goes 300 m down (actors: +0x54; way points `ActorWaypoint` +0x54; tee and flag are two way points of `Hole_Info`, position +0x50).
- **Tees and cups**: tables in golf.stream at 0xe0bf74 (tees) and 0xe0c944 (cups), 3 floats every 24 bytes, holes 1..9 in order. The `Flag` actor's own place is not the cup. Islands per hole: `ISLES`; holes 3 and 8 use two islands (molehills, baobabs) joined by teleporters; the second stands 25 m to the side.
- Cups are 2.4 m deep, made 2.15 m: in every stock level the cup point lies at the bottom, 2.1-2.2 m below the grass. With 0.3 m the camera jumps into the sky when the ball lies within 2 m of the cup.
- Collision material 17 = trigger faces = out of bounds (Mad2: 13); 0 and 16 = ground (1). Nothing below the ball also counts as out in Mad2.
- **Visible world** (`golf_world.py`, `golf_visual.py`): Opaque / NoShadow / Trans; the same triangles again = another layer, mixed by vertex alpha -> Mad2's two-texture materials (LionRock_JL_1, Grass_*_Blend: slots 0-2 and 3-5, alpha of the vertex color mixes; slot 6 = occlusion). Textures: 16 (32 entries stored) or 256 colors, palette BGRA after the size word, pixels in Xbox (Morton) order.
- Vertex colors: RGBA in the first game, BGRA in Mad2 (only tinted light shows it: the ship hole's crates came out turquoise).
- Every mesh gets new vertex/index/texture blocks at the end of section 4 (handle table = chunk type 11: size, pool<<24 | offset) and free texture bindings of its own (many meshes share theirs). `igImage2`: +0xc size, +0x10 steps<<16, +0x18 0x80000001 DXT5 / 0x80000002 DXT1 (steps down to 4 pixels), +0x24 handle.
- **`igMaterialTreeNodeList`** (32 bytes a node: min, word, max, word) is the world's search tree for drawing: with the old boxes half of the hole disappears depending on the place. All boxes opened.
- **Playing area**: `Hole_Info_*` actor -> +0x120 `CollisionInfo` +0x70/74/78 = box in feet around the actor's place (+0x50); a ball outside is "Out of Bounds" even on good ground (stock foosaBall 500 x 100 x 500). Set to each hole's course.
- The cup's rounded lip is made level: a ball creeping over it counts as resting, then drops in without a stroke, and the next stroke crashes the game (its body has left the physics world).
- **The hole ends when the ball was within 2 feet (.61 m) of the cup point once (`Flag` sets `in_cup?`) and then rests.** The first game's cup is .875 m wide (stock: .4 m): a ball that came to rest at the wall was in the hole and the game asked for the next swing.
  The `.golf` file has the cup's place (`F x y z`, golfVersion 6); native_mad1golf.h pushes a ball that gets slow at the cup's floor once, so that it stops in the middle. Tried and wrong: a funnel (its slope throws fast balls out), a steady push (the ball never rests, the hole never ends).
  Test: `MAD2_GOLFPUT="seconds:x,y,z,vx,vy,vz;.."` puts the ball there after a real stroke. **Without a stroke first** (KEYS="16000+120=40;16800+120=40") nothing looks for out of bounds: a ball off the course falls out of the physics world after 17 s and the game crashes (only in the test: carts leave a resting ball alone). Checked: 24 drops, all nine holes, straight in, from the side, at the wall, creeping in.
- **Round**: the next level goes by number (`Hole_Info_*` actor +0xe4 = 100 + hole; pars `Par_Hole_NN` ValueInfo +0x24, in every level; names `Golf_Name_Hole_NN` in the text files). Hole 1 is in `Golf_minigame` (player menu, cutscene; no room and no two-texture ground materials), so the first game's hole h becomes hole h+1. A round ends after hole 9 unless the hole 10 cheat is on. First game's pars: 3 3 3 4 3 4 4 3 3 (`golf.stream`, 8 bytes before the name `Par_Hole_N`).
- Teleporters: `golf_x.golf` next to the level, read by `source/runtime/native_mad1golf.h`. Ball: player object -> +0x6c; middle +0x158, ground height +0x1cc, speed +0x2a8, physics body +0x2a4 (+0x110/+0x120/+0x130 place, +0x1a0 speed).
- Not there: the first game's sounds and hole preview cameras. (The claw closes since 2026-12-25.)

### Looked at closer (2026-12-23): geometry is easy, the script side is the work
- All 11 `golf_*` levels have exactly one `tfbSimpleMeshShape` on an unrotated body: `_find_havok_collision_layout` / `patch_havok_collision` of `tools/costumes/level_mesh.py` read them as they are.
  Room (vertices / triangles): foosaBall 6056/9300, cratercrossing 1976/3940, lovelylumps 1804/3503, 3holes 1371/2136, the rest smaller. **Donor: `golf_lovelylumps`** (Mounds): no
  obstacles, 24 actors, takes 10 of the 11 islands; the biggest (2753/3263, the one around x 3163..5744, z -3398..-558) only fits foosaBall.
- Triangle materials (`tools/mad1/golf_collision.py`): 13 = ground outside the course, 1 = the course (3holes uses 5 and 0), one far triangle at y -300 with 0. Which one the script reads as "out" is not checked.
- First game, hole 1 (island x 3853..6433, z 21965..24685, 1079/1105): tee = `Golfball` (5139, -382, 23930), cup = `Flag` (4310, -540, 22767). The other tees are not in the object list; they must be in
  `pr_minigame_reset_master_golf.AI`.
- **Solved: tee and cup are two plain matrices in the level file, 0x70 apart** (`matrices()` in `tools/mad1/golf_hole.py` finds them in every golf level): meters, y up, standing exactly on the floor. File offsets of the translation, tee / flag: lovelylumps 0x11344c (-62.76, 2.90, -2.01) / 0x1134bc (-39.41, -2.20, -123.22); foosaBall 0x1cb398 / 0x1cb408; 3holes 0x195fc8 / 0x196038. The camera follows by itself.
- **Scale 0.0258 m per unit, no rotation**: hole 1 is then 37 m from tee to cup (3holes 37, foosaBall 71, lovelylumps 121). The ground around the cup is flat in both games (no pit).
- **The level's search tree (MOPP) must be rebuilt, not bypassed.** `patch_havok_collision` points the body past it at the bare mesh, which is fine in BraveNewWild but crashes every golf level (PlacementRTLib 0x63401383, even with the donor's own unchanged collision). `tools/mad1/mopp.py` reads and writes these trees: three stock trees read back with every triangle exactly once; the donor course on a rebuilt tree plays as before. Format: hkpMoppCode +0x10 origin (lower corner - 0.05) and scale 254*65536/largest extent, +0x24 size, +0x30 code; opcodes are in the file's header.
- Welding word of a triangle: three 5-bit fields (one per edge), 0x3def = 15/15/15 = flat, the most common value; hole 1 uses it everywhere.
- Hole 1 has two teleporters (`zoo_teleporter_A` (5132,-485,23819), in the water, to `zoo_tport_tgt_A` (5885,-542,22911); `zoo_teleporter_B` (5125,-351,23076), on the platform behind the ramp, to `zoo_tport_tgt_B` (4938,-471,22940)) and a gate (5129,-351,23233).
- The visible mesh needs a writer for RenderWare triangles (`bob-full-atlas` only reads SM64 models), or the triangles written out in that format.

#### For players (2026-12-23, entry of its own since 12-24): launcher row **First minigames** (on when a first-game folder is set; `launcher/golf.go`, `launcher/golflevel.go`)

- Go port of the Python converter, so players need no Python: nine holes in 4 seconds from `Levels/golf.stream` and this game's `golf_foosaBall.bld` (as patched or installed). Compared on all nine holes
  with the Python result: the same collision triangles, visible triangles, vertex colors and companion files (0 different, rounded to 1 cm). About 210 MB in `~/.config/mad2recomp-launcher/first-game-golf`, made again
  when one of the two files or `golfVersion` changes, deleted when the row is off. Nothing of the first game is shipped.
- **Entries in the title's Minigames menu** (2026-12-24, golf and shuffleboard; `tools/content/build_title.py`): the runtime sets the script variables `Mad1_Golf_Here` / `Mad1_Shuffle_Here` when the folders are
  there, the title adds the entries to Africa Arcade > Quick Play (not to a tournament), and the choice sets `Mad1_Mode` (1 golf, 2 shuffleboard, 0 at every start of the title).
  `mad2_m1_mode()` (`native_cheatvars.h`) reads it when a level is opened. Test without the menu: `MAD2_MAD1MODE=1|2`.
- Game: `MAD2_MAD1GOLF=<folder>`: in mode 1 a level `golf_*.bld` that exists there is opened instead of the game's own (`mad2_mg_swap`). Then a round has ten holes: Tiki of this game, then the nine
  (`Golf_Eff_Hole10` on, 11 and 12 off), and the best scores are not touched (globals `best_for_9` to `best_for_12` are put back while a golf level is loaded).
- **Names** (after what the developers called the places in the files): Zoo, Beacon, Molehill, Street, Hills, Cargo Ship, Waterfall, Baobab, Tsingy = strings 23 to 31 of every `<LANGUAGE>.pak` of a golf level.
  The text block: section 1 (+0x20 of the file) + word at +0x1c of it, then size at +0x18 (without the top bit), text at +0x20. The game counts the strings, so a shorter one must not be filled up with
  NULs (the names behind it shift); the spare bytes go to the end of the block. What stands behind the block (a table of numbers) must not move: crash.
- Checked in the game: all six holes tried show their name, from the original copy and from an installed one (whose `golf_*.arc` go to one shared file), no crash.

#### Moving things (2026-12-23)
- Models: `tools/mad1/clump.py` (RenderWare .dff of a level stream, stored pose). They go into the mesh of the three `rod` actors of golf_foosaBall (`tools/mad1/golf_parts.py`): one mesh with the texture that repeats most, one with an atlas of the others. Figures 0..2 share the model.
- Moved from `source/runtime/native_mad1golf.h` once a frame: ActorInfo +0x20 = matrix of the file (place +0x50), **+0x60 = the matrix that is drawn** (place +0x90). The runtime finds the actors in the game's large memory pool by the place named in the `.golf` file.
- Hole 1 gate (`minigolf_gate.dff`, slides 5.2 m sideways, 1 s open / 1 s shut as in `pr_golf_zoo_door.AI`), hole 4 carts (`lemur_golf_cart.dff`, four lanes = `street_intersection_*`, 130 ft, next one after 2 to 6 s), holes 5 and 8 bumpers (`smallpuff.dff`), hole 6 crane (`claw.dff`, pad = `ship_crane_trigger`, target [37995, 60, 48348] = first way point in its record).
- Values that are mine because the units in the scripts are not clear: speed of the carts (6 m/s), throw of bumpers and carts, weaker with every bumper hit in one stroke. Crane times = lengths of the claw animations. Since 2026-12-25 the claw opens and closes: its mesh holds seven stages (`clawPoses`, launcher/golf.go), line `Q n step` of the area file, the runtime moves the wanted one to the place.
- `golfBall_havok.ai`: a ball .1 s without ground and not falling (v.y > -.25) = out of bounds when it rests. Hence the crane holds it with a falling speed. Its middle must be above the ground when it is let go, or it falls through.
- Speed 1 in the physics body = about 2 m/s seen.
- Checked 2026-12-24 on Street: the ball bounces off the bus and the sawhorses; thrown off the course after a stroke (Street 4 times, Baobab, Hills) it is "Out of Bounds!" and lies on the tee again.
- `tools/mad1/script_vars.py` named every local variable one too low until today (base 13, not 12).

#### Played (2026-12-23)
All nine holes load and are playable from their tees; the ball was sunk on each one from a tee near the cup, with the next level loading. Every teleporter kind fired in the game (holes 1, 3, 4, 6, 8), the gate open and shut, bumpers on 5 and 8, cart hits, the crane on 6 with play going on afterwards. Not played: a whole hole from tee to cup by hand.

## Story levels of the first game in Waterhole (2026-12-23: done: all eleven, launcher row First game level)
**For players:** launcher row **First game level** (`--first-game-level KEY`), needs the row First game. `launcher/storylevel.go` builds the chosen level at the next launch from the player's own copy
(5 to 15 s, ~80 MB each, `~/.config/mad2recomp-launcher/first-game-level/KEY`, see End of a level, stamp `made-from.txt`, raise `storyVersion` when the result changes); the game then starts right in it, with saves of its own
(`first-game-saves/KEY`: the coins are Waterhole's 75 coin actors, a normal save must not see them). If the level cannot be made, the launch stops with a message.
Go against Python, twelve files: same .area (one -0.00), same collision, drawn triangles equal (lemurs: 1 of 68,049 differs). The golf course is byte for byte what it was (`launcher/golfhash_test.go`).

For developers: `python3 tools/mad1/level.py DONOR.level.bld LEVEL.stream OUT.level.bld [START OBJECT]` (7 s). Donor = the English base Waterhole. The output holds the first game's data: never shipped,
the player's launcher has to build it from their own copy (like the golf course, `launcher/golflevel.go`).

- **Areas.** The first game keeps rooms of a level thousands of units apart (King of New York: zoo middle, Melman's part, ostrich race, penguins' part, tank game). `islands()` finds them by their collision
  (3D, gap 1500 units); under 150 triangles = left out. `Places` puts them side by side around 0/0 with 60 m between them. Scale .0258 m per unit, no turn; the height is kept unless an area lies over 4000 units from 0.
- **Levels** (`LEVELS` in level.py): kingofny, street, escape, mutiny, beach, lemurs, jungle, coming + coming2 (two files, too big for one), banquet, rescue, battle. `PART=coming2` picks the second part of coming.stream.
- **Restart froze (fixed 2026-12-24).** The pause menu's Restart loads what the script variable `loaded level` refers to: +0x24 -> a StringInfo of global.bld (`filename_...`, text at +0x20, references at +4). Only the title sets it; the launcher starts first-game levels directly (startLevel),
  so it was 0 and the game stood still for good (this game's own Waterhole too when started directly, which only tests do). `mad2_loaded_level` puts `filename_Waterhole` there once a level, only when empty.
- **Collision material 16** = invisible walls (above fences, around gates): the first game's own, keep them solid. Figures with activation range 0 stay unseen until a script calls them. A CTFBModel with several clumps: the first one is the figure (the last is its footprint).
- **See-through materials (2026-12-24, storyVersion 5).** RpMaterial's struct holds a color (+4, RGBA); its alpha says how much is seen: CAUSTICLIGHTING 24 %, WRIPL4/5 24-85 %, falls, WAT2EFFECT1, caveweb. They were drawn solid (black water, black patterns on stone).
  `m1Part.see` -> a copy of the picture with that alpha (`NAME~62`). The materials' own grey (969696, 808080, 000000...) is still not used. Effect 5 (UV animation, chunk 0x120 `5 5 0`) = moving water: stands still here.
- **Doorways (2026-12-23 late, storyVersion 3, `launcher/storydoors.go`; the Python tool does not have them).** The first game's own zone changes: actors with `Teleporter.AI`, `Teleporter_banquet.AI`, `ME_Teleporter.AI`, `PR_teleporter.AI`.
  Settings block 1: +0xd8 = ID ("teleporters work in pairs that share the same ID"), box +0x9c height, +0xa0 width, +0xa4 length, all in feet. `.area` line `D` (place, side, height, half width, half length, way out, area); a player coming out has to step
  away from every doorway before one works again. Places where a scene moved the player on are one-way (`storyWays`). A yellow ring only stays where no doorway leads there and back.
- **End of a level** (`E` line, `storyEnds`: where the script sits that sets `Next Level Auto Load`, else the last checkpoint): a yellow ring that loads the next story level. The game loads a level when a script puts a StringInfo into
  `ScriptObject::_levelLoadRequest` (ScriptInfoLib 0x100a2708, name in UTF-16 at +0x20): `mad2_load_level(name)` does the same from native code, no restart, about a second. Order: kingofny, escape, street, mutiny, jungle, lemurs, banquet, coming2 (the hub, now called
  Coming of Age 1), coming (with the finish line, Coming of Age 2), beach, rescue, battle (end).
- One folder per level in `first-game-level/KEY`; the launcher makes the chosen one and the next before the start and, while the game runs, always the one after the level named in `first-game-level/now` (written by the runtime). At most four are kept (80 MB each).
- Tests: `MAD2_MAD1DOORS=s` puts the player into the next doorway every s seconds, at last onto the end. Checked: 35 doorways of beach, banquet, kingofny, lemurs, jungle in both directions, escape and street, the chain street to coming2 in one run, a coin
  collected in one level is there in the next. Not checked: walking to all of them by hand (some may be out of reach without the story's machines; then the rings are the way).
- **Gates.** A yellow ring near each area's start leads to the next area. OUT.area (text, meters: `A` start + height below which the player has fallen out of this area, `P` gate + target) is read by `source/runtime/native_mad1level.h`:
  `MAD2_MAD1LEVEL=folder` with Waterhole.bld + Waterhole.area stands in for Waterhole; it also puts a player who fell out of the level back to where they last stood. Tests: `MAD2_MAD1AREA=n`, `MAD2_MAD1TOUR=seconds`, `MAD2_TRACE_AREA=1`.
- **Sky.** `panorama()` renders the first game's sky meshes from their middle into one 1024x512 picture for a sphere of 1250 m. rescue has no sky part and keeps Waterhole's.
- **Light.** (old, replaced 2026-12-24, see the last section) Night levels are lifted: `bright` = .85 * clip(115 / mean light, 1, 2), 10 added below 85. By eye, not from the first game.
- **Collision.** `mopp.build` now writes trees of any size (left part over 64 KB: `23 u v 0 0 0 4`, `07 len24(B)`, B, A) and finer steps (`01..04`) in big levels; `mopp.check` = every triangle exactly once (golf, kingofny, street, coming, rescue).
  Equal corners are merged first: then nearly every story level fits Waterhole's 23,770 corners / 43,743 triangles. First game's materials 0, 1 (floors by the water), 16, 32 all become 0.
- **Pictures.** An image's format field (`igImage2+0x18`) is `0x80000000 | number in this file's list of outside objects` (chunk type 2): the number of DXT1 (`9b23f154`) and DXT5 (`e2befd94`) differs per level
  (1/2 in Waterhole, 2/1 in golf_foosaBall). Wrong number = colored noise.
- **Light.** Flat normal map = (0, 128, 0, 128) as DXT5 (x in alpha, y in green). Unit 6 of the `Base_*_Blend` materials is baked light: red sun, green sky, white = fully lit. The golf holes use the same textures since 2026-12-23 (`golfVersion` 4); before, a grey unit 6 and a wrong flat normal map made all grass nearly black. `gLook.soft` = 80 is added to black and less and less towards white, or the trunk walls of Baobab stay black. Since `golfVersion` 5 the ground is drawn to its real end (`golfView`: the area grows until no triangle is cut; before, the horizon of Hills, Waterfall and Cargo Ship was ragged) for the seven holes in one piece; Molehill and Baobab keep the playing area, their second part stands right beside the first. The top rail in front of the camera at the tee of Cargo Ship is left out (`skip`).
- **Fading.** `igTechniqueInstance+0x20/+0x24` = distance where a mesh starts/ends fading (trees 90/110 m, measured to the middle of its box): 0/0 = never. Without this most of the level was missing.
- **New data** goes into sections of its own behind the last one (`gv.Donor(..., new_sections=True)`), directly behind each other (a gap = crash), at most 16 MB each; pool number = section number - 1.
- **Waterhole's own things:** every world mesh hidden by its box (water and foam have another vertex format), grass centers moved away, 474 actors parked, players/controllers/clothes/hurt/display kept.
  Sky mesh `AfricaSky1:sky:Sky_ASHLI` gets the first game's sky.
- **Start.** `Starting Cutscene.ai`: from its first test on (pc 28) three pointers of the op list are overwritten: PLAYER TO SPAWN = the chosen character, behavior "at Reset Point_post_marty", OpFlowBehavior with branch 0xFFFFFFFF.
  Nothing behind it runs any more, so nothing has to be inserted. The reset point stands where the area begins: `NAME Actor`, else a checkpoint, else a coin; with room for the camera (5 m to -z) and for a gate.
- **Props.** `clump.placed()` = object, script, model, matrix of every placed actor; models in `level.PROPS` become scenery (no collision). Coins = Waterhole's 75 `Generic_Coin.ai` actors.
- Tests: tour of all areas, 42 s each, twelve files: 0 crashes. Totems (King of New York, Beach) switch the character, a coin is collected, Gloria uses a gate. Two of the three Waterhole totems are off until the story turns them on: the converter copies `+0x128..0x137` (when active) of `Treetop Switcher`. The launcher sets `MAD2_MAD1MOVES=1` for these levels (no saved game there to unlock the cheat). Not tested: walking the levels through, whole collision by hand. Scripts: `tools/test/first_game_level.sh`, `first_game_tour.sh`, `sheet.py`.
- Gates walked into with keys in three levels: one jump each; falling out of escape's Gloria area: put back every time.
- Fixed 2026-12-23 (`storyVersion` 2): the dark first cave of coming is lifted (`look.lift` 26); the plain blue walls next to the clouds in rescue no longer burn out to white (`rescueSky`).

## Shuffleboard (N5, done 2026-12-23 night; since 12-24 in the title's Minigames menu, launcher row First minigames)

`MAD2_MAD1SHUFFLE=<folder>`; in mode 2 it is opened under the name of `Minigame_HotDurian` (not Waterhole's: the story's coins, checkpoints and save have nothing to do with it), its `.arc` is Waterhole's (`mad2_ml_arc`).
Test: `MAD2_MAD1MODE=2 MAD2_MAD1SHUFFLE=dir` and level `Minigame_HotDurian`.
**Trap (2026-12-24):** the title's physics clock runs on while the level is being loaded, and the 18 figures can already be found then. Taking over pad and display that early left the level hanging (Start opened no pause menu), 1 start in 5.
Now it waits for 20 ground checks of walking actors (`mad2_oob.n_calls`), and lets go when they stop (Exit Minigame). The player pointer of native_oobwarp.h is no use here: it stays empty in this level.
From the title: `tools/test/title_keys.sh NAME SECS "10500:S 13500:A 16500:A 19500:A 26000:R 27500:A 32000:A ..."` = new profile, Africa Arcade, Quick Play. The throw was measured in the original at 60 fps, on Pool only.

`shuffle.stream` holds three boards 60,000 units apart: Pool (cruise ship), Tiki, Ice. The level comes in like a story level (`launcher/storylevel.go`, key `shuffle`, stands in for Waterhole),
`launcher/shuffle.go` adds what moves, `source/runtime/native_mad1shuffle.h` plays the game. Facts that cost time:
- **Movable things = "kit"**: all models (6 pucks, pointer, claw, bear, tiki head, eel) in ONE mesh, 3000 m apart, and that mesh is put into the model of the coin `Coin_Simple_S_0`. Cutscene actors without a
  script get this model (+0x144); the runtime shows a part by writing the actor's matrices (+0x20 own, +0x60 drawn) so that the part lands at its place. The model of "Platform" is never drawn, whoever wears it.
- ActorInfo +0x128 (float) / +0x12c (float): 0 and 1.0, as cutscene actors have it, = never drawn; a radius and 0 = drawn within that distance. Use 20000 / 0.
- **Rider**: the player's body can be put anywhere every frame (place body +0xd0, speed +0x58), also at 64 m/s; the character follows exactly.
- **Camera**: object with first word 0x6300d450 in the big pool (found by that; one per level). +0x18 eye, +0x3c/+0x48/+0x54/+0x60 looked-at point (four copies). Written once per presented frame they decide the
  view completely; left alone, the game's own camera falls 20 m behind during a toss.
- Units: 1 ft = 12 units = 0.3096 m (`golfScale` .0258). Zone actors `Zone_*` / `TZone_*` / `IZone_*`: block 1 +0xa0 width, +0xa4 length in feet.
- Toss (PuckPlayerControlTest.AI): meter 0..30 up and down, speed = 40 + (meter/30)^2 * 174 ft/s, braking 75 ft/s^2 in the script. **What really happens in the running original (measured 2026-12-24, pool board, `tools/test/wine_track.py`):
  0.46 of that speed, braking 9.4 ft/s^2, meter straight up in 1.2 s and down again, puck moves 0.3 s after the click, pucks keep about 78 % when they hit. So about 84 % of the meter ends on the three and more goes over the far edge** (307 ft).
  The first version here took the script's numbers: twice as fast, 8 times the braking, and full power stopped 0.6 m before the edge. Keys of the original: Return, right mouse button = toss.
  Aim 0.25 / 0.75 degrees a frame, moving sideways allowed. Puck radius 28 units.
- **Files**: launcher makes `Waterhole.bld/.area` plus `.anim` (48 clips of the four friends), `.hud` (pictures and big letters), `.snd` (31 sounds of the level's wave dictionary, 16 bit PCM, and the three boards' music from
  `Streams/Music/shuffleAudioStreamMU.rws`, Xbox IMA ADPCM: segments of 0x2800-byte blocks holding 0x2010 used bytes; missing music = plays without). Runtime: `native_mad1shuffle_rules.h` (rules and physics alone, 1/240 s steps,
  test `tools/test/shuffle_rules_test.c`), `native_mad1shuffle.h` (everything else). Companion lines `K M B Z S`: launcher/shuffle.go.
- **Turns without switching characters**: both sides ride as doubles of the friends (`Cutscene_*_Dummy`), posed by the first game's own shuffleboard animations (`mad2_sb_pose` in the pose hook). The clips are made relative to the puck
  (ready = 1.17 m behind it, ride = on it): put the double exactly at the puck. The player's own body follows on the lane with every bone shrunk to nothing; 40 m below the board the game takes it for lost and freezes its camera.
- **The other four players** (characters 5 to 8 of the first game: Big Louie `hambone.dff`, Crocky `crockie.dff`, Wilbur `hog.dff`, King Foosa `BossFossa.dff`) have no figure in this game. `shuffleRiderKit` puts their models, nine moves each and
  pictures into `Waterhole.riders` (a kit as in the story levels), `native_mad1riders.h` draws them with the story's code (`mp_skin`, `mp_parts`, `mp_shade`), at the same place and heading as the friends' doubles: the clips of both are relative to
  the puck. Without the file (made by an older launcher) the menu offers the four friends. The kit lives in `mp`, but `mp.on` stays 0: that would start the story.
- **Voices** from `Streams/US/shuffleAudioStreamUS.rws`: `goodshot_<who>1` to `3` when a puck comes to rest on the hanger or Tiki's five (StoppedPuck_*.AI, `Compliment?`), `victory1_<who>` for the winner.
- **The computer** (`native_mad1shuffle_cpu.h`; not in the original): tries tosses in a copy of the game with the same physics, each five times with the unsteadiness of its level, and takes the one that leaves the best board on average (rating the exact
  toss made it aim at the hanger and fall off). Then it moves and turns like a player. The power is set as wanted instead of read from the meter: one picture at 60 fps is 4 m on the lane. Test: it plays itself in `shuffle_rules_test.c`
  (points a toss 1.1, 1.6, 2.4; medium beats easy 21 of 24, hard beats medium 20 of 24). In the game: `MAD2_SB_CPU=red,blue` (0 to 3), `MAD2_SB_WHO=red,blue` (0 to 7), with `MAD2_SB_AUTO="board points 0:0:1"` it starts by itself.
- **Rules** (first game's scripts, read again line by line on 2026-12-27: StoppedPuck_RED/BLUE.AI, PuckTurnMasterNEW.AI, ScoreNumbers*.AI, BoardZones_*.AI): 4 pucks each in turns, red begins; foul zone = removed (crane, polar bear, sinks on Tiki); 9 or 15 points.
  - What a puck is worth: the first field its box (4.75 x 4.75 ft, so 0.735 m to each side) *touches*, asked in the order foul, 1, 2, hanger, 3 (Tiki: foul, 1, 2, 3, 4, 4, 5). So on a line the lower number counts, and the hanger (a strip behind the end of the lane, 4 points)
    begins as soon as the puck sticks out over the edge.
  - **Both sides or one?** In the original a puck counts only while no puck of the other side lies 1.5 ft or more deeper (two that lie level both count), so a round gives points to one side only, as at table shuffleboard. The scripts say so and
    the running original shows it: red pucks on the 1 without a number, blue ones further on with one (`run_original.sh shuffle`, 2026-12-27). Players took it for a mistake, so since rc8 every puck counts for its side, and the original's rule is
    a choice in the menu (`sb_game.front`, "Leader scores"). With both sides scoring the round is counted to the end before anybody has won: the one with more points wins, level = another round; who got more in a round begins the next.
  - Every puck that counts has its number floating over it, also while others slide; by the original's rule the number goes out when the puck is passed. `chachingscoreareas` at every new field.
  - End of the round: the camera goes from puck to puck, the nearest to the start first, and each adds its number (`chaching`, `chaching2` to `5`); whoever reaches 9 or 15 has won at once. The side of the last counted puck begins the next round; nobody scored = by the hammer
    (starts with blue, so blue begins after a first round without points).
  - Aim: 35 degrees to either side, 45 degrees a second with the stick, 15 with a button.
  - Until rc5 mine went by the puck's middle, wanted a quarter of it over the edge for the hanger, gave 3 between the fours and the five of Tiki, called out points for pucks that did not count, and added the whole round at once.
  **Mine, not measured**: a puck that does not even reach the foul zone is a foul too, rails and tiki head 70 %, pull of the ice's sides = 9.8 x slope (heights are the level's own; Tiki and Ice were not measured), all cameras, the messages, "+n" in the panel.
- **Marks on the lanes** (dolphins, numbers, FOUL ZONE, trims; on Tiki the masks and letters) lie in the original at exactly the height of the tiles under them and are drawn after them. Here the engine sorts by distance, and the tiles covered them from
  some places on the lane. `shuffleDecals` lifts them by 0.6 units (1.5 cm), on ice by 1.6. The materials' names can end in `~N` (their alpha): compare without it.
- **Ice**: clear ice does not exist here: the pucks got the trilobite picture on top and tinted sides, the fields' marks are lifted 4 cm out of the ice (`shuffleDecals`). Everything is made with 72 % of the usual brightness, or the pool's deck is plain white.
- **This game's own display and sound meanwhile**: `mad2_sb_own` = 1 makes the 2D canvas 100,000 times larger (health, coins vanish), hides pad, keys (all but Esc/Start) and mouse from the game, fades its sound out and mixes `Waterhole.snd` in at
  the output (`mad2_sink_feed`), following the volume sliders (`SoundResolver` 0x4c00f0d8 -> +0x20 effects, +0x2c streams). It must be 0 while a level is being set up (menus are placed by the canvas size) and in the pause menu.
- **Paused?** The physics clock (`mad2_game_clock`) runs on behind the pause menu in Waterhole. `mad2_paused()` (native_cheatvars.h) reads the script variable `pause state`; golf's moving parts use it too.
- **Test**: `MAD2_SB_AUTO="board points x:aim:power ..."` plays by itself and logs every event; `MAD2_MAD1AREA=n` = board in the menu. Checked: all boards, win and rematch, no-score/foul/off the board/push, same toss = same end at 30/60/144 fps,
  pause, Restart (from the title: `REDIR="IslandFever=Waterhole" title_keys.sh`), Exit Story, pad, keyboard + mouse, 4:3 and 21:9, sounds at the right moments (recorded with `SDL_AUDIODRIVER=disk`, not by ear).

## Marty's slide on the keyboard (checked 2026-12-23 night)
E while running slides (12 m/s, `none -> slide`, 2 of 2 in lemurs); E while standing or against a wall crawls, as intended (the slide needs half the running speed). An earlier test that only ever crawled had Marty standing at an obstacle.

## The campaign inside Mad2: a player for the first game's scripts (G1, started 2026-12-24)
- User: "Specifically playable in mad2, not a second recomp". So Game.exe is only the reference (tools/mad1/run_original.sh in Wine), never translated.
- Measured: 954 different scripts in 16 levels, 203,652 records, 39 kinds of ops, all 39 known by name; nearly all exist in Mad2's ScriptInfoLib too (missing by name: send message, check message, use camera, run as player).
- Two ways: (A) turn the scripts into Mad2's Op* objects in the level file, (B) a native interpreter in the runtime that runs the original scripts on Mad2's engine. **Decided: B.** A adds up to 33,000 records per level to files with a hard size limit
  (16.78 MB), needs a writer in Go on the player's side, and fails inside the engine where nothing can be seen; B logs every property it does not know.
- The interpreter does not call the engine for spawn, sequences or level changes (level loads out of native code crashed 9 of 9 times, LEVEL-MERGE-NOTES.md): small Mad2 scripts on a pool of puppet actors do that, steered by script variables. Matrices are written directly (as shuffleboard does), 2D sprites are drawn by the runtime.
- Left out because Mad2 has its own: PR_Pause, PR_SaveGame_Master, PR_Error_Master, ControllerMonitor, *_RunAsPlayer, pr_edge_climb_master. Other scripts read their variables: feed those from Mad2's state.
- Order: decode everything (references, op results, property numbers, settings of the placed actors), Lemur Rave, one mission of King of New York from start to finish, then level by level.


### Script format and run rules, decoded (2026-12-24)
Sources: the open project MaxStache/madagascar-game-asset-tools, branch tfbscript-rewrite (Apache 2.0, author to be named if anything is taken over; a copy to read is in mad1-tools/repo: `packages/tfbscript/src/tfbscript/reference.py` = BINDINGS, all property names; `rhs.py`; `opcodes/*.py` = data layout of every op; `opcodes/enums.py`)
and the code of the player's Game.exe as reference (mad1-tools/game.asm, base 0x400000; `Execute` is entry 13 of every op's function table).
- **Reference**, u32: index = r>>14, property = r>>8 & 63 (1-based), scope = r>>6 & 3 (1 first, 2 last, 3 random of a set), sub-property = r & 63 (applied last; colour r g b a, 2D x y). Index < 0x3FC0D = external name n; from there = local name n - 0x3FC0D;
  0x3FFFA found variable, 0x3FFFB message value/sender, 0x3FFFC subset, 0x3FFFD current of "for each", 0x3FFFE controlled, 0x3FFFF my(self), ffffffff nothing. (script_dis.py's "reg3fd" etc. were these with scope and sub mixed in.)
- **Value** (right side), 5-11 bytes: tag 00 int, 01 int random below, 10 float, 11 float random below, 20 rgba bytes, 30 two int16, 02 reference; after a reference optionally operator (0 + 1 - 2 * 3 /) and a second plain term. Comparison: 0 <= 1 == 2 >= 3 < 4 > 5 !=.
- **Record flags**: bits 0-2 flow (what the block returns when it ends: 0 end, 1 go on, 2+ leave that many levels), bit 6 no handler, bit 7 "ran to its end" (runtime only), bits 11-31 number of following records that are its children. Units: 12 = 1 foot.
- **Block** (0x431130): run the children in order; a child returns 1 = go on, anything else = jump behind the block, clear bit 7, return that - 1 (0 becomes -1 = out of everything). At the end set bit 7, return flags & 7.
- **if/else** (0x431790): run the first child (the condition with its own children = "then"). Result > 1: leave with it. Bit 7 of the condition set (true and ran to its end): return 1. Else run the remaining children ("else") as a block.
- **Conditions** that are false skip their children, clear bit 7, return 1. The same for control/spawn/find variable without a target.
- **Script**: PRESCRIPT (record 0) holds STARTUP and SHUTDOWN as its first children; one block per behaviour follows. Every tick: PRESCRIPT's children (0x432db0); STARTUP (0x432e60) only in the first tick after becoming active; when PRESCRIPT returns 1 the current behaviour runs in the same tick (`set behavior` in PRESCRIPT counts at once, in a behaviour from the next tick on).
- **State** of an actor (+0x4c): 0 player, 1 active, 2 inactive, 3 inactive copy (gets deleted). `run as player` sets 0 anew every tick. Going to 2/3 runs the script once more: SHUTDOWN (0x431940) runs only with state >= 2 and ends the script unless something in it made the actor active again.
- **Ranges** (0x429ca0, 0x429d10; a = activation, d = deactivation range in feet): becomes active when a player is nearer than a; a = 0: at once if d is 0 too, else never by itself (that is how things wait to be spawned). Becomes inactive when all players are farther than a + d; a + d = 0: never.
- **Tick** (0x437ec0): once per picture, at most about 60 per second, time in whole ms (`Script Time` = seconds): players, active ones, then the inactive ones are checked for their range.
- **Messages**: visible from the tick after they were sent, gone after the receiver's script ran. **for each** goes on only while its block ends with 1. **find subset** leaves out the actor itself. **displace** x += sin(heading) len cos(pitch), z += cos(heading) len cos(pitch), y += sin(pitch) len; "absolute" starts at 0.
- **Numbers**: script variables take the type of the last value (int or float); int with int stays int (division cuts off); random = rand/32768 * n, int + 0.5; every comparison is in float with +-0.0001; some properties cap (0 .. maximum).
- **slide value** (0x430820): on a new target starts a slider object and skips its children; when the value has arrived (or 0 seconds: set at once) runs the children. So "slide value {children}" = "when done, do".

### The script machine (`source/runtime/native_mad1vm.h`, test `tools/test/mad1vm.c`)
Works without the game: `mad1vm LEVEL SECONDS [SECOND:BUTTON ...] [auto=MS] [Variable=N ...]`, environment `MAD1_TRACE=2` (behaviour changes), `MAD1_WATCH=ACTOR` (every step), `MAD1_VARS="a;b"` (values at the end), `MAD1_SONG=SECONDS`. Build: see the head of the file. **Lemur Rave runs through**: menu (`3:x 4:x 5:x 6:x 7:x`), song 1, 108 notes; a press 1.0 s after a note appears = 108 perfect, GameScore 50; 0.95 / 1.05 s = 45.7; 0.9 s = 33.8; 0.85 s = all missed; no press = 108 total misses.
More rules found while it was built:
- A script that sets no behaviour starts in its **first** one (394 of 519 scripts rely on it). `print`, comments and switched off records are not in the running script at all.
- **displace** = heading, pitch, length (in this order; the reader had it wrong).
- An object by itself is a *position*; its parts are 1 facing, 2 tilt, 3 roll, 4 heading from me, 5 pitch from me, 6 horizontal, 7 vertical distance, 8 distance in the view. Parts of origin, destination and current speed: 1 heading, 2 pitch, 3 horizontal, 4 vertical. Picked members of a **set** and the property in "subset of" use the full property list instead (`first in subset:0x34` = its ID). (`script_read.py` still prints the wrong word for the first kind.)
- A position as a number = distance from the running actor in feet; as an angle = the direction from me to it; position minus position = distance; a speed as a number = its length; a speed set to a number keeps its direction.
- Buttons are 0/1, sticks 0..100. Frame counters in scripts (12 ticks = 0.2 s for a missed note) expect 60 ticks a second.
- Names no level declares come from the engine: sets players, NPCs, dead, inactive, message senders, my_zoovenirs, sprite active; variables camera, camera position, Current Level, Next Level Auto Load, Play Mode, Active Controllers, Cut-scene Active, Script Time, volumes; messages hit ground/wall/actor, bounce normal, wall normal, jump started, left ground, footprint, ledge nearby, deactivating.

## Playing the first game's scripts inside Mad2 (`source/runtime/native_mad1play.h`)

Lemur Rave runs this way (mode 3 of the minigame mechanism, entry "Lemur Rave" in Quick Play). Parts:
- **Level** = the usual converter (`launcher/storylevel.go`, key `rave`). The area file gets a line `V x y z s`: place in Mad2 = units * s + (x y z).
- **Next to it** (`writeKit`, `launcher/m1kit.go`): `Waterhole.stream` and `global.stream` = objects and scripts as they are, big files emptied; `Waterhole.kit` = "M1KT", version u32 = 1, then parts
  {tag[4], size u32, name[48], data}, little endian:
  `TEX ` w, h, has-alpha, BGRA. `MDL ` counts joints/mats/points/tris/skinned; joints {parent, rest 3x3+place, inverse bind 3x3+place}; mats {texture[32], rgba, first tri, count}; points {p3 n3 uv2, rgba, joint[4], weight f[4]};
  tris u16x3. `ANM ` joints, length, key count per joint, keys {t, q4, p3}. `FNT ` height, letters, map u16[256], per letter {u0 v0 u1 v1, width as part of the height}, texture[32] (in the font file it is 4 bytes after the letters).
  `TXT ` strings with zero bytes between, by number. `SND ` rate, channels, kind (0 = 16 bit, 1 = Xbox ADPCM), data.
- **Figures** are drawn by the runtime itself (points moved on the CPU, old fixed pipeline) with the game's own view and depth, right before the last depth clear of a frame that has 3D before it (= before the HUD).
- **Pictures** over the finished picture (`mad2_mp_hud`), 640 x 480, rule below. **Sounds** go through the shuffleboard's mixer; the song's place comes from where the mixer really is.
- **Camera**: the view matrix of the traversal context is replaced where the field of view is (`native_widescreen.h`: context +0x00 = view, 16 floats, +0x48 = field of view). Writing the camera object (0x6300d450) is not enough:
  the game pulls it back to the player when that one is far away. The player's body is hidden and carried along 5 m in front of the camera (what is far from it is not drawn).
- A camera's heights count from the **ground below** a figure with a model, not from the figure (SkeletonDude stands 184 feet up, its camera's height is 178).
- Built-in groups filled by the machine: `[NPCs]` (everybody at work who is no player; `game_fail`, `Restart Minigame` and the end of a song go to it), `[dead]`, `[inactive]`, `[players]`, `sprite:[active]`, `particle:[active]`.
- Another level is asked for with the variable `Next Level Auto Load` = its number (14 = the map). Out of Lemur Rave that opens Mad2's title, with `mad2_change_level()` (native_mad1level.h, sets `Change Level` like a script).
- **Buttons**: the pictures `xsprite`, `CIRCLESPRITE`, `SQUARESPRITE`, `TRIANGLESPRITE` and the letters & * @ ^ of the fonts are A B X Y of the button set in use (`mad2_icons_button()`).
- **Scenes** (story levels): B / Backspace runs the scripts forward (`mp_ff`, 60 steps a picture) until the scene is over; while a skip is active its input bit is cleared from the script's pad state, so the same press cannot also act as `circle`/talk in scripts that ignore cutscenes (Marty's Escape Camel scene). A camera with a fixed direction looks from the other side than one with a target (`mp_campoint`, +180).
- **A pause keeps messages:** messages are not forgotten at the end of a tick while mode is 3 (`mv_tick`), matching the original (0x437ec0): the third card's `hit actor` message survives its cut-scene pause until the thawed Camel scene reads it. `Button_Prompter` still replaces `[button_prompts]` with `prompt_use-talk_new` when a script sends `O_button_prompt_display`, so in Marty's Escape the Camel's per-tick message hides the card's `TradingCard_X-Continue` prompt there; the retail original does the same.

### Songs, and beat maps between the two games (2026-12-25)
- **Lemur Rave**: song N = script `DG_Rave_Song_0N.AI` of the actor `Song0N_New_Master`. A step is a quarter beat (15 / bpm seconds); every bar is a behaviour of its own ("01 - 0" ...), a step waits until the music has `$timer` seconds
  left. A note = `$catcher` set to one of four buttons and an actor `Note` spawned; to be hit 1.0 s after its picture is there = 1.017 s after the script's step. `GameDifficulty` 1-3. Song 4's script plays recording 5 and the other way round.
- **Mad2**: `Rave_Track_NAME.ai`: beat k is due when the music has (start time - k * `song beat val`) seconds left; the value is L.R (left hand 6/7/8 low/side/high, right hand 4/3/2), `Difficulty` 0-2, -1 = over.
  Traps: tempo and monkey times stand among the same numbers (the start time is the largest one below the recording's length), and Angel's recording is a second longer than its script says.
- **Converter** `tools/rave/`: `m2chart.py LEVEL.bld OUT` (Mad2 -> `.beat`, by following the script), `m1chart.py FOLDER OUT` (first game -> `.beat`, by playing all songs in the script machine), `beatmap.py convert IN OUT` and
  `beatmap.py check IN`. Times stay exact both ways. Buttons are the part that cannot be: nine hand positions against four buttons. 7.3 (both sideways) <-> B; one up, one down <-> X (back: 8.4); more up <-> Y (8.2); more down <-> A (6.4).
  First game -> Mad2 -> first game gives the same buttons; Mad2 -> first game -> Mad2 loses the finer hand positions.
- **Mad2's five songs in Lemur Rave** (`launcher/rave.go`): made when the rave is converted, from the player's own Mad2 (charts from VolcanoRave.bld, recordings from global.arc, Ogg Vorbis as they are, 13 MB). Kit parts `SCR ` (a script made from song 1's
  frame), `SND ` kind 2 (samples u32, then the Ogg file; `third_party/stb/stb_vorbis.c`, public domain, one song unpacked at a time), `TTL ` title. X in the song menu turns the page (`mp_songpage`); points and unlocking stay the menu's.
  Songs 3-5 of the first game had to be bought in its shop; here they are open.
- **First game's songs in Mad2**: the notes run in Mad2 (tried with `RAVE_CHART=FILE.beat` for `tools/content/build_rave.py`, which puts them in the Samba's place), but they are not in Mad2's menu: it would need the recordings in its sound files too.
- Check of the times: play with `MAD2_MP_AUTO=1000 MAD2_MP_TRACE=2`, then `tools/test/rave_times.py LOG FILE.beat DIFFICULTY`.
- Sprite property 10 = drawn width and height (the scripts place the button help with it).
- Tests: `MAD2_MAD1RAVE=dir MAD2_MAD1MODE=3 ... tools/test/run_game.sh NAME Minigame_HotDurian SECS` with `MAD2_MP_KEYS="4:x 5:x"` (seconds since the scripts began), `MAD2_MP_AUTO=1000` (hits every note a second after it
  appears), `MAD2_MP_TRACE=1|2`. Without the game: `tools/test/mad1vm.c`.

**Sprites (Game.exe 0x414d80, 0x4145d0, 0x4509f0).** Attributes of `SpriteObject`: 1 kind (0 picture, 1 number, 2 text, 3 model as a picture), 2 texture, 3 font, 7 own anchor, 9 place, 0xa scale %, 0xb priority (> 127: minus 254; the
smaller, the further in front), 0xd/0xe limit, 0xf model, 5 visible at the start (0x10 is something else), 0x12-0x14 angles of a model, 0x15 parent, 0x16 what comes from the parent (1 place, 2 scale, 4 colour, 8 visible, 0x10 turn, 0x20 priority, 0x40 alpha), 0x17 the
parent's anchor it hangs on, 0x18 tint, 0x19 number of the text. Anchors: 0 top left, 1 top right, 2 top middle, 3 bottom left, 4 bottom right, 5 bottom middle, 6 middle left, 7 middle right, 8 middle. Place = parent's place + (parent's anchor
0x17 seen from its own) + own place * parent's scale, turned with the parent. Colours count double (128 = as it is).
Scripts that ask whether a picture is visible get 0 for one with a parent and flag 8 (Game.exe 0x413c80), so "hide everything visible" leaves it alone and it comes back with its parent (fail panel, leaves on the score bar).
Models used as pictures play animations like figures do (Instructions: Maurice's walk must end before the talk starts).

**Cutscene = the world stands still** (0x4383b0): `cut-scene start` (0/1) and `pause` (3) take everybody out of the running lists except the director (the script owner) and those with "cutscene ignore" (a pause: these too). `control X` lets X go on (0x42cfc0), `cut-scene end` all. While it lasts nobody falls asleep or wakes up by distance. A pause inside a cutscene is one level more. `Cut-scene Active` = mode is not 2 (play). A block under `cut-scene start` runs only when it really started.
**`control X` wakes a sleeping X** (0x42d430); only a removed one is left out. A directed figure is not put to sleep in that tick (the "waits" test comes before the range test).
### Bodies and animations of the figures (2026-12-27)

What the first game's engine does for every figure that has a model (`mv_body`, `mv_pick_anim` in `native_mad1vm.h`; an own, simpler version with its numbers and its order: no pushing, no slopes, a figure is a point with a width):

- **Way**: towards the target of `move to`, flat only (0x4243d0): nothing climbs or dives by itself, height comes from falling, jumping and speeds a script sets. The figure turns with its turn rate first; with move type 0 and 3 it speeds up only
  when it looks at the target within 45 degrees; type 4 goes there without turning. Speeds: ground speed / accel / decel (properties 14, 16, 17), in the air 19, 21, 22; the deceleration is taken off in every tick, also while it speeds up (0x4272a7).
- **Height**: everybody starts in the air and falls (down accel 29, never faster than down speed 28; 0 = it hangs there). Being put somewhere (`teleport`, a displaced place) means falling again from there (0x424950).
  `my.altitude` (8) is 0 on the ground, else at least 0.25 / 12 feet, 9999 without ground below (0x42a1a0).
- **Messages** the engine sends, readable for one tick, also by somebody else who directs the figure with `control`: `hit ground` (once, on landing), `left ground`, `hit wall`, `wall normal` and `bounce normal` (a place that lies in that direction from the figure),
  `hit face trigger`, `jump started`. Walls stop only figures with wall collision (45).
- **Animations**: the last one a script asked for **stays on** (a fallen bridge stays down, a figure that arrived goes on walking until it is told to stand). Only for a **player** the engine picks one itself in every step nobody asks (0x428f7b,
  0x4235b0): ambient when standing, slowest / slow / fast by the two speed limits in the figure's settings (0x78, 0x7c; paces in percent behind them), jump, fall, landings, turning. **`move to` and `move from` count one further than `play`**:
  1 = "leave it as it is", 2 = ambient, 4 = slow (0x4375c6); `turn to` counts like `play`.
  At the target of a `move to` the figure keeps what the block below plays; the gait is asked for only while it is under way (0x4375c0).
- `animation mapping:animation mapping.N = K`: the running figure plays animation K where N - 1 is asked for; read by itself it is the number of the animation that runs.
- `behavior:behavior` is the behaviour the running script is in. Waypoints can be directed with `control` like figures.
- **Boxes** (properties 33-38) turn with their figure and count its movement of this tick (0x448800, 0x451480); a touch is reported to both figures (0x424c40, 0x428360).
- **Models** (`m1kit.go`): a part has the colour and opacity of its material only with geometry flag 0x40, shading only with 0x30 both set (else grey walls and invisible hulls). The topmost frame of a model counts as
  no movement, whatever the file says: the game puts the figure itself there (rings hung 19 feet too high).
- **Texts**: a text picture without a number (setting 0x19) says nothing; text 0 of the table is a real one.
- **Cameras** (placement 0x41dde5, setter of the facing 0x41e870): laziness (12) other than 0 = the camera starts with the heading of the one before, is dragged behind its actor and turned by the scripts through
  `current facing` (17), which works only on the camera in use; without laziness: its own heading (4), plus the actor's facing when "with it" (5) is set, else plus 180.
- **The player** (`mp_pl_in`, `mp_pl_out` in `native_mad1play.h`): this game's body does the running, jumping and colliding with the speeds of the first game's figure (properties 14-29); the figure's script does
  everything else: double jump, kick, claws, roar, mango, slide. Before the scripts' turn the figure learns how the body moves (velocity, `jump started`, `left ground`, `hit ground`), after it a changed velocity,
  facing or speed goes back to the body. X, Y, B and A in the air stay hidden from this game. Which moves are locked is in local variables of the player's script. `MAD2_MP_BODY=1`: this game's character with its moves.
- **Shown is this game's character** (`mp_dress`, `mad2_mp_pose`): standing, paces, jump and fall are its own animations; for everything else (`v->anim` 6 and up, or while the script has the player: Marty's kick,
  Melman's spin, scenes with "NAME Actor") the first game's running clip is carried over to its skeleton in every picture: turn of each joint away from the neutral pose, times this game's neutral pose. The tables which
  joint is which are in `native_mad1rig.h`, made by `tools/mad1/moves/righeader.py` from `launcher/mad1rig.go`. Alex's game skeleton parents `g_head` to the root rather than the neck, so its head translation is carried from the posed neck with the bind offset in `m1_follow` (`native_mad1pose.h`), the same for clips (`m1_apply`) and story poses (`mp_carry_over`). `MAD2_MP_FIGURE=1` shows the first game's figure instead. **The friends in scenes** (`CS_..._Marty`, and those who stand about while another one is played) are this game's too: the converter keeps Waterhole's four `Cutscene_*_Dummy` and four scriptless stand-ins awake deep below the level (lines `K 0..7`, two per animal, `storyFriends` in `launcher/shuffle.go`), and `mp_friends` gives the nearest visible figures of each animal's first-game model to the matching two doubles. The extra stand-ins (`Cutscene_lion`, `Cutscene_Croc_Dummy`, `Cutscene_Moto_Dummy`, `Cutscene_Giraffe_Dummy`) keep their own actor objects but point at the matching `*_Waterhole_Cutscene.mdl` model, because their own models have other skeletons (Lion 58, MotoMoto 69, Giraffe 43 bones against the 75/66/58/55-bone standing rigs). `MAD2_MP_TRACE=2` logs the first posed frame of each double. First-game-only characters (penguins, Julien/Maurice/Mort, cops, guards, lemurs/foosas/crocodiles), a third simultaneous figure of one animal and the first-game-only shuffleboard riders stay first-game figures. This
  engine makes figures nearer than 15 feet to the camera see-through (`TFBTransform::getProceduralFade`) except under its own cutscene cameras; `source/patches/AlchemyCommonLib.near.edit` leaves that out while a camera of the first game's is on.
- **Shadows** (`mp_shade`): the figure's own triangles, laid flat on the ground along the light, each spot darkened once (stencil); a soft round spot where the depth buffer has no stencil. Property 51 = none.
- **Coming of Age** needs more collision than Waterhole has room for: `roomierHavok` (golflevel.go) puts a longer copy of the Havok block into a section of its own.

**Routes** (`move to X.[waypoints]`, 0x4373a0): the figure keeps group, next marker and direction; markers already reached are passed in one go, from the start only when the group is another one or was changed.
**Found groups** (`subset`, `within .. of ..`) are in ascending order of what was compared: first = nearest (0x43ca30).
**Sounds**: property 3 = percent complete, 100 when not playing; 4 = seconds left; both only for the figure that started the sound (0x418750, 0x418860). `play sound` while this figure's own is still running does nothing (0x418fb0), except when the sound has attribute 13 (may overlap) and not 7 (loop).
**Slides** run on their owner's clock, which stands still while the owner is frozen, waits or is being teleported (0x435ac0, 0x429c37).
**"last in $X" / "first in $X"** of a variable that holds a figure (not a set): the *place* the figure had when it was put into the variable, a copy inside the variable (setting 0x43bbe0, reading 0x43c68c + 0x43bb60). `displace last in $X` moves that copy, never the figure; without the mark `$X` is the figure itself. A bare place put into a variable gives only the copy, no figure.
**Touching**: two boxes that meet send each other `hit actor` with value 0, at most one waiting message per pair and tick (0x43b000, 0x42f660). **`camera:camera`** = the camera in use, filled in by the engine.
**Headless player** (`tools/test/mad1vm.c`): `"T:>Name"` walks to an actor from second T on, `"T:~Name"` stops 6 feet before it, `"T:=Name"` puts him there, `T:square` presses a button; solid figures stop him, walls and ground do not exist. `MAD1_NEAR=x,y,z,r` lists the actors around a place, `MAD1_VARS` also takes actors. First objective of King of New York: `vm kingofny 60 "Game Running Time=1" "3:>Powerstone_Marty_00" "10:>Powerstone_Marty_01" "18:>Powerstone_Marty_02" "30:~Door_marty_Kick_01" 36:square "42:>Marty_Checkpoint03"` (the variable skips the opening).
**"control X (its script waits)"** (0x4319b0, 0x42d440: byte behind the reference = 0) makes X's own script leave out its next turn; renewed every tick by whoever directs. The same byte ends `spawn actor`. A teleport that takes time does the same until it is over (0x429a80); so does the step from player to ordinary figure (0x437fa7).
**`remove X`, then `exclude X`** is common: something removed counts as nothing everywhere else, but it can still be taken out of a group (else lists never empty; the bonus count after a song ran forever).
**Two values behind each other** (`slide a to b over c`): where one has a second term is not marked; an operator byte 2 followed by the number of a script variable is not "times" but the next value (`mv_two`).
The rave level is not brightened like other night levels; faces with the material `shadow` (see-through) are left out in all levels, they would be black patches.

- **Particles** (`CFXPartSpray` objects): the launcher keeps their sprite textures in the kit; the runtime reads every particle's properties (rate and spread, life, velocity/gravity/drag with their end values, start/end colour and size, emitter spread, angle x/y, visual radius, cutscene ignore), its emitter matrix and texture, and updates/draws the live ones as camera-facing textured quads. Scripts can spawn, reset, remove and control them like any other actor. The engine's sprites are an approximation of the original's blending/orientation and have no collision; headless story/rave runs draw the fires, water and smoke without crashes.
- **Two-player Lemur Rave**: each gamepad has its own buttons/sticks and connected state (`controller:controller 2.connected` needs a second real controller or an explicit test script); the keyboard belongs to player 1. The shop's two-player unlock is opened with the three songs. Both players' notes, catchers, HUD and scores run from the original scripts; headless scripted runs selected 2 Player in the menu and produced perfect hits for both players.
- **Story saves** (`native_mad1play.h`, `native_mad1vm.h`): story levels emulate the first game's `MemCard` verify/auto-save protocol and atomically write their 64 `LevelHub` globals (`MAD1SAV1`, FNV-1a checksum) to `MAD2_SAVE_DIR/first-game.sav`. Starting a story level loads that save before its own stream, so the scripts' restore scripts and checkpoints work across sessions. Finished levels clear `new_level_just_unlocked?` and save before loading the next level; a lost last life keeps the live globals (five lives, checkpoint 0, coins/progress) for the same level without overwriting the card. Minigames do not use the story save; missing/corrupt saves are ignored, and a read-only save folder logs the error and keeps running. Each launcher story entry still has its own save folder (`first-game-saves/<key>`); transitions inside one session share it.
Known differences: models as pictures are lit a little differently; particles approximate the original effects; each story entry's save folder is separate; real controllers/console play remain untested.

**`reset X`** (0x431520, 0x42e700) puts a figure to sleep where the level file has it, with the properties and ranges from there; its range wakes it and its script begins anew. A clone goes away for good. Falling asleep out of range gives
back place and properties too, `remove` only the properties (0x42bca0). Scripts end minigames, respawn peppers and clear stand-ins of scenes away with it.
**`teleport`** (0x435610) moves first and works out "facing X" afterwards, seen from the new place. The body is moved by the game's own "set position" (`dr_put`); a body at rest does not notice a place written into it.
**Command table** of the original: 0x5cd800 to 0x5cfa00 in Game.exe, one table of functions per command and property: slot 0 returns its name, slot 13 (commands) runs it. E.g. reset 0x5ce450, teleport to 0x5cee14, play animation 0x5ced1c.
**Face trigger**: the triangles of the collision world (`*_Col`, 8 bytes each: three corners, then a number that is the material elsewhere) carry flags in that number: 1 = whoever stands on it hears `hit face trigger` every tick (water, slippery ground; 0x422dfd), 16 = for the camera (0x41face), 32 = not known. The kit has them as part `FACE`.

**Who hears of a touch** (0x448c14): `hit actor` comes only from figures with a model; a trigger without one hears of others, but nobody hears of it. Two without a model never touch, and somebody who hangs on a joint does not touch its carrier.

**`message value` with a property** (`message value.34`, the number is hexadecimal: 0x34 = ID) is that property of whoever sent the message, also with a component behind it (`message value.7:1`); as a value it is the number sent, and with a component only (`message value:4`) the place where it happened. In object contexts (the target of `control`, `send ... to`, `remove` and `reset`, the target of `check fov`, and `spawn ... at` / `teleport to`) a plain `message value` is whoever sent the message, as in `ME_Pigeon.AI`'s `control message value` roar cone.

**`[message senders]`** belongs to whoever is "my" at that moment (0x43bb70, called by `control` and `spawn`): Alex asks inside `control $my claw swipe` whom his claws touched.

**Headings are read as 0 … 360** everywhere (figure 0x42b8f0, heading from me 0x4404c0, camera 0x41e6d0). The street corners compare them (`>= 270`) to find the running direction.

**`move from my`** (the own place) = straight on in the direction the figure looks, without the distance check (0x4377f7, 0x424437). More than 50 scripts use it.

**Scripts that move the player:** `move to`/`move from` work for the player too (warps: the last steps in, the first steps out), as a push on this game's body. A teleport cancels the move that was under way. **`move type` 1** (slides): the
speed the scripts read has the slope of the ground in it, and what they push into the ground goes along it. On a slide the camera's heading is the way the player really goes: the scripts take it from a helper figure that runs behind,
and that one gets lost on the banks here.

**A sprite by itself with a component** (`sprite:X:content/location/scale`, 1/2/3) is its heading, tilt and roll (SpriteObject 0x14, 0x13, 0x12), not the property of that number: pictures of type 3 are models that turn.

**Ground outside of the areas** (groups under 150 triangles, not built as Havok ground): kit part `GRND`. The plane of the arcade game flies 230 feet above two triangles and steers by `my.altitude`.

**`create variable behavior:$x`** (`::user::behavior`) is a reference to a behavior, not one of its own: `$x -> behavior:behavior` remembers where the script is, `set behavior behavior:$x` goes back there.

**Attach points** = set 5 of the model object (`CTFBModel`; set 4 = how many), 64 bytes each: [1] kind (0 = `[attach points]`; 1 and 2 = `[turrets]`, not done), [3] index (`:1`), [4] joint, [7] heading, [8-10] offset, [11] roll, [12] pitch (0x42e2a0, 0x42e0c0). Matrix = roll, pitch, heading, offset (0x40a4c0), then the joint's in the running pose, then the figure's. A figure with a body that is teleported to one **hangs on it** from then on (0x42b250, 0x426460): it takes over the whole matrix (its own scale is lost, its heading comes from there, it neither falls nor runs) until it is teleported elsewhere, reset, or the other one is gone. `mv_hooks`, `mvh_hooks`, `mp_matrix`.

### Players that are none of the four animals (2026-12-27)

- "run as player controller N" makes any actor the player: the penguin of Penguin Mutiny, the tank, the crane, the plane, the giant Mort. The stick moves such an actor in `mv_body` (native_mad1vm.h) by the first
  game's rule (0x42914f, 0x4273a8): direction from the camera; turn rate times the stick's square times the angle / 45 (0.1 to 1); top speed times the stick times (180 - angle) / 180; types 0 and 3 stand still until
  they face the way, type 0 stops when it turns round. A "move to" of the script in the same tick goes first, or scenes that move the player hang (the jungle's opening did). Penguins and the giant Mort have a body of
  this game that follows (`mp_owner`), the others are moved by the script machine alone; all of them always have the first game's camera.
- Walls are felt at the middle of the figure's box, at least 14 units up, lower for things less than 2 feet high (the walls of the tank game are 1 foot high). Figures the stick moves in `mv_body` also stop at others
  marked solid (property 44; the fort), and both get "hit actor". The four animals and the penguins do not yet: this game's body moves them.
- Global variables have a type in the level file: 1 behavior, 2 actor, 3 and **5 camera**, 4 sound, 7 sprite. A camera command can name such a variable ("Original PRE- Camera in Use"): the camera in it is meant.
- Models with exactly three joints were read one float off per joint: newer skin data has 12 bytes behind the matrices, as many as three times the 4 bytes in front of each matrix in the older kind. Told apart by the
  list of used joints, which only the newer kind has. `lock.dff` of Penguin Mutiny filled the picture with grey planes. To find such things: `MAD2_MP_TRACE=2 MAD2_MP_DRAWN=2` lists every figure drawn, with its model,
  place and reach, every two seconds.

## Looks, scenery and speed (2026-12-24 night; `golfVersion` 7, `storyVersion` 6)
This section corrects older entries above: no 72/73 % brightness, no brightened night levels (only "coming" keeps its lift of 26), see-through things are blended for real (glass.go) and no longer left out.
- **Colour of the first game** = picture x baked colour x material colour x 2 (calculated 187, measured 186). Vertex alpha counts only in the world called "Trans". Ground of two layers: each layer has its own light, mixed by the layer's alpha.
- **What lights a Mad2 world is not the DirectionalLightInfo** (that is for figures and leaves) but named values in the level (`igFloatValue`/`igVec3fValue`, value at +8: `ambientLevel, contrast, lightColor, fillColor, fillAngle, ambientColor`...; the first group in the file is the world's), and per material `TFBMulti.psp_normalMapFactors` (+0x20: x ambient, y contrast). `evenLight()` makes them neutral, so the baked colours arrive unchanged; before that everything had Waterhole's evening tint.
- **Repeated scenery** (plants, lamps, benches, houses) is one RenderWare clump per level named `*_Inst`; it was missing: golf 1387 placements, street 845, rescue 2091 (612 000 triangles). The last two numbers of extension 0x800000fd are fade distances (not used).
- **Pictures**: only the level's own pictures and those of figures never seen are overwritten (`storyFree`); otherwise Alex turns white.
- **Golf**: extra data sections like the story levels (one section holds 16 MB); sky dome radius 1250 because it does not follow the camera; bus and sawhorses with collision, toads as pictures.
- **Shuffleboard jitter**: the puck moves in steps of 1/240 s, the picture does not; about every 20th frame it jumped 6-10 cm against the camera. Now drawn between the last two steps (`sbg_seen`, drawing only, results of a toss unchanged) and the camera is carried along with the puck. Now 0.2 mm at 60, 144 and 165 fps (`MAD2_SB_LOG`).
- **Speed of converted levels** (`golf.go`: `cutMesh`, `trees`): all boxes of the drawing tree had been opened to +-10000, so the whole level was drawn always. Now meshes are cut into pieces that lie together (at least 40 m wide, 150 triangles) and every node gets the real box of its meshes. The number of pieces is limited by the donor's free meshes of a kind.
- **Speed of the first game's figures** (`native_mad1play.h`): each part of a figure copied all points of the whole figure to the driver (`mp_pack` sorts them by material now); figures beside the picture are skipped; skinning works on four numbers at a time.
- How far a figure reaches is measured while it is drawn (`reach`, at least one drawing before it may be skipped): the stored points alone say too little, the ring and the janitor's cart would have vanished at the edge of the picture.
- `mp_free()`: files, unpacked sounds, pictures and sorted points of the level before are given back when another opens (Lemur Rave lost over 42 MB with every start; a 32-bit game). Checked with Restart in the story level: memory stays level.
- The unseen body held during scenes sank a little every frame (offset measured anew each time); now measured once.
- Still open there: about 2 ms per frame of Havok in scripted scenes. Suspect, not proven: the game's own camera testing for walls (`CamPhantomTest`, 0x5a033c90) although the script's camera is shown.

Median frame, uncapped, 1920x1080, render scale 2, quality high, same machine:

| scene | before | after |
|---|---|---|
| Waterhole (unchanged, for comparison) | 3.23 ms | 3.25 ms |
| Jungle Rescue walk-around (`rescue`) | 4.61 ms, 215 fps | 2.35 ms, 418 fps |
| Street Chase (`street`) | 4.24 ms, 233 fps | 2.41 ms, 409 fps |
| King of New York walk-around (`kingofny`) | 5.42 ms, 183 fps | 2.80 ms, 349 fps |
| Shuffleboard, Pool | 4.94 ms, 200 fps | 3.16 ms, 311 fps |
| Golf, Street | 3.31 ms, 297 fps | 2.45 ms, 401 fps |
| King of New York with its story (`kingofnyplay`) | 16.8 ms, 64 fps | about 8-9 ms, 112-125 fps |

## Two faults the first players found (2026-12-26)
- **Shuffleboard pucks turned invisible**: depended on the save. Six of the figures (three of the six pucks among them) are borrowed cutscene actors of Waterhole's set "Croc Bombing", and its script `Starting Cutscene.ai` removes that whole set once the crocodile boss is beaten (`CrocBoss_Beaten`; flags +0xa0 = 3 instead of 1, no body at +0x160). `storyNoSave` in `launcher/storylevel.go` skips that block in the converted shuffleboard and Lemur Rave, and keeps `SaveInfoManager.ai` from applying the lists of the level played before. 1.0 beta 2 rc1 had raised the drawing distance instead, which was not the cause. `native_mad1shuffle.h` also keeps the figures it has when it searches again: moved ones were never found a second time.
- **Golf ball stuck in a teleporter's exit**: Ball Slow or Ball Stop held there stopped the ball inside the tunnel. For up to 2.2 s it now keeps its speed along the exit until it is 3.8 m out (`mad2_mgx` in `native_mad1golf.h`; the tunnel of hole 1 is 2.9 m long). Test: `MAD2_GOLFHOLD=1` holds B from the teleporter on, 2 = the same without the fix.

Not there yet: golf water is not see-through; seagulls, dragonflies, moles, butterflies, bats; shuffleboard's figure in the ring, eel, torches, the number rings at the sides, cutscenes.

## Marty's kick as a cheat of its own (2026-12-26)
`Cheat_MartyKick` gives Mad2's own Marty the first game's back kick; First Game Marty is not needed. All in the level script `Player_Marty.ai` (`tools/content/build_kick.py`), states 1 turn, 2 slide, 3 hit, 4 end, about 0.6 s together. The hit gives the reactions that spin, roar and butt bounce already cause.

### Rigid models and solid figures (2026-12-27)

- **A rigid model has one frame more than its animations have joints** (the topmost, which has no number). The kit now lays the joints out by the model's own joint list (HAnim hierarchy), in its order; frames without a number hang on the
  nearest joint above, or come after the joints if there is none. The count of joints is in the model's fifth number, shifted left by 8 (0: all of them). Before, every animation of a rigid model was thrown away. What is left with other
  counts are mouths (`..._face_*.subanm`: only the joints of the face), not played yet.
- **Solid figures that stand in their place** become part of the level's ground (`launcher/solids.go`): gates, doors, stalagmites, platforms, webs, parked cars ... The figure's own settings decide, as in the original: flag 1 = solid (scripts
  switch it: `my.solid`), flag 0x200 = with the faces of its model, else with its box. Left out: the players, walking figures (a skin without 0x200), figures without a model, and what is made to be moved (flag 4 without 0x200: garbage to
  kick; tanks). Each gets its faces once per pose its animations hold, at their real places, since Havok's search tree is made for these; an animation that goes somewhere counts as "nothing in the way" while it runs and as its last pose
  after that. The runtime (`source/runtime/native_mad1solid.h`) moves the points of the sets that do not fit 1000 m down. A figure that is more than 6 units from its place is not in the way. Lines `G` and `S` in `Waterhole.area`.
- A model object names its files in any order (animation or model first): the model is the first `.dff`.
- **Crawling and sliding**: the scripts make the player's box flat (`my.box h`), `mp_crouch` makes the capsule of the body flat with it (1.65 m to 0.56 m) and lets it up again only where a ray finds room above.
- Test: `MAD2_MP_WALK="217:=-474/540/86;219:60/-66"` puts the player to a place (units of the first game) and walks on from there.

**How far a message is** (`check message M from X >= N`, 0x42f260, 0x42f770, 0x43fff0): a message keeps the place where it happened. Compared is the distance in feet from there to the receiver, minus the value that was sent. `hit actor > 0` is any touch, `<= 10` one within 10 feet. A touch happens in the middle of the receiver's own box if the boxes met before, else about where they meet (0x448800). Every script can read a message for the whole tick after it was sent.
**Who is seen in a scene** (0x42c054, 0x424a00, 0x44ec30): a scene that starts takes everybody out of the picture whom its script does not direct; `control X` brings X back, the end of the scene all. A pause leaves them standing.
**The light of a guard** (`mp_cone`): figures that are "on radar" (46) have a patch of light on the ground: length property 40 in feet, colour 43. It ends at walls.
**Saving**: story levels have an emulated memory card (`MAD2_SAVE_DIR/first-game.sav`, see above). `prompted_to_insert_memcard?` is 0 for story levels and 1 elsewhere (minigames still go on without saving); `MemCard.status`, `MemCard.auto-save` and `IO_Error` answer the way `SaveGame_Master` expects, and the write is atomic with a checksum. A malformed save is ignored rather than partially applied. Test hook: `MAD2_MP_SAVE_AT=s` asks `SaveGame_Master` to save once; `MAD2_MP_LOST_AT=s` / `MAD2_MP_WON_AT=s` simulate the scripts asking for a lost/won transition once.
**"Global / Level Placement Removed"** (0x42f370, 0x42f3f0, asked by 0x42f470) look like variables, but they are a mark of the figure that runs the script (`gone[0..1]`): for the whole game / for this level. A marked figure that is removed is not among `[dead]` (0x437e93), so the "reset everybody" after a lost life leaves it alone; `reset` by name still brings it back.

**A reference set to "message value"** (`$X -> message value`) is whoever sent the message, not the number that came with it: the fish a fish ran into, the actor a hook hangs on. **`Next Level Auto Load` = 14** is the first game's map. An end of a level raises `furthest_level_unlocked` first; a lost last life and the guards of Penguin Mutiny do not. Here the first leads to the next level (line `N key` of the area file), the second to the same one again.

**Areas side by side.** The parts of a level are up to 1.6 km apart in the first game (often far below each other) and stand next to each other here, so scenery of one can be seen from the next. Where that is
plainly wrong the converter fills those triangles in a pass of their own (`night` in launcher/storylevel.go) and writes a line `H x0 y0 z0 x1 y1 z1 corners triangles` to Waterhole.area: the runtime draws that
mesh only while the camera is in the box (`mp_hidden`), and knows it by its size (`golfDonor.single` makes the sizes differ). So far only Mysterious Jungle's night dome. Skyscrapers, the battle's rocks and others
also reach over (60 to 500 m) but look like background. Conditions on a level's key must use `lv.of("...")`: the story is played as "jungleplay" and so on.

**Falling out of the world** (`mp_lost`): a player who has fallen for 2.5 s with nothing within 100 m below is put back to where they last stood still for half a second (log: "fell out of the world"). The levels have a floor far below (about -270 m), so "no ground at all" would never be true.

**Tests that play by themselves:** `MAD2_MP_TOUR="START:STEP:FIRST"` (from script second START the player is put on one checkpoint, card, teleporter or trigger after the other, STEP seconds each, the first FIRST left out; the log says which and at what picture), `MAD2_MP_FISH=1` (fishing; `=4` begins with the things to fetch), `MAD2_MP_ACE=1` (plane game), `MAD2_MP_COPS=1` (cop game; a target name instead of 1 only uses targets containing that name and moves a cop to it, e.g. `Cop_Freight_Elevator_00`; `Pretzel` triggers `cop_game_pretzel_cart00`), `MAD2_MP_VARS="name=value@55"` (a script variable at a second of the script).

**"check fov"** (angle, width, target, comparison, range, seen): the first three values may have a second part, so a record can be cut in more than one way. A value with two parts always begins with type 2 (a variable); with that rule every record of all levels has exactly one cut. Before it 20 of them were read wrongly (target "controlled" as the distance -32768).
