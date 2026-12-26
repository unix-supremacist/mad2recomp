# Controllers and button icons (recomp only, 2026-12-22)

## Controllers (`source/runtime/native_xinput.h`)
- Everything goes through SDL3 and reaches the game as XInput pads. Every controller SDL knows works, also when plugged in later. A joystick SDL has no layout for (at least 2 axes
  and 8 buttons) gets the usual layout of plain USB pads; a `gamecontrollerdb.txt` next to the recomp (or `MAD2_GAMEPAD_DB=file`) corrects or adds layouts.
- Players are numbered in the order in which the pads were first used: the first button press makes player 1, a second pad becomes player 2.
- Rumble: XInputSetState is passed to SDL (`MAD2_NO_RUMBLE=1` = off). Not verified with a real pad.
- Steam Controller / Puck work directly (played with a real one, 28de:1304). `MAD2_STEAM_SAFE=1` is only for a device that hangs SDL: it makes the game **ignore Valve controllers**.
- The game shows key or button names by the device that was used last, and builds a text when it appears: use the pad once before opening a screen to see buttons there.
- Tests: `MAD2_VIRTUAL_GAMEPAD=1` + `MAD2_VIRTUAL_GAMEPAD_AS=054c:0ce6` (pretend to be that pad) or `joystick:0079:0006` (one SDL has no layout for). `MAD2_VIRTUAL_GAMEPAD=0` with a real pad.

## Button icons (`source/runtime/native_icons.h`, `launcher/icons.go`)
- `MAD2_ICONS=auto|xbox|playstation|nintendo|modern|modern-xbox|modern-playstation|modern-nintendo|first|first-xbox|first-nintendo|first-pc` (launcher row *Button icons*); auto follows the pad in use, `modern` too but with the
  Kenney pictures. Changes while playing. `MAD2_ICONS_FILE=path` = other file. Log: `mad2-icons: picture N (WxH) in style S` when a picture is replaced.
- Replaced when the texture is uploaded: the button cells of the font `contemp` (1024x2048, y 948..1012) and eight 256x256 pictures (light bulbs and round buttons for A/B/X/Y).
- Nothing of the game is shipped: at the first launch the launcher makes `button-icons-1.bin` in its settings folder (about 5 s, once) from the player's `global.bld` + `RitesOfPassage.bld` and `icons/kenney`
  (30 originals of Kenney's "Input Prompts", CC0, 24 KB) and hands it over as `MAD2_ICONS_FILE`. Change the name (`iconsPath`) when the maker or the Kenney pictures change, else the old file stays.
- PlayStation: the PC files contain the round PS3 buttons (`xbox_a_ps3.png` ...), so the PS3 version is not needed; only its R and L stick buttons were never on PC, the font keeps RS / LS there.
- **First game's buttons** (2026-12-25): with a *First game* folder the launcher makes `button-icons-1-first-1.bin` instead (`iconsFirstPath`), the same nine sets and four more: 9 Xbox (from `rave.stream`: `xsprite`,
  `CIRCLESPRITE`, `SQUARESPRITE`, `TRIANGLESPRITE`, 64x64), 10 PlayStation, 11 Nintendo, 12 the PC version's own signs (`Game/Data/Images/Cross|Circle|Square|Triangle.png`: arrow, hand, swords, star).
  **11 Nintendo** comes from `first-game-icons/nintendo.png`, if the player puts it there: the sheet with the GameCube version's fonts (521x1682; the buttons at y 1005: A 5, B 37, Y 68, X 106, about 28 pixels, enlarged
  and smoothed). That folder is not shipped (game's artwork). File then `button-icons-1-first-1-n.bin`, row "Nintendo (first game)". Letters by place like the other Nintendo sets (bottom B, right A, left Y, top X = Switch pad,
  not the GameCube pad's own places). On bulbs the beans X and Y get a plain disc behind them, else the game's round button shows.
  10, and 11 without that picture, are Mad2's (`like` in `makeIcons`): the PC version has only 32x32 leftovers of cross, square and triangle (`SPRITE_X_BUTTON` ..., its `SPRITE_O_BUTTON` is a glow ring), and of GameCube just names
  (`FontTxd_NGC`, `..._ngc` texts). Still needed: the PS2's; a picture sheet like the GameCube's is enough.
  `first` follows the controller (PlayStation / Nintendo pad = Mad2's pictures until then), keyboard shows keys as with the other two "auto".
- Seen in game with a real controller: font prompts and the bulb (Waterhole, tightrope: PlayStation cross).
- Look at a file: `tools/gfx/view_icons.py FILE.bin OUT.png`. Without the file (game started without the launcher, or a separate demo without the game) the game keeps its own Xbox pictures.
  Set 0 has to be the game's own blocks byte for byte (that is how a picture is recognised). Checked 2026-12-24: identical to the former icons.bin; font seen in modern and PlayStation, signs replaced in both.
