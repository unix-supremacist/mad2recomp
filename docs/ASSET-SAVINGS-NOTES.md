# Where the game's 6.66 GB goes, and what can be saved (2026-12-22)

> **Done (2026-12-22): the launcher's Install does this** (`launcher/compact.go`, `install.go`): whole-arc redirects (16 more), the 4+ copy group in
> global.arc, folded levels dropped, demo levels built in. A real install is **5295 MB** (retail 6295) with all 7 languages. Every one of the 25,599
> streamed files of the original levels and the demo is reachable in it with the same bytes (8 demo movies excepted). 28 redirects (of 64 possible; 32 since MartyRace and the Rites diving place were added) are
> used. The 2-3 copy group, movies and languages are as decided: untouched. Pictures: `reports/savings-2026-12-22/install_test_levels.png`
> (12 levels; the black one is a level name that does not exist, my mistake: two real courses were compared with the original afterwards).
> The recomp needs from a game folder: `Content/Streams/win`, `shaders/*.png`, and the file **names** in `rtplugins/` and `commonplugins/`
> (without them it crashes right after opening global.arc).
> Header word 5 of an archive is the hash search range, not a memory pool index: too small = files cannot be found.

## Plan with everything kept (2026-12-22, decided by the user: movies, all languages and the demo levels stay; Russian, Polish, Czech to be added)
**Retail is 6295 MB** (45 arcs 4660 + 46 blds 1635). The 6656 MB used further down wrongly included 361 MB of demo files copied into this install.

| Content (arcs) | after redirects | + shared files with 4+ copies | + all shared files |
|---|---|---|---|
| retail | 3814 | 3536 | 3127 |
| + demo streams, no trailers | 3857 | 3568 | 3159 |
| + demo trailers | 4052 | 3762 | 3353 |
| + Russian (259 MB of voices, 13 MB of text) | 4369 | 4039 | 3612 |

Add 1572 MB of levels (3 folded ones dropped), 119 MB for the three demo levels as full files, 13 MB Russian text: **about 5316 MB with all of it**, 979 under retail. With only the 4+ group: 5743 MB.
A fully voiced language has 243-263 MB of unique voices. Polish + Czech at Russian's size (they may only have text; no copies yet) would give about 5.86 GB with all shared files,
or about 6.32 GB with the 4+ group only, which is over retail. So the 2-3 copy group is needed for the full language set.
Tools: `tools/arcs/hash_arcs.py`, `plan_all_languages.py` (paths at the top), `merge_arcs.py`.

**Decision (user, 2026-12-22): only the 4+ copy group moves to global.arc.** The cutscenes duplicated between level pairs are mostly the unused leftovers from UNUSED-CONTENT-NOTES (Prepare2Launch / _Plane:
all 7 cutscenes in both, each level plays its own; Waterhole / MartyRace `wh_*`; penguins / penguins2 `ps_*`), and the user has other plans for them: leave them where they are.
That makes the target 5743 MB with Russian, demo and trailers, and about 6.32 GB with voiced Polish + Czech (28 MB over retail). Open option that touches no cutscene: store the two duplicated
movies once (intro.bik in title + DutyFree, planecrash.bik in DutyFree + Prepare2Launch_Plane), 129 MB, giving about 6.19 GB. Dropping the demo trailers is another 194 MB.

**Chatter move: built and tested (2026-12-22), not installed.** `tools/arcs/pool_chatter.py STREAMS OUT` writes a new global.arc (145 -> 657 files) and 13 smaller level arcs, 282 MB less, and checks that
no file is lost or changed (0). All 13 changed levels were run from a test folder
with those arcs and their pictures checked (`reports/savings-2026-12-22/pooled_levels_*.png`), Soccer also with the installed new-cheats override (redirect to the smaller IslandFever.arc). Whole
`general_idle_*` lines were read from global.arc in Waterhole, Brave New Wild and Rites of Passage, with the same reading pattern as the untouched game. It leaves out the arcs that redirects replace (golf, diving, Soccer, ...), so
those redirects are needed for the full saving. Alex's balance-beam lines are not part of this: they are inside the level text files, not the .arc (UNUSED-CONTENT-NOTES, correction at the top).

