# Unused Duty Free costumes (investigation 2026-12-20; restored and packed 2026-12-21)

## Penguin Hats (2026-12-22, in `patches/new-cheats`)
- The hats of Penguin Safari (`Penguin_Hat_Straw/Leaf/Branch/Rock.mdl`) for the penguins of other levels (since 2026-12-23 one costume per penguin, `Cheat_Hat_*` internal costume flags; no longer cheat codes or Toggle rows since issue #1), `tools/content/build_hats.py`. Variable `DF_Penguin_Gear`
  (cut; global list 1320, already in `PurchasedItems` and `SaveGame`): 1 = bought, 2 = worn. Shop item and pause page: `build_shop.py`, `pausepage.py`, names in `texts.py` (`NEW_COSTUMES`).
- Convoy uses the same penguin models as Safari, and each has the BoneAttachInfo `Hat` (checksum 816492224). Every penguin gets a copy of Waterhole's `Clothing_Alex` actor + script (item on when the
  variable is 2, opacity follows the wearer, goes away with the wearer). Models, actors and script ops are copied **between levels**: `igzappend.Job` does that (`igs.py` splices them since today).
- Skipper: `Jeep_Skipper.ai`. The others share `Penguin_Script.ai` and are told apart by the number it tests itself (3/7 Private, 5 Kowalski, 6 Rico). Spliced in after the "already won: remove" test.
- Also worn in Fix The Plane (Skipper at the start and in the outro, Private at the two monkey barriers) and Waterhole (Private at the airplane gate; `Kowalski_dummy` beside him is a stand-in that is never seen, left alone): table `LEVELS`.
- Not worn by cutscene models without a `Hat` node (`Skipper_waterhole.mdl`, `skipperCS_FixThePlane.mdl`, `Skipper_Waterhole_Cutscene.mdl`, `private_fishing.mdl`): some cutscenes of those levels show
  them without. Prepare To Launch, Dam Busters and Brave New Wild were not looked at. Nodes could be added like the crown's.
- Seen in game: Convoy all four hats; Fix The Plane Skipper and Waterhole Private in close-up (same fit as in Penguin Safari). Not seen: barrier Privates, outro Skipper. Convoy after buying in the pause menu + Restart (New Game path) and by variable; nothing without the purchase; Duty Free item with icon, Buy, Use? On/Off, Sold Out. The purchase is in the save file.
- Trap: a level booted directly has no `loaded level`, so Restart saves and then hangs there. Test Restart from the title: `REDIR="IslandFever=ConvoyChase" tools/test/title_keys.sh`, New Game. `tools/test/mods/ring.lua` walks the player around given points.

## Julien Crown (2026-12-21, in `patches/new-cheats`; new item, no platform ever had it in a shop list or a level)
`tools/costumes/restore_crown.py` + `patch_crown_pak.py`. Pack entries: DutyFree level.bld + its 7 paks, Wooing_Gloria level.bld.
- **Shop** (`restore_crown.py shop DF.bld OUT.bld`, on the costume DutyFree): Apparel list gets `items += lemurLoot_item_CardMatch_2`
  after the Mustache (that StringInfo is unused: Card Match never reads it and no list adds it); a clone of the Rites Hat display
  block with icon -> new SpriteInfo `Item_Icon_c_Julien_Crown` (the Fruit Hat icon, model `Julien_Crown.mdl`, scale 500 instead of
  180, added to set `Item_Icons`), cost -> the shipped `cost_c_Julien_Crown` (10), item var -> `DF_Julien_Crown`. Pak string 54
  ("Card Match - bonus card 2") renamed per language (`Julien Crown`, `Kroon - Julien`, `Couronne de Julien`, `Julien - Krone`,
  `Corona di Julien`, `Corona de Julien`, `Juliens krona`; same size, space padded; the shop centres it fine).
