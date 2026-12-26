# Languages (2026-12-22): Russian in retail, Polish/Czech preparation
Finished; see "Done" at the end. The sections before it are the groundwork.

## What the game already supports
- **The engine knows Polish, Czech and Russian.** The exe turns the "Language" setting into IG_CORE_LANGUAGE: nl fr de it es sv **pl cs ru** (else English). Same nine codes in the retail and
  demo exe. The language name gives the text file (`<LANGUAGE>.pak` in each .bld: `POLISH.pak`, `CZECH.pak`, `RUSSIAN.pak`) and the stream folder (`/russian/...` in the .arc).
- **Font: nothing to do.** One font (`contemp`, 1024x2048) in global. Picture and all 293 characters are byte-identical in this retail copy, Russian release and demo, and cover all of Russian, Polish and
  Czech (Hungarian lacks ő ű). (`tools/lang/font_check.py`; the character code is a u16, the next u16 is junk.)
- **Recomp:** it always ran in English because the engine never gets a language. `tools/lang/language_switch.patch` answers `Win::Aspyr::GetLanguage` (0x42015840) from `MAD2_LANGUAGE=ru`.

## Audio languages in this retail copy (the "Polish audio" report)
- Voices in the .arc files: English, French, German, Italian, Spanish, Dutch, Swedish. No Polish, Czech or Russian.
- **Movies: true.** `intro.bik` (title, DutyFree) and `planecrash.bik` (DutyFree, Prepare2Launch_Plane) have 11 sound tracks: default English, then track ids = IG_CORE_LANGUAGE: 6 English, 8 French,
  5 Dutch, 9 German, 14 Italian, 20 Russian, 22 Swedish, 21 Spanish, **3 Czech, 18 Polish**. Speech recognition agrees for all 10 languages in planecrash, and for Polish, Czech, Russian, Spanish and Swedish in intro. Same files in the Russian release.
  So these movies need nothing for the new languages.

## Russian text in the retail levels
Pak entries are linked by position. The Russian release has its own ENGLISH.pak, so it can be compared with retail's (`tools/lang/lang_fit.py`):
- **40 of 46 levels fit as they are.** VolcanoRave fits too, one prompt has other wording (sticks instead of keys).
- Dam_Busters, IslandFever, MartyRace, Soccer: 1-4 extra voice entries, so the entries need reordering (texts are equal). Not done.
- global: older build (499 texts, retail 492, 7 demo texts in between). Every retail text has a Russian one; reordering works (`global_text_in_retail_order.py`).
- Voice streams: all lines except `if_scarebird_3` (IslandFever) and the 4 mono penguin intros nobody uses (penguins2). In the Russian release itself map.arc lacks two Nana laughs
  (DB_Section3_Laugh4/5) that map.bld uses; they are in its Dam_Busters.arc.
- Adding a file to a .bld: `add_pak/` then `fix_hash_range.py`. **Header word 5 is the hash search range, not a "memory pool index"** as launcher/iga calls it (retail .bld always have 1). With 9 files the
  range is 2; with 1 the engine does not find level.bld and the screen stays black. The launcher's packer uses that word to decide on compression, so it needs a fix before it can add languages.