What would move to global.arc:
- **4+ copies: 512 files, 37 MB stored once instead of 315 MB.** Random chatter in all 7 languages: Gloria `general_peppers_*` (259 files, 97 MB saved) and `general_idle_*` (63, 53), Melman (63, 45),
  Marty (63, 45), Alex (63, 37) `general_idle_*`, and `water_dripping`. Found in 7 to 10 of BraveNewWild, Dam_Busters, DivingLocation_RitesOfPassage, FixThePlane, IslandFever, MartyRace, Prepare2Launch,
  Prepare2Launch_Plane, RitesOfPassage, Watercaves, Waterhole, Wooing_Gloria.
- **2-3 copies: 666 files, 409 MB saved, global +395 MB:** Prepare2Launch + _Plane 137 (cutscenes 63, sounds 74), intro.bik in title + DutyFree 82, planecrash.bik in DutyFree + Prepare2Launch_Plane 47,
  MartyRace + Waterhole 43, penguins + penguins2 42, DivingLocation_RitesOfPassage + RitesOfPassage 10, map + penguins + penguins2 9, hippo_grotto_v1.snds in Credits + global 8, rest under 6 each.
- Loading screens: 66 of the 72 that differ between retail and demo/Russian global.arc have the same size, most sampled ones differ in 4 bytes; use retail's.
- Movies: title finds its movies when they are only in global.arc, but playback is not implemented yet, so playing one from there is untested.

Russian so far: `RUSSIAN.pak` per level (UTF-16 text like the others) + `/russian/` streams, all under new names, so nothing collides. Font, text, language selection and tests: `LANGUAGE-NOTES.md`.

The table below is the earlier study (movies cut, demo dropped); its options 2, 5 and 6 are off the table.

Retail `Content/Streams/win`: 47 `.arc` (4903 MB, streamed voices/music/cutscenes/movies) + 48 `.bld` (1753 MB, levels). Every packed file was
hashed (name + content); no name has two different contents. MB = 10^6. Nothing below is in a pack or the exporter yet, unless it says so.
All of it needs the recomp runtime or edited archives; the retail .exe cannot use redirects.

| # | What | Saves | Status |
|---|---|---|---|
| 1 | Whole `.arc` redirected to one that already contains it | **828 MB** | works; 56 MB of it (Soccer, HungryHippo, Card_Match) is already redirected |
| 2 | Movies (`.bik`) cut to 2 KB placeholders | **583 MB** | works at title, Credits, DutyFree. The recomp never plays movies (`_BinkOpen` stub returns 0). Lost if movie playback is added later |
| 3 | Move files with 4+ copies into `global.arc` (512 files, global +37 MB) | **278 MB** | works, seen in game (test build) |
| 3b | Same for files with only 2-3 copies (global +275 MB more) | 280 MB more | same mechanism; mostly pairs of levels |
| 4 | Folded minigame `.bld` no longer copied (Soccer, HungryHippo, Card_Match) | 63 MB | needs export to skip them |
| 5 | Drop the two demo levels | 361 MB | global has loading screens for them; whether a retail menu opens them was not checked. They crash on plain retail files (DEMO-LEVELS-NOTES) |
| 6 | Drop the 6 non-English voice sets | 1640 MB after 1-5 | user's choice; not tried in game |
| 7 | Compress cutscene animations (`.hkt`, 806 -> 177 MB) | about 500 MB | **does not work** in the engine; needs runtime decompression |
| 8 | Share data between level `.bld` files | up to ~730 MB | theory only (zstd: 1324 MB one by one, 590 MB together); needs a new loader in the runtime |

Total: 6656 MB now -> **4904 with 1-4** -> 4543 with the demo levels gone (5) -> about 2900 with English only (6). Rows 1-6 do not overlap
(`tools/arcs/final.py` reads the per-file hash tables that `scan.py` writes).