- **Level** (`restore_crown.py level LEVEL.bld DF.bld OUT.bld "<Julien script>"`): Julien has no clothing script anywhere, so the
  level's restored one-item `Clothing_MotoMoto` actor + script are cloned as `Clothing_Julien` (DF var -> DF_Julien_Crown, checksum
  -> crown), `Clothing_MotoMoto_Mustache` as `Clothing_Julien_Crown` (model -> clone of DutyFree's `Julien_Crown.mdl`), and Moto's
  `OpSpawn(Clothing_MotoMoto)` block is spliced into the Julien script's start-up. The node `dutyfree - crown` (g_head) is only on
  the base `Julian.mdl`; level models with the same body (`Julian/Julian.ma`), e.g. `Julian_WooingGloria.mdl` (only `*root*`), get a
  clone of it appended to their BoneAttachInfoList. Done for Wooing_Gloria's playable `Julian` (`WG_Julian.ai`).
- **Attach checksums are the engine's string hash of the node name** (`ihash` in `ps3keys.py`, the same function as the external
  keys): `clothing - hat` 174287004, `clothing - snorkel` -642111728, `clothing - sunglasses` 1694439633, `clothing - swimweartop`
  -1387985195, `clothing - swimwearbottom` 593843567, so `dutyfree - crown` = -684330090. (Foam Finger / Witch Doctor / Mustache /
  cap nodes have other names than the ones tried; `ihash` was wrong until 2026-12-22 for names whose length is 3 more than a multiple of 4,
  so such names are worth another try. The crown and the seven nodes above are not affected.) `DF_Julien_Crown` key = ihash('global.bld.1313GLOB_ASSET1313') = 0x7E51C3EE
  (global top-level index; its neighbours 1312/1314 give the known Swimwear/Marty Hat keys).
- **Splice bug found on the way**: `OpUserBehavior` +0x28 holds its own pc (`thisPC`, the only such field). The first shop build
  rebased only branch targets, so every later behaviour had a stale thisPC and pressing A on any Apparel item crashed
  (guest eip 2a0088e6). `restore_crown.splice` rebases it; `restore_costumes.py` only splices `Clothing_*.ai` scripts, which have
  no OpUserBehavior (checked), so the costume levels were not affected.
