# Demo levels in retail (`ConvoyChase_Demo`, `Waterhole_Demo`, `title_Demo`)

> **Current way (2026-12-22): the launcher builds the demo levels itself when it installs the game, from retail files only.**
> `patches/demo-levels` (14.7 MB, install-only) = deltas of the three level files on their retail versions, 10 roots + 7 texts on top of the
> **new-cheats** global.bld, the 32 textures and 1 sound retail lacks (6 more sounds are copies of retail ones, 8 movie names point at retail movies), and `Mad2Demo.exe` (whole; until 2026-12-25 a delta of the original `Mad2.exe`, which refused no-CD copies). The demo's `.arc` files are
> redirected to the retail ones. Rebuild: `tools/demo-levels/build_demo_pack.sh RETAIL DEMO WORK` (needed whenever new-cheats changes global.bld).
> The launcher side is in `launcher/README.md` ("Install"). `override-retail-demo-levels/` below is the older stand-alone version: it sits on the
> untouched retail global (no new-cheats) and **still has the bug in the next paragraph**.
>
> **Hash bug fixed (2026-12-22):** our `ihash()` had two `*4` too many for texts whose length is 3 more than a multiple of 4, so every key for
> global index **0-9 and 100-999** was computed wrong. Those references were never remapped: `title_Demo` said "Normal" instead of "Press Esc to
> begin", and the demo levels pointed at the wrong texts (all StringInfos are in 414-999). With the fix **all** 368 known keys of
> `key2name_all.json` that name a global item match their index, so there is only one key format. Remapped references are now 193/99 changed
> (Convoy Chase), 143/99 (Waterhole), 16/9 (title) instead of 88/85, 95/92, 6/5. A level's own localized items use
> `ihash("level.bld.<N>LOC_ASSET<N>")`. Fixed in `remap_demo_keys.py` and `tools/costumes/ps3keys.py`.
>
> Tested from a real install (demo copy not used): title -> Waterhole through the menu, "Press Esc to begin", demo logo in the intro, pause menu
> (same as the original demo plus the new-cheats buttons), Convoy Chase started directly; no crash. **Not tested: finishing the demo Waterhole so that it
> goes on to Convoy Chase, and the end screen.** The demo's intro and trailer movies are not carried (26 MB per language, not in retail); the
> names point at the retail intro/attract movie.

Status (2026-12-18): **working**. The three demo levels load and run in the
retail game alongside retail levels, using a self-contained override:

`override-retail-demo-levels/`

| File in override | What it is |
|---|---|
| `Content/Streams/win/global.bld` | Hybrid global: pristine retail global + the 10 demo-only top-level roots appended at indices 1547–1556 |
| `Content/Streams/win/ConvoyChase_Demo.bld` | Pristine demo archive with demo-level external handles remapped + level chunk 0 patched in place |
| `Content/Streams/win/Waterhole_Demo.bld` | Same (pristine demo archive + key remap) |
| `Content/Streams/win/title_Demo.bld` | Same (pristine demo archive + key remap) |
| `Content/Streams/win/title_Demo.arc` | Pristine demo copy (retail has no `title_Demo.arc`) |
| `alchemy.xml` | Retail override config; `startLevel = "title"` (change to a `*_Demo` level to boot directly into a demo level) |

`ConvoyChase_Demo.arc` and `Waterhole_Demo.arc` are **not** in the override, so a copy of them must be in the game folder. **Correction (2026-12-22): retail
does not ship any `*_Demo` file.** The ones in this install were copied in from the demo on 2026-07-12 (the retail files are dated 07-04, and the Russian
retail copy has none).

## Demo levels without a demo copy (2026-12-22, tested, not built into the launcher yet)
The demo levels can be made from the retail files plus small patches (zstd --patch-from, against the retail level of the same name; title_Demo against title + global):