## 1. Whole-arc redirects
11 `golf_*.arc` -> `Golf_minigame.arc` (705 MB); `DivingLocation_IslandFever/_PrepareToLaunch/_Waterhole.arc` -> `IslandFever.arc` (51.5);
`RoP_MusicalChairs.arc`, `Minigame_HotDurian.arc` -> `RitesOfPassage.arc` (16.4); the three folded minigames (55.8, already in new-cheats).
- All 11 courses played with the redirect, sound on, 1800 frames with scripted putts (1-3 putts each), no crash, right picture. No Julien line was triggered
  (most react to finishing a hole or a round, e.g. `mg_par*`, `mg_afterholethree*`), so his lines from the shared file are **not heard yet**. The files are
  byte-identical, and voice/music through a redirect works in Island Fever.
- Table limit: 64 redirects (was 32 until 2026-12-23; `mad2_rd[64]` in native_redirect.h, `maxRedirects` in compact.go).

## 3. Shared files in global.arc
**The engine looks in the level's .arc first and falls back to global.arc.** Test build (`tools/arcs/pool_test.py`): 1667 of IslandFever's 1668
streams moved into a copy of global.arc (145 -> 1812 entries, 673 MB). Intro cutscene, its 5.1 sound and gameplay match retail; the level's own .arc is opened once,
everything streams from global (`reports/savings-2026-12-22/`).
Order of value: the 4+ group is the `general_*` character lines, repeated in up to 8 arcs; the rest is mostly pairs: Prepare2Launch + _Plane 137, MartyRace + Waterhole 43,
penguins + penguins2 42. (Movies also resolve through global: title boots with its 6 .bik only there.)

## Movies
Removing the `.bik` entries is not enough: title and Credits then stay black forever (0 crash lines, so only the picture shows it). With 2 KB placeholders under the same names
they behave like retail: Credits goes on to the title, the shop opens. Prepare2Launch_Plane's planecrash.bik was not reached in a test.

## 7. Why compressed cutscenes fail
The archive format allows zlib entries and the header/tables are read, but the cutscene streamer seeks to *uncompressed* offsets in the file (camera
animation: 0, then 2560, which is not even a sector start), runs past the compressed data into the next file and shows a black screen (tested: IslandFever with its .hkt
compressed, `tools/arcs/mkarc.py`; the archive itself unpacks byte-identical). Voices and movies are already compressed (zlib saves 9% / 3%).

## Not game data (this install folder, about 0.8 GB)
`global.arc.orig` 277 MB, other `.orig` ~20 MB, `logs/mad2.log` 211 MB, `Content/Streams/mod` 305 MB. Left alone.