- **Seen in game** (frames `reports/costumes-2026-12-21/crown_*.png`): last Apparel item "Julien Crown" with its icon; Buy 10 Coins
  (520 -> 510), Use? On; `DF_Julien_Crown` 0 -> 1 -> 2 (coin probe). Wooing_Gloria with `start_point` 5 (photo shoot; Julian only
  starts after that section's intro cutscene): playable Julien wears the crown (`crown_wg_julien*.png`), and has a bare head in the
  same frame with the var not forced (`crown_wg_julien_head_off.png`); probe: Clothing_Julien_Crown spawned (obj 1 -> 5).
- **Not done**: NPC / cutscene Julien in other levels. Many actors per level (IslandFever: `Julien`/`_JulienNPC` IF_Julien_NPC.ai,
  `BirdAttack_Julian`, `PowerKicking_Julian`, cutscene ones without a script; FixThePlane `Julian` Julian_TestPilot.ai), and only
  Prepare2Launch / Waterhole have the Moto donor script; the rest would need a cross-level donor clone.

## Restoration (2026-12-21, in `patches/new-cheats`)
All 5 cut items, including the PS3-only swimsuit bottom, are back: buyable in Duty Free -> Apparel and spawned in the 13 clothing
levels when worn. Everything is generated by tools (no hand edits); the pack's 14 entries (DutyFree + 13 levels) are deltas against
retail, built on the new-cheats versions where new-cheats already changed the level (DutyFree, BraveNewWild, FixThePlane,
IslandFever, RitesOfPassage, VolcanoRave, Waterhole), retail otherwise.
- **Shop**: 5 cloned `OpChangeMembership(items += lemurLoot_item_*)` ops in the Apparel list, each right after its character's
  shipped item (Finger, RitesHat, Snorkel, Swimsuit, Sunglasses, Marty_Hat, DrGear, Clockhead, Mustache), built on the new-cheats
  DutyFree by `bash tools/costumes/build_shop.sh df/level.bld df_shop.bld WORKDIR` (4 igzedit passes, backwards from pc 329;
  reproduces the packed file byte for byte).
  The item display blocks, icons, costs, texts and the Clockhead/Witch Doctor exclusion already existed. Seen in game: the list
  shows all 9 in that order with their models, and buying the Gloria Swimsuit (10 coins) then "Use? On" moves
  `DF_Gloria_Swimwear` 0 -> 1 -> 2 (2 = worn, what the level blocks test).
- **Levels**: `tools/costumes/restore_costumes.py LEVEL.bld DUTYFREE.bld OUT.bld --bottom BOTTOM_SRC.bld [--only "Fruit Hat,..."]`,
  then `tools/costumes/check_restored.py OUT.bld --expect "Fruit Hat,Swim Top,Swim Bottom,Visor Cap,Clockhead,Mustache"`
  (lists every spawn block with its DF var name, checksum, template and model; fails on a wrong var/checksum, a missing per-frame
  line or an out-of-range branch). Per item restore_costumes clones the shipped sibling's clothing actor (renamed, model -> a
  clone of the item's DutyFree model) and its spawn block, retargets the clone's DF external (shipped var -> cut var) and its
  attach-checksum literal, and splices it into `Clothing_<Char>.ai` before the shipped block. Pairs: Fruit Hat <- Foam Finger,
  Swim Top/Bottom <- Snorkel, Visor <- Sunglasses, Clockhead <- Witch Doctor. Moto's PC script has no block at all, so the
  Mustache borrows Alex's Foam Finger block, or Gloria's Snorkel block in levels without Alex (HungryHippo, Watercaves,
  Wooing_Gloria), plus the per-frame `SET [mustache...] = [target...]` line. Generic appender: `tools/costumes/igzappend.py`.
  Items per level = exactly the PS3 list below (Fruit Hat 10 levels, swimsuit 12, cap 8, Clockhead 10, Mustache 6).
- **Swimsuit bottom (PS3 port)**: `tools/costumes/port_ps3_bottom.py PC_DUTYFREE.bld PS3_LEVEL_LE.bld OUT.bld` (PS3 Waterhole
  after wii2le) clones the PC top model (`Gloria_Swimwear.mdl`) as `Gloria_Swimwear_Bottom.mdl` and swaps in the PS3 bottom's
  mesh, bounds and textures; OUT is the `--bottom` source. Facts it relies on (checked on the top, which exists on both):
  - Vertex format identical on PS3 and PC: 56-byte stride, float2 uv @0, float3 pos @8, normal @0x14, tangent @0x20, binormal
    @0x2c. PS3 data = PC data with each 32-bit word byte-swapped (uv/pos/normal match the PC top exactly; tangent/binormal differ
    slightly, an exporter difference). Indices 16-bit, byte-swapped. Bottom: 1292 verts, 1728 indices.
  - Textures are linear DXT on both; PS3 data = PC data padded to a multiple of 128 bytes (Starfish NORM/SPEC identical after
    cutting). igImage2: +0xC dims (w<<16|h), +0x10 (mips<<16 | 1), +0x18 format external (DXT1/DXT5), +0x24 memory handle.
    Bottom textures: `Crab_Swimwear_AH{,_NORM,_SPEC}.png`, 256x256, 7 mips (DXT1/DXT5/DXT1), same material layout as the top.
  - igGeometry +0xC igAABox, +0x20 igAttrList -> igGeometryAttr (+0x10 vertex buffer, +0x14 index buffer; buffers: +8 count,
    +0x14 memory handle).
  - wii2le leaves chunk payloads other than section 1/TMHN big-endian (class sizes, external keys): byte-swap them to parse.
- **Section 1 budget**: offsets are 24-bit (16 MB). Cloned memory-handle data (vertex/index buffers, images; ~1.6 MB for all six)
  goes to the data-pool section (flags 0xf) with the most room (TMHN ref = pool<<24 | offset, pool = section - 1), so section 1
  grows only by the object graphs (~0.25 MB for six). Falls back to section 1 when no 0xf section has room (Prepare2Launch,
  RitesOfPassage; both still fit: RoP 0xC795AC -> 0xE3CAC8). `IGZAPPEND_HANDLES_SEC1=1` forces the fallback (debug).
- **Archive writer bug found on the way (fixed in `launcher/iga`)**: any archive rewritten by `mad2repack2 replace` or the
  launcher crashed HungryHippo on load (fault 0x12826398), even with an unchanged level.bld. Cause: IGA chunk rows live in three
  tables (4/2/1-byte rows) and the engine picks a file's table from its decompressed size (< 0x80 sectors -> 1-byte, < 0x8000 ->
  2-byte, else 4-byte; true for all 102 retail archives), while the writer put every pak in 1-byte rows; HungryHippo's ~300 KB
  paks need 2-byte rows. The writer also dropped the "stored raw" chunks (row high bit clear). Fixed + regression test
  `MAD2_GAME_DIR=<retail> go test ./iga` (repacks every retail archive unchanged; header and file table byte-identical).
  `mad2repack2 replace` still has the bug: test with launcher-built archives (`--make-patch` + `--prepare` with a scratch
  `XDG_CONFIG_HOME` and `--root`), not rp-built ones.