| Level | patch (level.bld + 7 paks, handles already remapped) | streams retail lacks |
|---|---|---|
| ConvoyChase_Demo | 457 KB | 16 end-screen textures, 16.1 MB (5.7 packed); everything else is in ConvoyChase.arc |
| Waterhole_Demo | 884 KB | 1 file: the English intro sound, 1.8 MB (the 6 others are retail's intro sounds under a new name) |
| title_Demo | 72 KB | 16 textures, 14.0 MB (4.1 packed), and 8 movies, 194 MB: a 46 s game trailer in 7 languages plus us_trailer. Not in retail in any form |

Plus the hybrid global (10 demo roots, below): 8 KB as a patch on the retail global. So about 13 MB of patches and files gives all three demo levels; the trailers are
the only big part. The textures and the sound are real demo files, not patches.
- **Tested:** game folder with no `*_Demo` files, ConvoyChase.arc / Waterhole.arc replaced by merged ones (retail + the files above, `tools/arcs/merge_arcs.py`), redirects
  `X_Demo.arc -> X.arc`, `.bld` rebuilt from retail + patch: ConvoyChase_Demo, Waterhole_Demo, title_Demo run; retail ConvoyChase and Waterhole on the merged arcs too.
- **title_Demo without trailers:** its 16 textures + 2 KB placeholders for the 8 movies merged into title.arc, `title_Demo.arc -> title.arc`: title_Demo and title both show their screens
  (frames 900 / 1800 / 1300). Placeholders work because movies are not played yet; with real playback they may have to be short valid movies.
- The base files here (`global.arc`, `global.bld`) have newer dates but are byte-identical to their `.orig` backups.
- **Packing:** use the launcher's packer with the RETAIL .bld as container (`iga.RepackFromArchive`, see `tools/arcs/repack_from_retail/`): same row tables as the
  original demo archive, and it runs. Packing the folder with mad2repack2 gives a ConvoyChase_Demo.bld that crashes at boot (the bug described below).
- **Missing for the launcher:** a pack entry that creates archive B from archive A (packs only patch an archive in place today), adding files to an .arc, and the 10 demo roots
  merged into the new-cheats global with the demo handles remapped against that global.

## Launch / test procedure used

All tests used the repo's `run-retail.sh` (not the Go launcher or a patch pack),
with audio ON and the default retail game dir / exe:

```sh
MAD2_OVERRIDE_DIR="$PWD/override-retail-demo-levels" \
MAD2_WINDOW_SIZE=1024x768 sh ./run-retail.sh
```

`run-retail.sh` exports `MAD2_DEMO=1`, `MAD2_RETAIL=1`, `MAD2_ANY_LEVEL=1`
(`MAD2_ANY_LEVEL=1` is what lets the demo exe accept the `*_Demo` startLevel),
`MAD2_AUDIO_OFF` unset (audio ON; do not set `MAD2_AUDIO_OFF=1`). To choose the
level, edit `startLevel` in `override-retail-demo-levels/alchemy.xml`:
`ConvoyChase_Demo`, `Waterhole_Demo`, `title_Demo`, or retail
`title` / `ConvoyChase` / `Waterhole`.

Verified on 2026-12-18 with this exact override (winshot screenshots + logs under
`demolevels/`):

- `ConvoyChase_Demo`: loaded `CONVOYCHASE_DEMO.BLD` + `.ARC`,
  `player position struct = 0x820447D0`, interactive "Catch the Convoy!" jeep
  gameplay, no crash (`convoy_demo_retail_hybrid_fixed.log`). Gameplay matches
  retail `ConvoyChase` (including the game's huge debug X readout, which retail
  shows identically).
- `Waterhole_Demo`: loaded `WATERHOLE_DEMO.BLD` + `.ARC`,
  `player position struct = 0x8207EF10`, interactive Alex at start
  (~44.3, 0.4, -94.4), no crash (`waterhole_demo_retail_hybrid.log`).
- `title_Demo`: loaded `TITLE_DEMO.BLD` + `.ARC` (both from override; BLD+ARC
  loaded without crash), shows the demo title screen
  ("Madagascar 2 / Demo! / Normal") (`title_demo_retail_hybrid.log`). Only the
  title screen was verified; the demo menu transition into gameplay was not
  exercised.
- Retail `ConvoyChase` with the same override: loaded, `player position struct =
  0x80839310`, interactive gameplay, no crash (`convoy_retail_final_control.log`).
- Retail `Waterhole` with the same override: loaded, `player position struct =
  0x82083710`, interactive Alex gameplay, no crash
  (`waterhole_retail_final_control.log`).
- Retail `title` with the final `startLevel = "title"` override: loaded the
  retail title screen ("Press Esc to begin"), no crash
  (`retail_title_final_override.log`).

No `CRASH` / `PANIC` appeared in any of the logs. No pristine retail or demo
file was modified.

## Why external handles had to be remapped

REXT (chunk type 2) external keys are index-based handles, not name hashes:

```
handle = igStringHelper::hash("global.bld.<N>GLOB_ASSET<N>")
```

where `<N>` is the target object's top-level index in `global.bld`. Demo levels
were compiled against the **demo** global's top indices. The retail global has
the same top-level order but is missing 10 demo-only roots (7 demo `StringInfo`s
and 3 `pc_demo_*` `ValueInfo`s), so indices after the first missing root shift
by 3–10. Example: `ConvoyChase_Demo`'s `SaveInfoManager.ai`
`OpFindSubSet` LHS external handle resolves to `CurrentLevel_Coins` at demo
index 1031; in the retail global index 1031 is
`04_Waterhole_GlobalRemoveCount`, whose value `10` caused the original
`xf_4a0213e0` crash (`fault_addr=0x12`).

**Solution — hybrid global + key remap:**

1. `build_hybrid_global.py` starts from the pristine retail global and appends
   the 10 demo-only roots at the end:
   `Demo-6: Restart`, `Main-1: Play`, `Main-2: Options`,
   `prompt_Abutton_PC`, `prompt_pressEnter_PC`, `Title Demo Menu`,
   `Title_Restart_Demo`, `pc_demo_kiosk`, `pc_demo_kiosk_end`,
   `pc_demo_restart` (hybrid top indices 1547–1556). The 3 demo-only
   `ValueInfo`s are also added to `global_win.lvl`'s `ScriptGroupStack`
   (count 5 → 8). Every retail top index 0–1546 is unchanged, so retail levels
   resolve exactly as before.
2. `remap_demo_keys.py` computes demo index → hybrid index for every demo
   top-level object and rewrites only REXT keys matching
   `ihash("global.bld.<demo-index>GLOB_ASSET<demo-index>")`. Asset/resource
   keys (which are not `global.bld` handles) are left untouched.

Mapping identities:

| Demo top index | Hybrid top index |
|---|---|
| `0–927` | same `0–927` |
| `928–930` | `1547–1549` (appended) |
| `931–932` | `N-3` |
| `933–934` | `1550–1551` (appended) |
| `935–960` | `N-5` |
| `961–962` | `1552–1553` (appended) |
| `963–1448` | `N-7` |
| `1449–1451` | `1554–1556` (appended) |
| `1452–1556` | `N-10` |

Remapped key counts:

- `ConvoyChase_Demo`: 690 ext keys, 88 matched demo-global handles (85 changed).
- `Waterhole_Demo`: 726 ext keys, 95 matched (92 changed).
- `title_Demo`: 80 ext keys, 6 matched (5 changed).

## Archive repack bug and why `.bld` patching is in-place

`mad2repack replace/pack` cannot rebuild these demo-level archives faithfully.
Even repacking an **unmodified** unpacked `ConvoyChase_Demo` raw `level.bld`
produced a 52,582,522-byte archive (original 52,007,034) that crashed during
`loading CONVOYCHASE_DEMO.BLD` in `SpriteRTLib` (`xf_63c01310` →
`igObject::ref` `xf_20057ed0`, garbage pointer host PC `0x0ad4d5ce`) before
any streaming lines. Cause: the original `ConvoyChase_Demo.bld` header
`Reserved` is `[0xa70, 0x14, 0x2d, 0]` (all three chunk-property tables
nonzero), while `mad2repack` emits `[0xa70, 0, 0x0e, 0]` (its two-table
heuristic loses table 1 and mismatches table 2). Waterhole/global headers
(`[3962, 156, 0, 0]` and `[0, 296, 14, 0]`) happen to survive repacking, which
is why the hybrid `global.bld` is still repacked with `mad2repack replace`.

All three demo level key edits fall inside raw `level.bld` chunk 0 (first
`0x8000` bytes). `patch_archive_chunk0.py` therefore takes the **original
packed archive** and rewrites only `level.bld`'s first compressed chunk:

- verifies chunk 0 decompresses byte-identically to the unpacked original,
- zlib-compresses the patched first `0x8000` bytes and asserts the result still
  fits in the original aligned sector count,
- writes the new chunk length/data and zero-pads to the original sector
  boundary, preserving the header, descriptors, chunk-property tables,
  nametable, and every other archive byte (including the rest of `level.bld`).

The CRC table is not touched: IGA entry CRCs are FNV-1a hashes of the file name
(lookup key), not content checksums, and the game loads the patched archives
without issues.

## Rebuilding the override

```sh
tools/demo-levels/build_override.sh
# or: tools/demo-levels/build_override.sh /path/to/out-override
```

The script unpacks pristine demo/retail archives into a temp dir under
`demolevels/`, runs `build_hybrid_global.py`,
`remap_demo_keys.py`, `patch_archive_chunk0.py`, repacks `global.bld` with
`mad2repack` (`MAD2REPACK` overrides its path), copies `title_Demo.arc`, and
writes `alchemy.xml` with `startLevel = "title"`. It requires Python 3 and
`mad2repack` (default lookup: `build/mad2repack`).

Re-running it on 2026-12-18 reproduced the existing override byte-for-byte:

```
ac75a50ec3aad2fffb9c0276facd8529  ConvoyChase_Demo.bld
7dfce7d46a69f2df6d06680727f0ff1e  global.bld
d71b6a5fb4aff1ac3ec4fefe4c8a045d  title_Demo.arc
cb645a5748f36b5e7021f4d2e13bbb9a  title_Demo.bld
fe3879c3587985f3a434f58d5240829c  Waterhole_Demo.bld
```

Tools (all in `tools/demo-levels/`):

- `build_override.sh` — end-to-end rebuild driver.
- `build_hybrid_global.py` — append the 10 demo-only roots + stack entries to
  the retail global (uses `tools/mango_uttp/igz.py`).
- `remap_demo_keys.py` — remap demo-global `global.bld.*` REXT handles to hybrid
  indices.
- `patch_archive_chunk0.py` — inject the patched raw chunk 0 into the original
  packed `.bld`.

## Limitations / next steps

- The hybrid global is based on the **pristine** retail global, not the
  modified global from `patches/new-cheats` (cheats/pause menu/etc.). Using
  demo levels together with the `new-cheats` pack or other global.bld mods
  requires merging the 10 demo roots + `global_win.lvl` stack extension into
  that modified global (and remapping the demo keys against its top-level
  list). The current override is standalone and does not touch `patches/`.
- Only `ConvoyChase_Demo`, `Waterhole_Demo`, `title_Demo` were tested; the demo
  menu transition from `title_Demo` into gameplay was not tested.
- `Waterhole_Demo.bld` still fails `igzedit`'s nibble parser
  ("nibble stream ran past end of payload"); the raw key patch above avoids
  `igzedit`.
- Do not use `mad2repack replace/pack` on `ConvoyChase_Demo.bld` (or assume it
  is safe for the other demo `.bld`s); use `patch_archive_chunk0.py` while the
  edits remain in raw chunk 0.

## ConvoyChase_Demo compared with ConvoyChase (2026-12-22)
The demo only adds things; all 159 shared scripts and sets are the same, and all texts are equal.
(11 scripts use other reference numbers, but strictly one to one: the demo's global.bld numbers its objects differently. `tools/demo-levels/compare_convoy/`.)
- `Jeepchase_Control_Script.ai` is the same script in both: at the end of the chase it calls `Demo_Actor` in 2 places. Retail does not contain that actor, so there the reference is the
  empty one (key 0x07f087a3, also seen in MANGO-UTTP-NOTES). **Correction:** it was listed here as an edited script and "a shared object".
- Added scripts: `Demo_Controller_Script.ai` (Demo_Actor: picks one of four sell screens by screen shape and what looks like language/region, fades it in, waits 10 s or for an input,
  then sets a shared value to 29, probably "go to the next level"; those meanings are read from context), `DemoIconManager.ai`
  (demo logo during cutscenes), `title_master.ai` (the title menu script, compiled in).
- Added objects: actors Demo_Actor, Demo_IconManager, Temp_ScriptPlacement; sprites Demo_Icon, black_backdrop, sell_screen_DEMO(_16-9)_sprite(_EU); pictures Demo_endscreen(_169) + _EU, demo_logo, black.
- Streams: + 16 demo_endscreen files. Everything else in the .arc is identical.
Nothing was moved: the positions of the 132 actors with a unique name are the same (only last-digit rounding of the height differs).

## Waterhole_Demo compared with Waterhole (2026-12-22, `tools/demo-levels/compare_level.py`)
A cut-down Waterhole. No shared script (81) was rewritten: every difference is a reference to something the demo does not contain. Object properties other than position and
the start values of variables (56, equal) were not compared.
- Removed: 211 actors, 54 scripts, 205 sounds, 973 stream files (197 MB). Marty and Melman as players (with race, gliding, thermals), Gloria's swimming, Alex's balance beam, climbing and zipline;
  penguin fishing, croc fight and croc bombing, Dr. Melman, Mort's Adventure and race entrances, volcano entrance, lion throwers, shop clothing; 19 of 75 coins.
- Added: `Demo_IconManager` + `Demo_Icon` (logo in cutscenes); `Demo_Monitor` (0.5 s after `Photo_Safari_Active` reaches 4 with the camera closed it sets the next level);
  `demo_reset_player` (sets the same next level on a condition not decoded). That level has key 0xebfb70f9, which retail Waterhole/title do not have; it is global's StringInfo `filename_JeepChase_Demo`, so the Waterhole demo goes on to the Convoy Chase demo.
- Moved: `Tool_BoltCutter` (-53.18, 1.47, 24.33) -> (1.68, -16.97, 30.14). The other 317 compared actors are in place (2 differ by 0.01).
- Texts: 24 string objects missing (fishing, Gloria swimming, yes/no); only new text is the placeholder "XXX".
- Streams: 1064 shared files identical; 7 added (`wh_level_intro_demo_5point1`, one per language; only the English one is a new recording file).

## title_Demo compared with title (2026-12-22)
Not a copy: no shared scripts, streams or 3D scene. It has 4 actors and 3 scripts (`title_startup_DEMO_PC/_wii/_x360`): legal screen, ESRB screen, trailer (`intro_demo.bik`, or `us_trailer.bik`
depending on what looks like language/region), "press start". Missing: the 3D background, menus, cheats, tournament, save handling, logos and `attract/intro/kfp` movies. The demo menu entries
("Play Demo", "Restart Demo") are in the demo's global.bld. Streams: 16 pictures + 8 movies, none in retail.

## Cutscene demo logo
`demo_logo.png` (256x256 DXT5 with alpha) is a localized picture: embedded in each `<LANGUAGE>.pak` of ConvoyChase_Demo and Waterhole_Demo (identical in both), not in level.bld or the .arc.
Sprite `Demo_Icon` draws it at 200x180. Decoded with `tools/monkey_isle/mad2tex.py` (works on .pak files too), stored upside down, flipped upright in `reports/demo-logo-2026-12-22/`.

## Demo pause menu (2026-12-22)
The demo has its own pause menu (Options, Continue, Quit -> "Exit Demo") and shows its logo in cutscenes only with `isDemo = "true"` in alchemy.xml `<Tfb>`. The files
were right; the launcher only set `startLevel`. LAUNCH DEMO now sets both. Checked on an installed copy: Waterhole_Demo and ConvoyChase_Demo pause menus, Quit
ends the game cleanly, a demo level left alone just fails the chase ("Try Again").