- **Tested in the recomp:** Russian release as is (title); retail + Russian (global, title, Waterhole, BraveNewWild): title in Russian, English and German from the same files; Waterhole and Brave New Wild ran 230 s with Russian voices only, also the chatter
  from global.arc. (Reads that start in another language's file are block alignment / read-ahead.)

## Demo content in Russian
- Demo level texts: all have a Russian version (Waterhole_Demo: all but a placeholder "XXX"). Of the demo menu texts, "Restart Demo", "Play Demo", "If you restart your progress will be lost." and the
  title are in English in the Russian files too.
- The demo global's texts are exactly the Russian release's English texts (499), so its RUSSIAN.pak fits the demo global.
- Voices: all demo lines exist in Russian; the renamed Waterhole intro can use the normal Russian intro sound.
- Not in Russian: the pictures `demo_endscreen(_169)`, `demo(_169)`, the localized `loadscreen_waterhole_demo(_169)`, and the title demo's trailer. Use the English ones.
- Still to do: build the RUSSIAN.pak of the demo levels (voice order differs from the full levels).

## Done (2026-12-22): Czech, Polish and Russian in an install
- **Player's view:** launcher row *Extra languages* takes a copy of the Czech, Polish or Russian release (game folder, or directly the folder with the .bld files); *Install [Update]* adds it; row *Language* chooses. The other seven
  languages now work too (`MAD2_LANGUAGE`, the switch is in `source/runtime/linux_runtime.c`; English = unset). An original retail folder without an install offers the seven.
- **The three releases are one build:** same 46 levels, same entry order, same texts order. All three are **fully voiced** (`/czech/`, `/polish/`, `/russian/` in the .arc files). Missing in Czech and Polish: `wh_ambient3_zebra1`; in Russian: `if_scarebird_3`
  and 4 unused penguin intros. Unique voices: 255 / 236 / 246 MB.
- **What did not fit:** MartyRace (1) and Soccer (4) have extra entries in front, which are dropped. Dam_Busters and IslandFever have theirs at the end: harmless. global: put into retail order. The new cheats' names are translated in these three languages
  (`BASE_*` in `tools/content/texts.py`; the other languages keep the English names).
- **Demo levels:** made from the demo's English file with the release's voices and texts, so the demo's pictures stay English. "Restart Demo", "Play Demo" and the progress warning are our translations (they were English in all three releases).
- **Pack:** `patches/languages` (24 deltas, 0.9 MB) = the release's text file -> ours, for title, DutyFree, global, MartyRace, Soccer and the 3 demo levels; everything else is taken as it is. Made by `tools/lang/fit_releases.py`, called by
  `tools/content/build_packs.sh` when `CZECH= POLISH= RUSSIAN=` name the releases' `Content/Streams/win`. **Its global/title/DutyFree build on new-cheats and demo-levels, so give the three folders whenever those are rebuilt**; an install refuses a pack that does not fit (`built_on`).
- **Size:** retail + demo + 10 languages 6.18 GB (retail alone 6.29 GB).
- **Tested in the recomp from a trial install, no crash:** Polish title and shop, Russian Waterhole and pause page, Czech MartyRace and demo with its pause menu, Polish pause page (texts and accents right). The voices were not listened to (sound is muted in tests).
- The Polish ISO: files are in the installer's cabinet under short names; the real names are in the MSI's File table. The extracted copy is `mad2poland/win` (3.8 GB, 91 files); it is the Polish source for the launcher and for the pack.
- Not carried over: the releases' own versions of a few loading pictures (6 Czech, 10 Polish, 1 Russian; same names as retail's, so the game cannot tell them apart by language).

## One file per language (2026-12-22, replaces "Extra languages" in the launcher)
(Changed 2026-12-25: the `.lang` files are not handed out. The launcher row Extra languages makes them from the player's copies, or takes finished ones; an install needs all three.)

Players only need the international version. `patches/languages/CZECH.lang`, `POLISH.lang`, `RUSSIAN.lang` (267 / 248 / 259 MB) hold that release's text files of all 46 levels and every
voice recording once (1542 / 1542 / 1538); `launcher/langpack.go` describes the layout. Install takes texts and voices from there and puts the small deltas of `patches/languages` on top.
Made once per release, needs that release: `mad2launcher --root . --make-lang-file DIR`. They only change if the release does, not with new-cheats; the deltas do (`build_packs.sh`).
They are too big for a git repository: hand them out as separate downloads. They are recordings and texts of the game.

## Launch levels (2026-12-23)
new-cheats adds five texts (`Switcher_*`) to Prepare2Launch and Prepare2Launch_Plane, so `fit_releases.py` also reads those two and IslandFever (the source of the texts) from each release and puts the grown paks into patches/languages.