- **Tested in game** (launcher-built archives, probe mod forcing all 9 apparel DF vars to 2, counting live objects per template):
  Waterhole: Fruit Hat, Swim Top, Swim Bottom, Marty cap and Clockhead each gain spawned instances like their shipped siblings
  (obj 6 vs 5). Wooing_Gloria: Mustache obj 6 vs Snorkel 6 (Moto is barely live in Waterhole). HungryHippo loads (no clothing
  spawns there, not even the shipped Snorkel). Then every one of the 13 levels and DutyFree was started directly from the
  launcher-built override (byte-identical to what `--prepare` writes for the user): all load, no crash. Where a character's
  clothing is live at the start, the new items match the shipped sibling (e.g. MartyRace cap 14/Sunglasses 14, VolcanoRave and
  Watercaves Mustache, BraveNewWild all 5 = 5).
- **Checked by eye** (the game's own backbuffer, `MAD2_D3D_DUMP_BB=1 MAD2_D3D_DUMP_BB_AT=<present> MAD2_D3D_DUMP_BB_DIR=...`, pad
  input from `MAD2_PAD_SCRIPT`; frames in `reports/costumes-2026-12-21/`): Fruit Hat on Alex and Marty's cap (Waterhole intro and
  gameplay), Clockhead on Melman's head with Witch Doctor not worn (VolcanoRave intro, `vrnowd*.png`), Mustache on Moto Moto (VolcanoRave intro), swimsuit top on
  Gloria's chest (Waterhole, Wooing_Gloria intro and gameplay), shop list/buy/use (DutyFree).
- **Swimsuit checksums were swapped in the first build** (fixed): the PS3 `Clothing_Gloria.ai` sets 593843567 before spawning
  the bottom and -1387985195 before the top. Swapped, the top hung off g_pelvis inside her belly and the bottom off g_spine_03,
  so only shards poked out of her chest. Nodes: `clothing - swimweartop` -> g_spine_03, `clothing - swimwearbottom` -> g_pelvis,
  identity offsets on both platforms. Checked equal on PC and PS3: node bone names, node matrices, and the Gloria body
  vertex bounds; PC bind pose of those bones has identity rotation (PS3 bone positions not dumped).