## Streamed files as pieces, and what another algorithm would bring (2026-12-25)
**Done:** `X.arc` -> `X.arc.pieces` (list) + `X.arc.data` (what does not get smaller, as it is) + `streams-N.pool` (what does, and what two archives have). `launcher/iga/arc.go`, `source/runtime/native_pool.h`.
Whole install with ten languages 5.0 -> **4.24 GB** (levels pool 891 MB, streams pool 780, data 2564). Whole install written in 2:56 min here (8 threads).
The game still sees an uncompressed archive: "compressed cutscenes fail" (below) is about the engine's own compression, not this. Animations (`.hkt`) shrink to 23 %, picture sets to 51 %; voices are tried entry by entry; movies and music do not shrink.
An `.arc` is opened once per thing streamed (9+ handles): one table for all, no threads, 64 KB pieces from the start of every file. The two kinds have separate pools because a pool cannot be over 2 GB (32-bit positions).
**Load time** (files in the disk cache; .bld opened until .arc opened; original / pieces before / now): Waterhole 1.2 / 0.45 / 0.3 s, RitesOfPassage 1.0 / - / 0.3. With all pieces stored and nothing to unpack at all: 0.2 s.
So no other algorithm can win more than 0.1 s; the gain came from 5 threads and 64 pieces ahead instead of 3 and 16.
**Other algorithms, size** (levels, each piece by itself): own deflate 891 MB, zstd -19 898, zstd -19 with 256 KB pieces 835, LZMA 757 (far too slow to unpack). `.hkt`: zstd -19 18 MB less in all. Not worth a second decoder.
**LZMA for the global files only** (measured 2026-12-25, 32 MB blocks): 294 -> 272.5 MB. Sounds 247 -> 239, pictures 37.6 -> 26.1, `global.bld` 3.2 -> 1.8, movie 6.4 -> 6.0.
Unpacking on one core: pictures and `global.bld` 1.3 s (13 MB saved), everything 4.3 s (21.6 MB saved, about 340 MB of memory). Not worth it: 0.3 to 0.5 % of the install.
**Open, not built:** the voices (IMA ADPCM, 1.67 GB) are the only big thing left. A lossless coder made for them (predict the decoded signal, code the 4-bit steps) reaches 64.5 % in a floating point experiment: roughly 0.4 GB less.
It needs whole-number arithmetic that gives the same in Go and C, and unpacking while voices play. Prototype: order 16, forgetting 0.998, solved every 64 samples, 16-way logistic.
Checks: all 16,518 files of all archives identical through the game's reader; `tools/test/pooltest.c` on `.arc.pieces` (300 random jumps each, also in Wine); `TestInstallStreams` (older install, damage, missing data);
cutscenes, redirected golf hole, Penguins 2, Soccer, sound against the old form, frame times the same at a 240 fps cap (slowest frame 8.7-8.9 ms new, 8.6-9.1 old), Windows build in Wine,
first-game golf, Shuffleboard and Lemur Rave (they open Waterhole's archive themselves), a plain `.arc` in the override folder comes first.
Load times are the reading of the level files with everything in the disk cache; the whole way to playing and a cold disk were not measured.

## Inside the level files (`.bld`), measured on the installed copy 2026-12-24
**Done the same day, way (a) below:** cut by contents, not by object: pieces of 16 KB on average, each stored once in `levels-N.pool`, lists in `X.bld.pieces` (launcher/README.md "Install", `launcher/iga/pieces.go`, `source/runtime/native_pool.h`).
1779 MB -> 891 MB; whole install with ten languages 6.0 -> 5.0 GB; writing all 46 levels takes 2:01 min (the whole install used to take 5:23); a level opens in 0.5 s instead of 1.1 to 1.4 (files in the disk cache).
Piece size: 4 KB 858 MB, 8 KB 869, 16 KB 895, 32 KB 932, 64 KB 986; 16 KB taken because it halves the pieces. The engine takes a `.bld` with uncompressed files as it is (mode 0xffffffff) and reads it once, front to back, 32 KB at a time.
Checks: `tools/test/pooltest.c` (all 46 files with the game's code, also in Wine), `TestInstallPool` (older install, damage, missing pool, tidying). An older launcher does not know the new files: it would install again.

What was measured before:
The work above is about `.arc` (streams). Every `.bld` still carries all its textures and meshes itself. 46 files, 1749 MB; textures 993, vertex buffers 372, index buffers 30, scripts/objects/animations 112 (MB, each piece deflated by itself).
**Stored again: 805 MB** = textures 651, vertex buffers 132, index buffers 22 (47 of it twice inside one file). Scripts/objects: about 50 more, but not easily shared.

| Copies of a piece | Saves | Stored once |
|---|---|---|
| in 10 or more files (547 pieces) | 300 MB | 19 MB (32 unpacked) |
| in 4 or more (1553 pieces) | 560 MB | 80 MB (123 unpacked) |
| in 2 or more | 796 MB | 249 MB |

Textures by group: level textures 338 MB (Waterhole 81, RitesOfPassage 62, Prepare2Launch 42, Golf 33, AfricaFoliage 20, BraveNewWild 19), characters 178 (Alex 35, Gloria 29, UI_PlayerHeads 18, Melman 17, Marty 16, MotoMoto 13, Julien 12), other models 135.
Largest: LionRockSide_JL_1Norm (16 files, 18 MB), AlexColor (28, 18), AlexNormalMap (16, 14), GloriaNormalMap (18, 14), GloriaColor (30, 14), LionRockTop_JL_1NORM (11, 11), MotoMotoColor (25, 10), ZebraTree_Bark_JL_3_NORM (13, 9).
Files that mostly repeat another one (MB already elsewhere of MB): DivingLocation_Waterhole 41 of 49, ConvoyChase_Demo 38 of 54, Waterhole_Demo 50 of 77, RoP_MusicalChairs 32 of 50.
Ways: (a) shared file put together by the runtime while loading (all of it, new installer + loading code); (b) only the 10+ group, moved into global.bld and referenced from the levels like other outside objects:
no new runtime code expected, 300 MB for 19, but never tried, and about 32 MB would stay in memory all the time.