- **Swimsuit bottom placement**: the crab sits at crotch height under her belly (mesh z 0.19..0.43 in front of g_pelvis; belly
  front reaches z 0.58), so from the normal high camera only a claw shows. Mesh, node, bone and body are identical to PS3, so
  this is how the asset sits, not a port error; not adjusted.
- Known: Clockhead and Witch Doctor share the head node and the `Head gear` follow variable (as on PS3), so wearing both (Unlock
  Levels sets every costume to worn) leaves the first one spawned not following the head. The shop's exclusion prevents it otherwise.
- Pack upkeep: `tools/igzedit/cheat-pipeline/mkpack.sh` adds/replaces entries from an override dir; run it only on an override
  that already has the costume levels (e.g. the launcher's own after `--prepare`), or it reverts the 7 shared entries.

## Update after the PS3 copy (2026-12-20, supersedes "PC-build cut" below)
PS3 disc: `DreamWorks Madagascar - Escape 2 Africa (USA) (En,Fr) (2)/.../PS3_GAME/USRDIR/*.BLD|ARC` (same IGA container, IGZ inside is
big-endian; read it with `tools/consoles/wii2le.py` + `mad2repack2 script-pretty/script-dump` + `tools/costumes/ps3names.py`).
- **The shop cut is on every version.** PS3 DutyFree's Apparel list (OpUserBehavior pc312) adds exactly the same 4 items as PC
  (Finger/Snorkel/Sunglasses/DrGear); the 5 extras' StringInfos exist but no list adds them. (PS2's script has them inside a
  `platform != 3 && != 4` gate, so it is an older script revision; PS3 ships without them.) The Clockhead/Witch Doctor block is there too.
- **What PC lost is the in-level content.** PS3 has, in all 13 clothing levels, the real costume meshes (`Fruit_Hat_MKShape`,
  `Gloria_SwimwearShape` + **`Gloria_Swimwear_BottomShape`**, `Marty_VisorCapShape`, `Melman_ClockheadShape`, `MustacheShape`; no
  `DummyActorShape`), the clothing actors (`Clothing_Alex_Fruit_Hat`, `Clothing_Gloria_Swimsuit_top/_bottom`, `Clothing_Melman_Clockhead`,
  `Clothing_MotoMoto_Mustache`, ...) and the full spawn blocks (PS3 Waterhole Clothing_Alex: Foam Finger block, `IF platform==3/4 FLOW OUT`,
  Fruit Hat block with checksum 174287004). The in-level models are the same source files as the shop icons (`DutyFree_MDLs/*.mdl`,
  `dutyfree/*.ma`), so the PC DutyFree copies are the right meshes. Wii levels have none of them (platform-gated); PS2 has dummies.
- **How Unlock Levels gives the costumes (script, identical on PC and PS3)**: the title cheat-code handler's `Cheat_UnlockLevelsCode` branch
  (PC title pc~1386, `LOOP [PurchasedItems.count] { ref = PurchasedItems[i]; ref.value = 2 }`; PS3 the same, title @0x22D948) sets every
  member of global's `PurchasedItems` ScriptSet to **2 (owned + worn)**. `PurchasedItems` holds all `DF_*` shop vars incl. the 5 costumes
  (checked in the PC global tree). PS3 levels then spawn the costumes (`IF DF var == 2`); PC levels have no spawn block or mesh, so nothing
  shows. No native code involved; restoring the level content alone makes Unlock Levels show them on PC **without changing the cheat**.
  Side effect: all costumes are "worn" at once, including Clockhead and Witch Doctor on the same head node.
- Per-variable external references, PC vs PS3 (`ext_be.py` with `ps3_global_keys.json`): identical for every `DF_*`/`Cheat_*` var except the 5
  costumes (and demo-level / JeepChase-vs-ConvoyChase naming). PS3 levels reading each costume var (besides DutyFree):
  Fruit Hat: BraveNewWild, Dam_Busters, FixThePlane, IslandFever, MartyRace, Prepare2Launch, Prepare2Launch_Plane, RitesOfPassage, VolcanoRave, Waterhole.
  Swimwear: BraveNewWild, Dam_Busters, FixThePlane, HungryHippo, IslandFever, Prepare2Launch, Prepare2Launch_Plane, RitesOfPassage, VolcanoRave, Watercaves, Waterhole, Wooing_Gloria.
  Marty Hat: BraveNewWild, Dam_Busters, FixThePlane, IslandFever, MartyRace, Prepare2Launch, RitesOfPassage, Waterhole.
  Clockhead: BraveNewWild, Dam_Busters, FixThePlane, IslandFever, Prepare2Launch, Prepare2Launch_Plane, RitesOfPassage, VolcanoRave, Waterhole, Wooing_Gloria.
  Mustache: HungryHippo, Prepare2Launch, VolcanoRave, Watercaves, Waterhole, Wooing_Gloria.
  `Cheat_Supercheat` is read by the same levels on both (map only), so the map chord is not involved.
- Swimsuit bottom: only in PS3 levels (big-endian); no PC or shop copy on any platform. Ported, see Restoration above.
- `EBOOT.BIN` is an encrypted SELF (`SCE\0`); not needed for any of the above.

## Summary
PC retail has 9 Duty Free apparel items in its data, but the Apparel shop list only adds 4. The other 5 are cut on PC:

| Shop item (DutyFree StringInfo) | Saved var (global, in `PurchasedItems` < `SaveGame`) | DutyFree ext | Model in PC DutyFree.bld (real geometry) | Attach node (exists on PC chars) | Attach checksum (PS2 script) |
|---|---|---|---|---|---|
| `lemurLoot_item_Alex_RitesHat` (Fruit Hat) | `DF_Alex_Fruit_Hat` | 0x101 | `Alex_Fruit_Hat.mdl` / `Fruit_Hat_MK.ma` (`Fruit_Hat_MKShape`) | `clothing - hat` (bone `g_head`) | 174287004 |
| `lemurLoot_item_Gloria_Swimsuit` | `DF_Gloria_Swimwear` | 0x104 | `Gloria_Swimwear.mdl` / `Gloria_swimwear.ma` (ONE shape `Gloria_SwimwearShape`, starfish texture) | `clothing - swimweartop` / `swimwearbottom` | top -1387985195 / bottom 593843567 (PS3 script; earlier notes had one value) |
| `lemurLoot_item_Marty_Hat` (Baseball/visor cap) | `DF_Marty_Hat` | 0x105 | `Marty_Straw_Hat.mdl` / `Marty_VisorCap.ma` | `clothing - strawhat` | -1103216885 |
| `lemurLoot_item_Melman_Clockhead` | `DF_Melman_Clockhead` | 0x107 | `Melman_Clockhead.mdl` / `Melman_clockhead.ma` | `clothing - head` (shared with Witch Doctor) | 1555253163 |
| `lemurLoot_item_MotoMoto_Mustache` | `DF_MotoMoto_Mustache` | 0x109 | `MotoMoto_Mustache.mdl` (`MustacheShape`) | `clothing - mustache` | 315507740 |

Shipped 4 (for comparison): Foam Finger (`clothing - hand`, 811482431, same checksum on PS2 and PC), Snorkel (-642111728),
Sunglasses (1694439633), Witch Doctor (1555253163).

`Hardware Platform` enum (ScriptInfoLib.dll string `XBox 360|PS 3|PC|Wii|PS 2`): 0 X360, 1 PS3, **2 PC**, 3 Wii, 4 PS2.
The PS2 scripts gate the 5 extras with `Hardware Platform != 3 && != 4`, i.e. they were meant for X360/PS3/PC. PC's scripts have the 5
entries deleted outright (not gated), so this is a PC-build cut, not a platform gate.

## What exists where (PC retail)
- **DutyFree.bld**:
  - Apparel list (pc ~326, op block at `OpUserBehavior thisPC=312`) adds only Finger / Snorkel / Sunglasses / DrGear.
  - All 9 item display blocks still exist (icon SpriteInfo `Item_Icon_c_*`, cost `cost_c_*`, item var `{?}` -> ext 0x101..0x109 in order).
  - The 9 icon models (above) are full PC ModelInfo -> TFBBodyInfo -> skinned geometry + textures.
  - Wear toggle `Item_On_Off` (value 1 = owned/off, 2 = worn) is generic.
  - The Clockhead <-> Witch Doctor mutual-exclusion block (same head node) survives and is live on PC (platform 2 passes its `!=3 && !=4` gate).
  - PS2 DutyFree has the same list with the 5 extras inside `IF platform != 3 { IF != 4 { items += ... } }`.
- **global.bld**: all 9 `DF_*` apparel ValueInfos exist, in `PurchasedItems` and the `Apparel` set, saved through `SaveGame`. Also cut: `DF_Julien_Crown`, `DF_Mort_Viking`, `DF_Penguin_Gear`, `DF_Coin_Magnet`, `DF_Monkey_DowsingRod`, `DF_Photo_Album`, `DF_Secret_Code`, `DF_Concept_1..3` (not investigated).
- **Gameplay levels**: only the shipped 4 meshes are present. Clothing scripts (`Includes/Clothing/scripts/Clothing_{Alex,Gloria,Marty,Melman,MotoMoto}.ai`) are in BraveNewWild, Dam_Busters, FixThePlane, HungryHippo, IslandFever, MartyRace, Prepare2Launch, Prepare2Launch_Plane, RitesOfPassage, VolcanoRave, Watercaves, Waterhole, Wooing_Gloria.
  - The scripts still DECLARE the cut items' variables (`"Fruit Hat"`, `"Swim Top"`, `"Swim Bottom"`, `"Visor"`, `"mustache"`), but their OpStartUp has only the shipped item's spawn block.
  - `Clothing_MotoMoto.ai` has no spawn block at all.
  - All 9 `BoneAttachInfo "clothing - *"` nodes are present on the PC characters (checked in Waterhole), so no skeleton work is needed.
- **Waterhole** (PC): meshes `Alex_Foam_Hand`, `Gloria_Snorkel`, `Marty_Sunglasses`, `Melman_Witch_Doctor` only. Clothing actors `Clothing_Alex_Foam_Hand`, `Clothing_Gloria_Snorkel`, `Clothing_Marty_Sunglasses`, `Clothing_Melman_Witch_Doctor`.
- **PS2 Waterhole** (`LEVEL_04/WATERH1.BLD` on the PS2 ISO in the repo; same IGA format, `mad2repack2` unpacks it): has all 10 clothing actors (`Clothing_Alex_Fruit_Hat`, `Clothing_Gloria_Swimsuit_top`/`_bottom`, `Clothing_Marty_Hat`, `Clothing_Melman_Clockhead`, `Clothing_MotoMoto_Mustache`) and the full spawn blocks. On PS2 only the Fruit Hat is a real mesh; the swimsuit top/bottom, straw hat, clockhead and mustache are `DummyActorShape` placeholders. **Use PS2 only as a reference for script structure and checksums**, not as an asset source.

## Spawn block shape (PS2 Clothing_Alex, PC Foam Finger block is identical)
```
IF [DF var ext] == 2 {
    SET [attach checksum var] = <checksum>
    OpSpawn(<clothing actor template>) {
        spawned.<field 0x161> = 0 ; ref = spawned ; clothing += spawned
        LOOP [target.attach nodes.count] { IF attach_node[i].Name checksum == checksum { target = node; FLOW OUT } }
    }
}
```
PS2 Alex also has `IF platform == 3 FLOW OUT; IF platform == 4 FLOW OUT` between the two blocks (drop that when porting).

## Restorability per costume (PC)
- Fruit Hat, Marty visor cap, Melman Clockhead, Moto Moto mustache: **fully restorable** (real PC mesh, attach node exists, saved var exists, shop block exists).
- Gloria swimsuit: PC has only the top mesh; the bottom (`Gloria_Swimwear_Bottom.mdl`) is ported from PS3 (see Restoration).
- Unlock Levels coupling: superseded, see the PS3 update at the top. The Unlock Levels *code* already sets the costume vars to 2 on PC
  (title `PurchasedItems` loop); no cheat change is needed.

## Original plan (done as described in Restoration, except PS3 is the reference for the blocks)
Order after the PS3 findings: level content first (step 2/3: that alone makes the Unlock Levels code show the costumes, as on PS3);
the shop entries (step 1) are optional, for buying/toggling single costumes. Use the PS3 levels' spawn blocks and the per-level list above.
1. Shop: 5 cloned `OpChangeMembership(items += lemurLoot_item_*)` ops into the Apparel list (same technique as Ball Stop; the game's own item blocks, not copies, so the "menu container" crash should not apply; test each).
2. Per level: clone the model graph from PC DutyFree (Mort/mango cross-archive cloner, `tools/mango_uttp/igz.py`) into a clone of the level's existing clothing actor; add one spawn block per cut item to the `Clothing_*.ai` script by cloning its existing block (retarget ext via `IGZ_ADD_EXT` key of the DF var, checksum literal, spawn template).
3. Prototype Fruit Hat on Alex in Waterhole first (buy -> On -> hat visible in Waterhole), then generalize to the other costumes and the 13 levels.

## Tools
- `restore_costumes.py`, `igzappend.py`, `port_ps3_bottom.py`, `check_restored.py`, `build_shop.sh`: see Restoration above.
- `tools/costumes/extname.py LEVEL.bld HEXIDX...|all`: names a level's chunk-2 externals via `tools/cheatwatch/key2name_all.json`.
- Big-endian (PS3/Wii) levels: `python3 -I tools/consoles/wii2le.py level.bld le.bld`, then `mad2repack2 script-pretty le.bld out.txt`,
  then `python3 -I tools/costumes/ps3names.py level.bld out.txt` (console string pointers are `k<<24|off`, k=1 -> header section 2).
  `cm.py`/`op.py`/`refs.py` (script-dump JSON + original BE file) list OpChangeMembership items / one op's operands / references to names.
  Keys are `ihash("global.bld.<i>GLOB_ASSET<i>")` of the *platform's own* global top-level index, and PS3 global's order differs from PC
  (1470 vs 1547 roots), so PC `key2name_all.json` gives wrong names on PS3. `ps3keys.py` builds the PS3 table (`ps3_global_keys.json`,
  from PS3 GLOBAL.BLD + `mad2repack2 objects-dump` of its wii2le copy; validated: DutyFree exts 0x101..0x109 = the 9 apparel vars, as on PC);
  `ext_be.py LEVEL.bld [keys.json]` lists a BE or LE level's named externals.
- **Never run `mad2repack2 level-tree` on a wii2le-converted file**: on PS3 DutyFree it wrote 7.3 GB before filling /dev/shm.
  `script-pretty`, `script-dump` and `objects-dump` work.
- Cross-version scan: `tools/costumes/scan_all.sh` (string + stream-file name sets per level, PC/PS3/Wii/PS2, into `/dev/shm/unused/sets`),
  `diff.py OTHER [pc]`. Results in `UNUSED-CONTENT-NOTES.md`.
- Dumps were made in `/dev/shm/costume` (deleted): `mad2repack2 unpack`, `script-pretty`, `level-tree` of DutyFree/Waterhole/global (PC) and `WATERH1/DUTYFREE/GLOBAL.BLD` from the PS2 ISO (`7z e`).
