# Lua modloader for the native recomp (2026-12-18)

The native32 runtime embeds Lua 5.4.8 and loads **single-file Lua mods** from
`./mods/` (or `MAD2_MODS_DIR=<dir>`). A mod is one top-level `.lua` file plus
optional assets under `mods/assets/...`; persistent data goes under
`mods/data/`. Shared Lua libraries live under `mods/lib/` and are loaded with
`require("<name>")` (they are not loaded as mods themselves).
Mods can draw 2D HUD overlays every frame, register pages in the Nuklear debug
menu, observe engine events, scan/read/write guest memory, call module
exports, and use the host APIs below.

The shipped mods replace the features that used to live inside the C overlay:

| Mod file | What it does |
|---|---|
| `mods/player_coords_editor.lua` | Player Coords editor menu page (live X/Y/Z editing) |
| `mods/fps_counter.lua` | FPS counter: any corner, text size, optionally the slowest frame of the last second (settings page, `mods/data/fps_counter.cfg`) |
| `mods/controller_remap.lua` | Controller Remap: every button, trigger and stick direction can count as any other one (settings page, `mods/data/controller_remap.cfg`) |
| `mods/speedometer.lua` | Speedometer: speed over the ground, top speed, optionally how fast you rise or fall; any corner, four units (settings page, `mods/data/speedometer.cfg`). After setlore's mod |
| `mods/player_coords_hud.lua` | mad2playercoords-style X/Y/Z HUD overlay + its settings page |
| `mods/live_cheats.lua` | Live Cheats page: new recomp cheat variables (`Cheat_*`) **and** the original 18 in-memory cheats from mad2debugmenu |
| `mods/save_editor.lua` | Save Editor page: save_game0..9 cheats, story progress, coins, CRC32 footer |
| `mods/igt_timer.lua` | IGT timer mod port: IGT/RTA/Playtime HUD, persistence, F9 / START+BACK reset, settings page |
| `mods/input_display.lua` + `mods/assets/input_display/*.bmp` | Input display mod port: Xbox icon HUD, d-pad dot, stick indicators, L3/R3 badges, settings page |
| `mods/chaos.lua` + `mods/lib/world_effects.lua` + `mods/assets/game_effects/coordinates.yaml` | Chaos Mode: every few seconds something happens to the picture (38 filters), the controls, the world or, with the shuffle mods on, to textures, texts and sounds, plus the `PodcastBreak` chaos effect (you supply the clips); names on the screen, how often for each, your own jumpscare pictures (config `mods/data/chaos.cfg`) |
| `mods/podcast_hud.lua` | Podcast HUD (`mad2musichud` style): now-playing `Music:`/`Podcast:` lines from the shared `media_status` interface, configurable position/size, 3 s stale timeout, settings page (config `mods/data/podcast_hud.cfg`) |
| `mods/twitch_chat.lua` | Twitch chat overlay (`mad2twitchchat` style): read-only anonymous IRC on `irc.chat.twitch.tv:6667`, no token, channel cap/lifetime/font/panel/emote-size settings, local PNG/GIF emotes, reconnect handling, settings page (config `mods/data/twitch_chat.cfg`) |
| `mods/twitch_controls.lua` | Twitch channel-point effect controls (`mad2twitchcontrols` style): authenticated EventSub WebSocket + Helix subscription, disabled by default, numbered `Reward<N>`/`Effect<N>` mappings, credentials never logged, shared effect dispatch, settings page (config `mods/data/twitch_controls.cfg`) |
| `mods/two_players.lua` | More Players: two to four on one screen (settings page, `mods/data/two_players.cfg`; see below) |
| `mods/randomizer.lua` + `mods/lib/route.lua` | Randomizer: the levels of a new game change places, and the coins and monkeys inside them (config `mods/data/randomizer.cfg`; see below) |
| `mods/monkey_name_randomizer.lua` | Shuffles the 100 Monkey Gallery name strings at runtime (menu page with Enable toggle + Reshuffle; config `mods/data/monkey_name_randomizer.cfg`) |
| `mods/romhack_loader.lua` | Romhack Loader: enables placement packs in `mods/data/romhack/*.pack` through the native `romhack` host layer, shows extra counts and toggles packs per install (off by default) |
| `mods/romhack_dev.lua` | Romhack Dev: authoring-only page/hotkeys to add a monkey or coin at the player's position, undo the last placement and write the pack atomically (off by default; config `mods/data/romhack_dev.cfg`) |
| `mods/texture_shuffle.lua` | Texture Shuffle: the pictures on scenery and models change places; menus, letters, button icons and effects keep theirs (config `mods/data/texture_shuffle.cfg`) |
| `mods/text_sound_shuffle.lua` | Text and Sound Shuffle: the game's texts, voice lines, sound effects and music change places, each on its own switch, from all languages if wanted (config `mods/data/text_sound_shuffle.cfg`) |

Shared libraries:

| Library | What it does |
|---|---|
| `mods/lib/level.lua` | `require("level")` → tracks the current level from generic `file_open` events; `level.current()`, `level.lower()`, `level.is(name)` |
| `mods/lib/settings.lua` | `require("settings")` → `load("name.cfg", defaults)` gives a table with the settings of the last time, `keep(cfg)` at the end of a page's `render` writes them if something changed |
| `mods/lib/effects.lua` | `require("effects").new()` → reusable effect registry/timer (`register`, `trigger`, `clear`, `tick`, `active`, `pick_weighted`) |
| `mods/lib/media_status.lua` | `require("media_status")` → shared in-process now-playing status for the `music`/`podcast` slots (`publish`, `set_podcast`, `set_music`, `clear`, `snapshot`, `subscribe`, `inject` test hook) |
| `mods/lib/romhack.lua` | `require("romhack")` → wraps the native `romhack` table and reads/writes strict placement packs safely (stable IDs, seq counters, retired IDs, atomic write) |

## More Players

Off by default; the mod's page is "Players" in the recomp menu. Up to four play in one picture, in every level where Alex, Marty, Melman, Gloria or Private walks. The camera follows the first player; whoever is
more than 25 m away (adjustable) is brought along, and F8 puts everybody next to the first. The others are the same kind of animal with another body: Alex gets the lions from Waterhole and Rites of Passage, Gloria the two hippos and Moto, Melman the one other giraffe (players 3 and 4 repeat it with a tint), and
Private gets Skipper, Kowalski and Rico. Zebras all look alike: Marty's doubles keep his own body. Each character has a fixed priority order; a body whose rig does not map is logged and rejected, and the next body is tried (with none left the double keeps player 1's looks). The global bodies stay usable after restarts and level transitions. Health is shared. When the first player becomes another character, so do the others.
Controls: with fewer controllers than players the first one has the keyboard; the page can fix either way. The plane, the jeep and the arcade's minigames, which have players of their own, are left as they are.
Code: `source/runtime/native_twoplayers.h` (the doubles), `native_figures.h` (the bodies; they are in `global.bld`, `tools/fold/figures_global.py`, from Waterhole, Rites of Passage, Wooing Gloria and penguins), Lua: `characters.players{on, players, leash, pads, call}`.

## Mods menu (Nuklear)

The built-in **Mods** page in the Nuklear debug menu lists every mod with an
enable checkbox, status/id and a **Reload** button, plus **Enable all**,
**Disable all** and **Reload all**:

- Unchecking a mod **live-unloads** it: its `on_frame` / `on_hud` callbacks
  stop, its menu pages disappear immediately, and its id is
  removed from `mods/data/enabled_mods.txt`.
- Checking a disabled mod **re-reads its `.lua` file from disk, runs `init()`
  again** and re-enables it live.
- **Reload** re-reads the mod's `.lua` file and replaces its callbacks/pages
  in place (state is recreated by `init()`); if the new file fails to load,
  the previous definition is kept.
- **Reload all** reloads every mod that is on.

**All mods are off until switched on**, there or on the launcher's Mods page; both keep `mods/data/enabled_mods.txt` (one id per line). A mod that is off
is only listed: `id` and `name` are read from its text and the script does not run, so write them as plain strings (`id = "my_mod", name = "My Mod"`).
`MAD2_MODS_ENABLE=all` (or `id,id`) switches mods on for one run without saving it (`run-monkey-isles.sh` does this for its companion mod).

Textures loaded with `gfx.load` are deduplicated by path, so reloading a mod
that loads assets (e.g. Input Display) reuses its textures and works without
restarting the game.

## Mod file format

A mod returns a table (or calls `modloader.register(table)`):

```lua
local mod = { id = "my_mod", name = "My Mod", version = "1.0" }

function mod.init()
    -- called once at startup, after engine modules are loaded (no D3D device yet)
end

function mod.on_frame(dt)
    -- called every rendered frame (dt in seconds), menu open or closed
end

function mod.on_hud(hud, viewport_w, viewport_h)
    -- draw immediate-mode HUD primitives under the Nuklear menu
    hud.text(20, 20, "hello from Lua", 0xFFFFFFFF, 2, true)
end

function mod.page_render(ui)
    ui.section("My Mod")
    local v = ui.prop_int_row("Value", 5, 0, 10, 1)
end

mod.page = { title = "My Mod", render = mod.page_render }
return mod
```

Optional callbacks: `init`, `on_frame`, `on_hud`, and a `page` table
`{ title = "...", render = function(ui) ... end }` (or `pages = { ... }` for
multiple pages from one file). Lua errors in a callback are logged as
`mad2-lua: <id>: <callback>: <message>`; a mod is disabled after 3 errors.

A mod may have a function `on_unload()`: called when it is switched off or loaded anew, to put back what it changed in the game's memory.

### Shared libraries (`mods/lib/`)

`package.path` includes `mods/lib/?.lua` and `mods/lib/?/init.lua`, so mods
can share helper code:

```lua
local level = require("level")   -- loads mods/lib/level.lua once per process
local cur = level.current()      -- e.g. "TITLE", "ISLANDFEVER", ...
```

`require` caches the result for the whole process, so shared libraries stay
loaded across mod enable/disable/reload (edit a library, then restart the
runtime or clear `package.loaded["name"]`). A library can subscribe to engine
events persistently with `modloader.on(event, fn, true)`; that subscription
is not removed when the mod that first required the library is disabled.

`mods/lib/effects.lua` is a reusable effect registry/timer. `require("effects").new()`
returns an independent registry (`register`, `unregister`, `resolve`, `get`,
`trigger`, `clear`, `clear_all`, `tick`, `active`, `active_names`,
`remaining_ms`, `set_display`, `pick_weighted`). Effect descriptors have `name`,
`display`, optional `aliases` (a list of stable alternative IDs), `weight`,
`min_ms`, `max_ms` and callbacks `apply(e, effects)` and optional
`clear(e, effects)` (if present the effect is timed/active until cleared).
`resolve`, `get`, `trigger`, `clear`, `is_active`, `remaining_ms` and
`set_display` accept the canonical name or an alias; duplicate or conflicting
aliases raise an error. `new(clock)` takes a function for the time in ms, for
effects that stand still in a pause. See `mods/chaos.lua` for a complete user.
`require("effects").dealers.NAME = { ready = fn, deal = fn }` lets the Chaos
Mode make a shuffle mod deal anew. On an inactive-to-active activation (after
the effect's `apply` returned successfully; manually triggered, timed or via
`effects.trigger`), `trigger` raises `modloader.emit("effects.activated",
canonical_name)`. Re-triggering an already active effect, a refused apply,
Clear and timer expiry do not raise it.

### Engine events

Runtime hooks publish generic events into a small history ring
(`MAD2_LUA_EVENT_RING = 1024` entries, newest kept on overflow). Lua callbacks
run on the render thread during `on_frame`, before mod `on_frame` callbacks:

| Event | Payload | Source |
|---|---|---|
| `file_open` | normalized guest path string | `CreateFileA/W` hook (all asset/save opens) |
| `file_delete` | normalized guest path string | `DeleteFileA` hook (save deletions) |
| `save_new` | number of the slot (0 to 3) | the title writes the empty save of a new game |
| `save_write` | number of the slot | the game has written a save |

Two events come at once, in the middle of the game's step, and not with the next picture:

| Event | Arguments | What for |
|---|---|---|
| `level_request` | `to, from, script, actor` | A script asks for another level. Return the name of a level and that one is loaded instead; return nothing and it stays as asked. `script` is empty when a mod asked |
| `level_start` | `level` | The objects of a new level are there, but none is awake yet: the moment for `objects.shuffle` and `vars.set`. Also after a Restart |

```lua
local tok = modloader.on("file_open", function(path)
    if path:lower():find("/streams/win/", 1, true) then log("opened " .. path) end
end)
-- tok can be passed to modloader.off(tok)
```

Subscriptions registered from mod `init()`, callbacks or pages are owned by
that mod and are removed automatically on unload/reload; errors count toward
the mod's 3-error limit. Subscriptions made at file top-level or with the third
argument `true` are persistent (`owner = -1`) and usually belong to shared
libraries. Use `modloader.events([name])` to inspect retained history (for
example to catch up after being enabled mid-game), and `modloader.emit(name,
...)` to raise a custom synchronous Lua event (`emit` callbacks receive the
extra arguments; nesting is capped at 8).

Shared effect activation event: `effects.activated` (payload: canonical effect
name, for example `NesChallenge` or `PongChallenge`) is emitted by
`mods/lib/effects.lua` when an effect becomes active from inactive, and is the
common hook used by `mods/challenges.lua` for the challenge achievements.

## Host API

Globals `modloader`, `mem`, `input`, `cheatvars`, `gfx`, `log` are available
in every mod (`mem` etc. are the same tables as `modloader.mem` etc.).

### modloader

| Function / field | Description |
|---|---|
| `modloader.version` | `"1.2"` |
| `modloader.log(fmt, ...)` | Write to stderr (`mad2-lua: ...`) |
| `modloader.register(tbl)` | Register a mod table from inside a script (alternative to `return tbl`) |
| `modloader.mods_dir()` | Absolute mods directory path |
| `modloader.data_path(name)` | Path under `mods/data/` (directory is created at startup) |
| `modloader.module_base(name)` | Guest base address of a loaded DLL (e.g. `"ActorInfoLib.dll"`), or `nil` |
| `modloader.modules()` | Array of `{ name, base, size }` for all loaded modules |
| `modloader.module_export(module, name)` | Guest address of an exported module symbol (e.g. a mangled C++ export), or `nil` if missing/forwarded |
| `modloader.call(addr[, a0, a1, a2, a3])` | Call a translated guest function (up to 4 integer stack arguments on a scratch stack) and return its `eax` integer; `nil` if `addr` is not a translated function. **Can crash the game if misused** |
| `modloader.call_this(ecx, addr[, a0, a1, a2, a3])` | Same as `call`, but sets guest `ecx` first (thiscall/member functions) |
| `modloader.read_pack(pack, file)` | A file out of a level pack as a string, e.g. `read_pack("Waterhole", "FRENCH.pak")`: from the override folder if it is there, else from the game folder; `nil` if there is none. The last pack stays open; `read_pack()` closes it |
| `modloader.pack_ids(pack)` | Table id → `true` of the sounds in a level's `.arc` (the ids are the hashes of their names) |
| `modloader.time_ms()` | Monotonic milliseconds (integer) |
| `modloader.save_dir()` | The game save directory (honours `MAD2_SAVE_DIR` / `MAD2_GAME_DIR`) |
| `modloader.save_slot()` | The slot that is being played (0 to 3), or `nil` |
| `modloader.change_level(name[, true])` | Loads a level. With `true`, `level_request` is sent first, as if a script had asked |
| `modloader.crc32(string)` | Standard CRC-32/IEEE (final XOR included) |
| `modloader.on(event, fn[, persistent])` | Subscribe to an engine or custom event; returns a handle (or `nil` if full) |
| `modloader.in_play()` | True while a level is really played: no title, menu, pause or scene |
| `modloader.time_scale([x])` | Lets the game's time run `x` times as fast (0.2 to 4, 1 = as always) until changed or the mod is unloaded; returns the present value |
| `modloader.shuffle_objects([seed])` | Before the next step of the game every object of the level trades places with another one that has the same script, sleeping ones too; the same seed gives the same places. Returns how many it were the last time |
| `modloader.files(folder[, recursive])` | Names of the entries in `mods/data/<folder>` (or an absolute folder); relative folders are made if missing. `recursive` returns subfolder paths with `/` (up to 1000 entries, depth 8); hidden names starting with `.` are skipped |
| `modloader.off(handle)` | Unsubscribe a handle returned by `modloader.on`; returns boolean |
| `modloader.events([name])` | Snapshot of the retained event history (oldest→newest) as `{seq, name, data}` tables, optionally filtered by event name |
| `modloader.emit(name, ...)` | Synchronously call all subscribers for `name` with the extra arguments; returns callbacks called |

`modloader.call`/`call_this` run guest code through the runtime's translated
function dispatcher with a dedicated scratch stack and only EAX is returned
(integers only; no float return values). Prefer them for small getter/helper
exports rather than arbitrary game logic from the render thread.

### mem — safe guest memory access

All accesses validate that the address/length lies in a loaded module image or
the guest heap; invalid addresses return `nil`/`false` instead of crashing.
Heap addresses allocated with `mem.alloc` are zeroed and stay valid for the
process lifetime.

| Function | Description |
|---|---|
| `mem.read_u8/i8/u16/i16/u32/i32/float/double(addr)` | Read a scalar → number or `nil` |
| `mem.write_u8/u16/u32/i32/float/double(addr, value)` | Write a scalar → boolean |
| `mem.read_bytes(addr, len)` | Read up to 1 MiB → string or `nil` |
| `mem.write_bytes(addr, string)` | Write up to 1 MiB → boolean |
| `mem.read_string(addr[, maxlen])` | Read a NUL-terminated ASCII/UTF-8 string (default 256, max 4096 chars) → string or `nil` |
| `mem.read_wstring(addr[, maxlen])` | Read a NUL-terminated UTF-16LE string and convert to UTF-8 (default 256, max 1024 code units) → string or `nil` |
| `mem.valid(addr[, len])` | Boolean |
| `mem.follow(root, offsets)` | Dereference `u32` at `root`, then follow each offset in the `offsets` array; returns the final address or `0` if any hop is unreadable/below `0x10000` |
| `mem.alloc(size)` | Allocate zeroed guest heap memory (1..16 MiB) → address or `nil` |
| `mem.heap_bounds()` | Returns `low, high` for the guest heap (`0x80000000`, current heap top) |
| `mem.scan_u32(value[, start[, stop[, step]]])` | Scan readable memory (default whole guest heap, `step=4`) for 32-bit values → array of addresses (capped at 65536 results) |
| `mem.scan_bytes(needle[, start[, stop[, step]]])` | Scan readable memory for a byte pattern → array of addresses |
| `mem.find_bytes(needle[, start[, stop[, step]]])` | First matching address or `nil` |

`scan_u32`/`scan_bytes`/`find_bytes` skip unreadable gaps and run synchronously
on the render thread; scanning the whole heap is fast in C but can cause a
brief one-frame hitch on large heaps. `mem.scan_bytes` returns every byte
offset unless you pass a `start`/`step` that enforces alignment; `scan_u32`
uses `step=4` by default.

### input

| Function | Description |
|---|---|
| `input.key_down(vk)` | True while the keyboard key with Win32 virtual-key code `vk` (e.g. `0x78` = F9) is held. Returns false while the Nuklear menu owns input. |
| `input.gamepad(index)` | **Raw** state: returns `nil` if disconnected, else `{ connected=true, buttons=mask, left_trigger=0..255, right_trigger=0..255, thumb_lx, thumb_ly, thumb_rx, thumb_ry }` for XInput index 0..3 (includes physical pads, virtual pad, keyboard-as-pad, `MAD2_PAD_SCRIPT` and `MAD2_PAD_FORCE`; never includes mod override layers). |
| `input.overridden_gamepad(index)` | Same table as `gamepad`, but with all active override layers applied — this is what the game receives (zero while the Nuklear menu owns input). |
| `input.add_override(spec)` | Add a layered input override and return an integer handle (`nil` if full/invalid). Layers apply in insertion order to every matching XInput slot. Owned by the calling mod unless `spec.persistent=true` (or called at file top-level) and removed automatically on mod unload/reload. |
| `input.update_override(handle, spec)` | Replace a layer's transform fields in place (keeps its position and, if `spec.player` is omitted, its existing target). Returns boolean. |
| `input.remove_override(handle)` | Remove a layer by handle; returns boolean. |

`input.buttons` exposes the button bit constants (`DPAD_UP`, `DPAD_DOWN`,
`DPAD_LEFT`, `DPAD_RIGHT`, `START`, `BACK`, `LEFT_THUMB`, `RIGHT_THUMB`, `LB`,
`RB`, `A`, `B`, `X`, `Y`) and `input.blocks` exposes the stick-direction block
bits (`LEFT_UP`, `LEFT_DOWN`, `LEFT_LEFT`, `LEFT_RIGHT`, `RIGHT_UP`,
`RIGHT_DOWN`, `RIGHT_LEFT`, `RIGHT_RIGHT`).

Override `spec` fields (all optional; omitted fields mean "no transform"):

| Field | Description |
|---|---|
| `player` | XInput slot `0..3`, or `"all"` (default: all controllers) |
| `persistent` | If true, layer is not auto-removed when the mod unloads (for shared libraries) |
| `force_hold_buttons` | Button mask OR'd into `buttons` |
| `force_block_buttons` | Button mask AND-NOT'd out of `buttons` |
| `map_buttons` | `{ [from] = to, ... }`, single button bits: `from` counts as `to` |
| `invert_buttons` | Button mask: these are down while they are up |
| `lag_ms` | Everything arrives so much later (at most 2000) |
| `remap` | `{ NAME = "NAME", ... }` with the names of `input.controls` (buttons, triggers `LT`/`RT`, stick directions such as `LEFT_UP`) or `"NONE"`: the first counts as the second. Done before the other fields |
| `snap_sticks` | Sticks know eight directions, all the way or not at all |
| `keyboard` | `false`: only for controllers. Otherwise the layers of player 1 also change the game's own keys and the mouse while they are what is played with (movement = left stick, arrow keys and mouse = right stick, arrow keys also D-pad) |
| `swap_ab`, `swap_xy` | Swap the A/B or X/Y button bits |
| `swap_sticks` | Swap left and right stick axes |
| `invert_lx`, `invert_ly`, `invert_rx`, `invert_ry` | Negate a stick axis (`-32768` clamps to `32767`) |
| `scale_l`, `scale_r` | Number `0..1`; scales both axes of that stick (presence enables scaling) |
| `bias_lx`, `bias_ly`, `bias_rx`, `bias_ry` | Additive axis bias (clamped to int16) |
| `block_stick_directions` | Bitmask from `input.blocks`: zeroes a stick direction when pushed that way |
| `force_lx`, `force_ly`, `force_rx`, `force_ry` | Exact axis value `-32768..32767` applied last (presence enables forcing; `0` is valid) |

Each layer applies its transforms in this fixed order: lag, button map and inverted buttons, hold/block buttons,
swap A/B, swap X/Y, swap sticks, invert axes, scale sticks, bias, block stick
directions, force axes. Multiple layers compose in insertion order, so e.g.
two effects of the Chaos Mode can be active together. The raw
`input.gamepad()` path is unchanged, so Input Display and hotkey detection
continue to see physical input while the game sees overridden input.

XInput button bits: DPAD_UP `0x0001`, DPAD_DOWN `0x0002`, DPAD_LEFT `0x0004`,
DPAD_RIGHT `0x0008`, START `0x0010`, BACK `0x0020`, LEFT_THUMB `0x0040`,
RIGHT_THUMB `0x0080`, LEFT_SHOULDER/LB `0x0100`, RIGHT_SHOULDER/RB `0x0200`,
A `0x1000`, B `0x2000`, X `0x4000`, Y `0x8000`.

### cheatvars — recomp cheat variables (new cheats)

Backed by `native_cheatvars.h` (the `Cheat_*` ValueInfos in `global.bld`).

| Function | Description |
|---|---|
| `cheatvars.names()` | Array of the names of all cheat variables in `CV_*` order |
| `cheatvars.get(name)` | Current value `0/1/2`, or `nil` if not found yet |
| `cheatvars.found(name)` | Boolean (object located and value valid) |
| `cheatvars.set(name, val)` | Writes `0..2` through `mad2_cv_write_all()`; returns objects written; the cheatvars thread persists it to `save_gameN.cheats` |
| `cheatvars.lend{ Name = true, Other = false }` | Cheats for a while: on or off only while a level is really played. The player's own state is back in menus, pauses, scenes and before every save, and nothing lent is ever saved. Also takes the game's own (`DF_Giant_Frogs`, `Cheat_GiantMangoes` …). `cheatvars.lend()` gives all back |
| `cheatvars.state(name)` | The player's own state (`0` locked, `1` off, `2` on), also while something else is lent; `nil` until it is found. Works for the game's own cheats too, which are searched for from the first call on |
| `cheatvars.who()` | Name of the figure that is played, `"Alex"` … |
| `cheatvars.count()` | Number of known cheat variables |

### gfx — textures

`gfx.load(path)` loads a 32-bit or 24-bit uncompressed BMP, an 8-bit
non-interlaced PNG (gray/RGB/palette/alpha, with tRNS) or a GIF (first frame
for an animation); relative paths are resolved against the mods directory,
e.g. `"assets/input_display/xbox_a.bmp"`. It returns an integer texture handle
or `nil`. D3D9 textures are created lazily on first draw and recreated
automatically after a device reset. `gfx.size(handle)` returns `width, height`
or `nil`.

`gfx.load_image(path)` decodes a PNG/GIF (or BMP) as an animated image and
returns a table `{ frames = { handle, ... }, delays = { ms, ... }, w = width,
h = height, count = frames }`, or `nil, error` when the file is missing or
unsupported. Up to 32 frames per image, 1024×1024 side, 8 MiB file and 16M pixels per image; GIF disposal 0–3, transparency and interlacing are handled,
and each frame is a normal texture handle usable with `hud.image`. Textures are
deduplicated by path (and `path#frame` for frame 2 onward) and released with
the rest of the Lua textures on device reset.

### net — TCP line client

A small non-blocking TCP client for mods (e.g. the Twitch chat overlay). Each
connection owns a detached host thread that resolves/connects (10 s connect
wait), splits incoming bytes into `\n`-terminated lines (stripping `\r`) and
flushes queued outgoing bytes, so the game thread never blocks. Calls work on
a numeric connection handle. The runtime closes all connections owned by a mod
when the mod is unloaded, disabled, auto-disabled or fails to load.

| Function / field | Description |
|---|---|
| `net.connect(host, port)` | Start a connection; returns an integer connection handle, or `nil, error`. At most 8 live handles in total (closed/errored handles keep queued lines until `net.close`). `host` is a name or numeric address, `port` 1–65535 |
| `net.send(handle, data)` | Queue bytes for sending (at most 256 KiB pending); returns `true`, or `nil, error` when closed/full |
| `net.poll(handle)` | Return a table of received lines (up to 1024 per call, oldest first) and the current status |
| `net.status(handle)` | Return `status, error_text`: `"connecting"`, `"connected"`, `"closed"` (peer closed cleanly) or `"error"` (connect/send/recv failure, text says why) |
| `net.close(handle)` | Close and release the handle (worker shuts down and frees the slot); returns `true` if the handle existed |
| `net.active()` | Number of connection slots currently in use (mostly a test/diagnostic helper) |

Receiving at most 256 queued lines: the oldest are dropped when full. Lines
longer than 4096 bytes are discarded up to the next newline. Plain TCP only (no
TLS). Platform limits: Linux and Windows desktop builds use BSD sockets/Winsock;
Android uses bionic sockets and the app manifest has `INTERNET` permission. The
UWP/Xbox build stubs the API out (`net.connect` returns `nil, "network sockets
are not available in the UWP build"`) because plain Winsock is outside the UWP
import allowlist.

### http — asynchronous HTTP client

`http.request{ method = "POST", url = "https://...", headers = { ... }, body = "..." }`
starts one request on a detached host thread and returns an integer handle, or
`nil, error`. `method` defaults to `GET`; header names/values must be strings
and may not contain CR/LF (headers are limited to 16 KiB, request/response
bodies to 1 MiB). Up to 4 requests may be live at once. The runtime never logs
URLs, headers or bodies. Handles owned by a mod are closed when the mod is
unloaded, disabled or fails to load.

| Function / field | Description |
|---|---|
| `http.request(opts)` | Start a request; returns a handle or `nil, error` |
| `http.poll(handle)` | While pending returns `nil, "pending"`; when done returns `{ status = code, body = text, error = text }` and releases the handle (`status = 0` means a transport error; non-2xx bodies are returned but not logged by the runtime); `nil, "missing"` for an unknown handle |
| `http.close(handle)` | Cancel/release; returns `true` if the handle existed |
| `http.active()` | Number of request slots in use |

### ws — WebSocket client

`ws.open(url[, headers])` opens a WebSocket (`ws://` or `wss://`) and returns
a handle or `nil, error`; headers follow the same table/CR-LF rules as `http`.
Up to 4 connections may be live. The background thread performs the RFC 6455
handshake, answers ping with pong, reassembles fragmented text/binary
messages, rejects messages over 1 MiB, queues up to 128 received messages and
64 outbound messages (256 KiB), and shuts down on close/unload/disable/failed
load. `ws.poll` drains up to 64 messages per call and works even after the peer
closed so final frames are not lost. No URLs, headers or payloads are logged.

| Function / field | Description |
|---|---|
| `ws.open(url[, headers])` | Start connecting; returns a handle or `nil, error` |
| `ws.send(handle, text)` | Queue a text message (max 1 MiB); returns `true`, or `nil, error` if closed/full |
| `ws.poll(handle)` | Return `frames, status, error`: a table of received message strings (oldest first, up to 64), the connection state (`"connecting"`, `"open"`, `"closed"`, `"error"`, `"missing"`) and the last error text |
| `ws.status(handle)` | Return `exists, status, error` without draining frames |
| `ws.close(handle)` | Close/release the handle; returns `true` if it existed |
| `ws.active()` | Number of WebSocket slots in use |

Platform matrix for `http`/`ws`: plain `http://` and `ws://` use BSD
sockets/Winsock and work on Linux, Windows desktop and Android (with the
`INTERNET` permission); the Windows desktop runtime additionally supports
`https://`/`wss://` through WinHTTP (`-lwinhttp`). Linux and Android builds
have no TLS library and return a clear
`... is not available on this platform (use ... for a local mock/proxy)` error
for `https://`/`wss://`; the UWP/Xbox build stubs the whole API with
`network sockets are not available in the UWP build`. Real TLS/WinHTTP and
Android networking remain to be hardware-verified separately.

### sound — sounds of a mod

`sound.load(path)` loads a `.wav` (8 or 16-bit PCM) or `.ogg` (Ogg Vorbis) file (relative paths as in `gfx.load`), returns a handle or `nil`; at most 32 cached sounds (up to 32M decoded mono frames each, 64M frames in total). `.mp3`, `.m4a` and other formats are not supported.

| Function | Description |
|---|---|
| `sound.load(path)` | Decode a clip to mono, return a handle or `nil`; the same path returns the same handle |
| `sound.duration(handle)` | Duration in seconds, or `0` for an invalid handle |
| `sound.play(handle[, volume[, duck]])` | Play once over the game's own sound at the effects volume, up to 11 at once; returns a voice id or `nil`. `volume` is clamped to `0..1`; `duck=true` lowers the game's audio (and looping shuffleboard music) to 25% while this voice plays |
| `sound.playing(id)` | True while the voice with that id is playing; finishes by itself at the clip end (or by the wall-clock fallback when no audio device is mixing) |
| `sound.stop(id)` | Stop that voice; returns true when it was playing |
| `sound.release(handle)` | Free a cached clip when none of its voices is playing; returns true when freed |

`sound.play` returns a voice id, or `nil` when it cannot play; old scripts that ignore the return value keep working.

### vars — variables of the game's scripts
The whole numbers that the scripts share, by the names they have there (`"Waterhole_Complete"`, `"start_point"`).

| Function | What it does |
|---|---|
| `vars.get(name)` | The value, or `nil` when there is none of that name now |
| `vars.set(name, n)` | Sets it; `false` when there is none. Whatever is part of a save is saved with the next one |

### objects — the things standing in a level

| Function | What it does |
|---|---|
| `objects.shuffle(seed, groups)` | For `level_start`. Each group is a script name or a list of them, and its objects trade places: `{ { "Generic_Coin.ai", "MonkeyPickup.ai" }, "Crocodile.ai" }`. The same seed gives the same places in the same level. What a script has to wake, what hangs or dives, and what stands far from everything else stays where it is |
| `objects.remove(name)` | Takes an object out of the level |

### libretro — user-supplied libretro cores

Clean-room bridge for embedding libretro cores supplied by the player. **No libretro core, ROM, BIOS/firmware or copyrighted game file is bundled or downloaded.** Relative paths resolve against the mods directory. Each `open` creates one independent core instance (up to 8 open engines; cores are arbitrary user libraries, so engines are isolated by `id`).

| Function | Description |
|---|---|
| `libretro.platform()` | `"windows"`, `"linux"`, `"android"` or `"uwp"` |
| `libretro.available()` | `true` on Linux/Windows/Android; `false, reason` on the UWP stub (arbitrary user DLLs cannot be loaded there) |
| `libretro.open{ core=, system_dir=, save_dir=, hardware_render=, variables= }` | Loads the core (`dlopen`/`LoadLibrary`) and calls `retro_init`; returns `id` or `nil, reason`. `variables` is a table of fixed `key=value` core options answered to `GET_VARIABLE` (no per-core options UI). `hardware_render=true` negotiates an OpenGL hardware context through a hidden SDL3 window and FBO; if no OpenGL context is available the core's request is refused and `load_game` reports a clear error (select a software renderer in the core instead) |
| `libretro.close(id)` | Unloads the game, calls `retro_deinit`, closes the module; returns boolean |
| `libretro.load_game(id, path)` | Loads a ROM/game file and starts the audio stream (best effort); returns `true` or `false, reason` (missing BIOS/firmware, unsupported format, refused hardware context). `need_fullpath` cores receive the path; others receive the file bytes |
| `libretro.unload_game(id)` | Calls `retro_unload_game`; returns whether a game was loaded |
| `libretro.reset(id)` | Calls `retro_reset`; returns boolean |
| `libretro.run(id, { buttons=, lx=, ly=, rx=, ry=, pulse_r= })` | Calls `retro_run` synchronously on the render thread. `buttons` is a 16-bit libretro joypad mask; analog values are -32768..32767; `pulse_r=true` holds `JOYPAD_R` (id 11) for that frame only; returns boolean |
| `libretro.info(id)` | Table: `loaded`, `core_loaded`, `game_loaded`, `width`, `height`, `base_width`, `base_height`, `max_width`, `max_height`, `fps`, `sample_rate`, `pixel_format` (0=0RGB1555, 1=XRGB8888, 2=RGB565), `hardware_render`, `hardware_negotiated`, `frame_serial`, `core_name`, `core_version`, `system_dir`, `save_dir`, `game_path`, or `nil, "unknown libretro engine"` |
| `libretro.frame(id)` | `width, height, pixels` of the latest video frame converted to BGRA with 4 bytes per pixel, or `nil` before the first frame |
| `libretro.draw(id, x, y, w, h)` | Inside `on_hud` only: draws the latest frame into the HUD (nearest-neighbour sampler; one reusable HUD texture) and returns boolean |

Engines opened by a mod are owned by that mod: disabling/unloading it, its auto-disable after repeated errors, a failed reload rollback, or a failed script load closes its engines automatically. `retro_run` is never called from a worker thread; audio is dropped when no SDL3 stream/device is available and never blocks a frame. There are deliberately **no save states, no rewind, and no per-core option/config UI** (matching the source mod's limits). Platform limits: Linux/Windows desktop/Android load user-supplied shared libraries (`.so`/`.dll`); UWP reports the API unavailable (stub); hardware OpenGL depends on SDL3 creating a context (software cores work without it).

### achievements — achievements of a mod
They stand in the achievements window (Tab / Select) beside the game's own, give the same notice, and are kept in the same file (`achievements.txt` beside the saves), keyed by their stable id, also while the mod is off or absent.

**Ids and ownership.** Every mod achievement id must begin with the mod's own id and a dot: `<mod id>.<name>` (for example `my_mod.hopper`). `id` may be up to 70 characters and may not contain a space, tab, newline or `#`. `achievements.define` raises a Lua error (returning false and the message through `pcall`) when called outside a running mod, for a bad id, for an id in another mod's namespace or owned by another mod, or for one of the game's own ids. Re-registering the same id from the same mod (for example on reload) updates its name, text, points and `want` while keeping its unlocked timestamp and progress. `unlock` and `progress` only accept the calling mod's own active ids; `get` and `list` include the game's own and active mod achievements. The game's ids and entries are never changed by mods.

**Reload and unload.** A mod's registrations and Lua callbacks are removed on unload/disable: its achievements disappear from the menu, `get`, and `list`, and stale `unlock`/`progress`/`get` calls fail. Its saved lines stay in `achievements.txt` untouched (also when other mods save), and reappear with the same unlocked state and progress when the mod returns or is re-enabled. A reload that fails keeps the previous loaded definition and its achievements.

| Function | What it does |
|---|---|
| `achievements.define{ id=, name=, text=, points=, want= }` | Once, in `init` or at the top of the file. `id`: must begin with your mod id and a dot, never change it later. `points` and `want` may be left out; `want` = how many, when there is something to count. Raises a Lua error with the reason if the id cannot be used |
| `achievements.unlock(id)` | true when it was still locked, false when already unlocked. Only a mod's own active achievements; the game's are earned |
| `achievements.progress(id [, n])` | Sets how many there are now, unlocks at `want`; returns the number, also after a restart of the game. Only a mod's own active achievements |
| `achievements.get(id)` | `id, name, text, points, have, want`, and `unlocked` (seconds since 1970) or nil. The game's own and active mod achievements; raises a Lua error for an unknown or unloaded id |
| `achievements.list()` | All ids of the game and active mods |
| `achievements.finished(id)` | Unlocks one of the game's own for a finished level. Only in a randomized save, where the game's flags do not tell what was played |

```lua
achievements.define{ id = "my_mod.hopper", name = "Hopper", text = "Jump 100 times.", points = 5, want = 100 }
-- each jump:
achievements.progress("my_mod.hopper", achievements.progress("my_mod.hopper") + 1)
```

### fx — picture filters

`fx.set{ {"name", n1, ... n8}, ... }` sets this mod's chain of filters; they run one after the other on the finished picture of every frame, under
everything mods draw and under the program's own menu, until the next call. `fx.set{}` ends them; unloading the mod does too. Lists of
different mods run one after the other in mod load order, and within a chain the list order is the order of application. A chain holds at
most 16 entries (a longer list raises a Lua error). `fx.names()` lists all built-in names, `hold`/`inside_out`, and every currently
defined custom filter. Numbers left out are 0. The built-in shaders are in `tools/gfx/fx.hlsl` (compiled ahead of time by
`tools/gfx/build.sh`).

| Filter | Numbers |
|---|---|
| `invert` | how much (1 = all) |
| `view` | angle (radians), size (**1**, not 0), moved x, y, stretched x, y (**1**; -1 = mirrored), 1 = black around it, 0 = mirrored |
| `tint` | times red, green, blue, brightness before that (**1**), plus red, green, blue, color (1 = full, 0 = grey) |
| `mix` | red out of r, g, b; 0; green out of r, g, b; blue takes the rest |
| `pixels` | size of a block |
| `split` | red moved x, y, green x, y, blue x, y (points) |
| `vignette` | how dark, from which distance (0 = middle) |
| `waves` | how far, how many, phase |
| `melt`, `kaleidoscope` | seconds / angle |
| `echo` | share of the new picture |
| `lines` | phase, how many, how dark |
| `twice` | moved x, y, how strong |
| `tiles` | how many each way |
| `bars` | black at top and bottom, at the sides (shares) |
| `eyelids` | 1 = open, 0 = closed |
| `small` | x, y, width, height of the small picture (shares), 1 = over the big one, 0 = over black |
| `lens` | above 0 a bulge, below a dent |
| `steps` | brightness steps for each color |
| `sketch` | 0 = on paper, 1 = outlines over the picture |
| `chop` | the upper half moved by so much, the lower one the other way |
| `whirl` | angle in the middle (radians), how far out it reaches (1 = half the height) |
| `inside_out` | none: the world is drawn with the far sides of everything instead of the near ones (from the next picture on) |
| `hold` | none: the last picture stays |

#### Custom mod filters

A mod can add its own full-frame pixel shader alongside the built-ins and chain it with them:

| Function | Description |
|---|---|
| `fx.define(name, source)` | Compile and register a custom filter. `name` must be `<mod id>.<name>` (1..70 characters, no spaces/tabs/newlines/`#`); a compile error, invalid name, foreign-owned name, full table (32 filters total) or oversized shader raises a Lua error with the reason and leaves any previous definition unchanged. Re-registering the same name from the same mod replaces its source. Returns nothing on success |
| `fx.undefine(name)` | Remove one of this mod's custom filters and drop it from every active chain; returns `true` if it existed, `false` if not. Removing another mod's filter raises a Lua error. Definitions are also removed automatically when their mod is unloaded/disabled or auto-disabled |

The `source` argument is HLSL for Shader Model 3 (`ps_3_0`), with the entry point
`float4 fx_main(float2 uv : TEXCOORD0) : COLOR`. The runtime prepends these declarations and helper macros:

```hlsl
sampler2D s0 : register(s0);    // input picture
sampler2D s1 : register(s1);    // this filter's previous-frame result (the 'old' chain state)
float4 src : register(c0);      // 1/width, 1/height, width, height of the picture
float4 dst : register(c1);      // same for the render target
float4 a : register(c2);        // numbers 1..4 of the fx.set entry
float4 b : register(c3);        // numbers 5..8 of the fx.set entry
float4 t : register(c4);        // t.x = game clock seconds (mod 1000), yzw = 0
#define LUMA float3(0.299, 0.587, 0.114)
#define PIC(p) tex2Dlod(s0, float4(p, 0, 0)).rgb
#define OUT(c) return float4(c, 1)
```

For example:

```lua
fx.define("my_mod.pulse", [[
float4 fx_main(float2 uv : TEXCOORD0) : COLOR {
    float3 c = PIC(uv);
    float k = 0.5 + 0.5 * sin(t.x * a.w);
    return float4(saturate(c * a.rgb + b.rgb * k), 1);
}
]])
fx.set{ { "fx.invert", 0.25 }, { "my_mod.pulse", 1, 0.5, 0.2, 2, 0.2, 0.1, 0, 0 } }
```

`a` and `b` are the eight numbers from the `fx.set` entry after the name. In the chain, `s0` is the result of the
previous filter (or the finished game picture for the first filter), and `s1` is the previous frame saved after the last
filter. Parameters are passed per chain entry, so the same registered filter can be used several times with different
values. Source is limited to 64 KiB, may not contain `#include` or NUL bytes, and the compiled D3D9 program must stay
within 512 Shader Model 3 slots (the same Microsoft limit the built-ins obey). It is compiled with the shipped
`vkd3d-shader` library (overridable with `MAD2_NATIVE_D3DX_COMPILER`); if the library is missing the Lua error says so.
If the graphics driver still refuses a filter at device creation, only that filter is skipped and the rest of the chain
runs; the failure is logged. Device resets, window resizes and format/MSAA recreations release and recreate the compiled
shaders from the stored bytecode, and a failed definition never changes the active chain. Custom filters use the same
full-frame pass, state save/restore, sRGB/format handling and device-reset path as built-ins, so they work with D3D9,
D3D11/DXVK, the Linux/Android renderers and Xbox/UWP through the same SM3 path. Real GPU/driver visual verification is
platform-specific; see `tools/test/fx_custom_test.py` for the headless compile, chain, pixel, cleanup and live-disable
checks.

### hud — 2D overlay drawing (inside `on_hud`)

Colors are `0xAARRGGBB` (D3DCOLOR; text alpha 0 is treated as opaque for
convenience in `ui`, but `hud` uses alpha as given).

| Function | Description |
|---|---|
| `hud.rect(x, y, w, h, color)` | Filled rectangle (blended) |
| `hud.outline(x, y, w, h, color)` | 1px rectangle outline |
| `hud.image(tex, x, y, w, h, tint)` | Draw texture handle modulated by `tint` (`0xFFFFFFFF` = full, `0x64646464` = dim) |
| `hud.text(x, y, text, color[, scale[, outline]])` | Draw ASCII text with the built-in 8×12 bitmap font; `scale` default 2 (=16×24 px glyphs), `outline` default true (black 4-way outline) |
| `hud.text_width(text[, scale])` | Width in pixels |
| `hud.write(x, y, text, color[, big])` | Text in the smooth letters of the recomp menu, which grow with the picture; `big` for a heading |
| `hud.write_size(text[, big])` | Its width and height in pixels |

### ui — Nuklear page widgets (inside a page `render(ui)`)

Colors are `0xAARRGGBB`.

| Function | Description |
|---|---|
| `ui.row(height, cols)` | Start a dynamic row with `cols` columns (for custom layouts) |
| `ui.label(text)` / `ui.label_colored(text, color)` | Label in current layout |
| `ui.label_wrap(text, height, color)` | Wrapped label in its own row |
| `ui.space(height)` | Vertical spacer |
| `ui.section(text)` | Gold section heading |
| `ui.hint(text[, height])` | Gray wrapped hint (default height 34) |
| `ui.button(label)` | Button in current layout → clicked boolean |
| `ui.button_row(label)` | Full-width button → clicked boolean |
| `ui.checkbox_row(label, bool)` | Label + `On/Off` checkbox row → new boolean |
| `ui.prop_int_row(label, value, min, max, step)` | Label + int property widget → new integer |
| `ui.prop_float_row(label, value, min, max, step[, inc_per_pixel])` | Label + float property widget → new number |
| `ui.slider_float_row(label, value, min, max[, step])` | Label + slider → new number |
| `ui.text_row(label, value[, max_len])` | Label + single-line text edit (default max 128 chars) → new string |

## Notes

- `MAD2_MODS_DIR` overrides the mods directory; `MAD2_MENU=0` hides the
  Nuklear menu but Lua mods (including HUDs) still run.
- Lua standard libraries are open (`io`, `os`, `string`, `table`, `math`, ...),
  so mods can persist simple files with `io.open`; use
  `modloader.data_path(name)` for the mods data folder.
- New engine features should be built from the generic layers first (events,
  `mem` scanners/string readers/pointer chains, `modloader.module_export` +
  `call`/`call_this`, shared `mods/lib/` helpers) rather than adding one-off
  host bindings; `mods/lib/level.lua` is the reference example of tracking the
  current level purely from `file_open` events and the event history.
- HUD draws run inside the D3D9 `EndScene` hook before the real EndScene, with
  D3D state saved/restored and the runtime state cache invalidated, same as
  the Nuklear overlay.
- The runtime compiles Lua 5.4.8 from `source/runtime/third_party/lua/*.c`
  into `source/build/native32/lua/*.o` and links those objects into
  `bin/mad2-retail` (see BUILDING.md).

## Monkey Name Randomizer (`mods/monkey_name_randomizer.lua`)

The mod finds the global `Monkey Names` ScriptSet in guest memory (by scanning
for the string, then the pointer to it, then the 100-entry ScriptGroupStack and
each `StringInfo +0x20` UTF-16 display pointer), shuffles those 100 pointers,
and writes them back without touching any file. It runs automatically once
global data is loaded; its Nuklear page has an **Enabled** toggle and a
**Reshuffle** button, and persists only the enabled flag in
`mods/data/monkey_name_randomizer.cfg`.

More names (2026-12-25): `mods/assets/monkey_names.txt`, one per line, 100 of them, join the draw
(`extra = true` in the script; delete the file or a line to leave them out).

Tested with `MAD2_MODS_DIR=test_mods_monkey MAD2_OVERRIDE_DIR=$PWD/override-retail`:
log `monkey_name_randomizer: applied (auto) set=0x817d2418 data=0x817d2458, 98 changed; Adrian->Terrence, Albert->Gordon, ...`;
an external `/proc/<pid>/mem` check showed 100 unique displayed names. Names are
shuffled for the session (the original pointers are not restored on disable;
re-enable/reshuffle or restart for a new order). The mod uses
`string.format` when logging (the Lua `modloader.log` does not printf-format
extra arguments).


## Character Switcher (`mods/character_switcher.lua`, 2026-12-26)
Play as any actor of the level that has a model and a script. F6 next, F7 or Shift+F6 previous playable character, F5 puts the player back at the camera (also after the debug camera); the page "Characters" lists all.
Port of the mad2modloader mod. The work is done by `source/runtime/native_charswitch.h`: it calls the engine's own functions for removing, resetting and controlling an actor, moves the controller and the camera, and
undoes a switch when the new one does not come alive. Objects that were never meant to be played mostly just stand or fall. Settings: `mods/data/character_switcher.cfg`.

Table `characters`: `list()` (name, script, kind, address), `switch(address)`, `next(+1 or -1)`, `respawn()`, `remove()`, `status()`, `options{...}`.

## Text and Sound Shuffle (`mods/text_sound_shuffle.lua`, 2026-12-26)

Switches for texts, voices, effects and music, and one for "all languages" (else only the language being played). A moment after a level is loaded, every text
is given another text of the same kind (as many numbers and lines, about the same length) out of all levels, and every sound another sound of its own kind.
Left alone: Yes, No and everything about saving; button pictures; the music of the three levels that go along with their song. "Shuffle again" draws anew;
switching an option off puts everything back. No file is changed. How it finds texts and sounds in memory is described at the top of the script.

## Chaos Mode (`mods/chaos.lua`, 2026-12-27)

Took over Input Chaos and Game Effects of rc6. The clock runs only while a level is played (`modloader.in_play()`); in a pause the picture and the
buttons are normal and the running effects go on afterwards. A new level ends all of them. An effect is one entry (`picture`, `controls`, `add`):
`fx(e, seconds)` returns the filters of this frame, `e.pad` is an input override, `start`/`stop`/`every`/`ready` do the rest.
Test aid: "One after the other instead of by chance" goes through all of them in order.
Jumpscares show a picture of the player's own from `mods/data/jumpscares` (.bmp, 0.5 to 1.5 seconds) and play the .wav of the same name
or, for one without, any .wav that has no picture; none come with the release.
Controls reach the controller, the keyboard as controller, and the game's own keys and mouse when those are played with.

### Chaos Mode input effects

The input effects are layered overrides (`input.add_override`), so several can
run at once and clearing one leaves the others untouched. Source IDs are
stable names or aliases usable through `effects` (`mod.effects` from the Chaos
mod exposes the registry used by the director):

| Source ID | Canonical effect | Display | Behaviour / config keys |
|---|---|---|---|
| `JoystickReversal` | `Reversed` | Reversed Controls | Picks 1–2 eligible axes fresh each trigger. Eligibility: `rev_lx`, `rev_ly`, `rev_rx`, `rev_ry` (all on by default). Duration: `rev_min_ms`/`rev_max_ms` (10000/20000). Display lists the picked axes, e.g. `Reversed Controls (left X, right Y)`; no eligible axes gives `Reversed Controls (none)`. |
| `StickPercentLimit` | `StickLimit` | Limited Stick Range | Picks one percent in `stick_min_percent`..`stick_max_percent` (10..70 default) and scales the enabled sticks to it: `stick_l`, `stick_r` (both on by default). Duration: `stick_min_ms`/`stick_max_ms` (10000/20000). |
| `SwapAB` | `SwapAB` | Swapped A/B | Swaps the A and B buttons. Duration: `swap_ab_min_ms`/`swap_ab_max_ms` (10000/20000). |
| `SwapXY` | `SwapXY` | Swapped X/Y | Swaps the X and Y buttons. Duration: `swap_xy_min_ms`/`swap_xy_max_ms` (10000/20000). |
| `RandomPressStart` | `RandomPressStart` | Phantom Start Presses | Pulses Start for 150 ms at random intervals in `press_start_min_ms`..`press_start_max_ms` (2000..15000), for `press_start_duration_ms` (60000). |
| `RandomPressA` | `RandomPressA` | Phantom A Presses | Same 150 ms pulses at `press_a_min_ms`..`press_a_max_ms` (1000..5000), duration `press_a_duration_ms` (60000). |
| `RandomPressB` | `RandomPressB` | Phantom B Presses | Pulses B at `press_b_min_ms`..`press_b_max_ms` (1000..2000), duration `press_b_duration_ms` (60000). |
| `PressY` | `PressY` | Phantom Y Presses | Pulses Y every `press_y_interval_ms` (1000), duration `press_y_duration_ms` (60000). |
| `PressX` | `PressX` | Phantom X Presses | Pulses X at `press_x_min_ms`..`press_x_max_ms` (10000..20000), duration `press_x_duration_ms` (60000). |
| `StickDirectionDisable` | `NoDirection` | Disabled Stick Direction | Picks one of eight left/right stick directions and blocks it; display names the stick and direction, e.g. `Disabled Stick Direction (right stick, left)`. Duration: `stick_disable_duration_ms` (60000). |

Each input effect keeps its own weight in `chaos.cfg` (`w_<canonical name>`) and
its duration/interval keys above; the Chaos Mode page exposes them under
Controls. `input_broadcast` (default true) sends overrides to all four XInput
slots, matching the source mod's default, or set it to 0 with `input_player`
0..3 to target one controller. Overrides still reach the game's keyboard and
mouse path unless the target excludes player 1. The existing recomp-only
effects (`ButtonSwap`, `Phantom`, `SwapDpad`, `SwapSticks`, `StickDrift`,
`Jitter`, `AxisLock`, `EightWays`, `Lag`, `ButtonInvert`) remain available.
`lua5.4 tools/test/input_effects_test.lua` checks the Lua specs, labels,
durations and weights; `tools/test/input_override_test.c` checks the native
transforms with scripted raw/overridden pad states.

### External effect triggers

Other mods can trigger any registered effect through the shared event bus:
`modloader.emit("effects.trigger", effect_id[, source])`. Chaos Mode listens
for this event and calls the same activation path as its **Now** button and
test triggers, resolving the canonical effect name or a stable alias
(case-sensitive; unknown IDs log `Chaos: external trigger ...: unknown effect`).
This keeps external mappings stable when display names change. Source IDs for
graphic effects also resolve as aliases (`InvertColors` → `Invert`,
`EliminateChannel` → `NoColor`, `Pixelate` → `Pixels`, `InvertX` → `Mirror`,
`InvertY` → `UpsideDown`, `SplitChannels` → `Split`, `MixupRgb` → `MixColors`,
`Vignette` → `Tunnel`, `SineDisplace` → `Waves`, `ThermalInversion` →
`Thermal`, `InvertedCulling` → `InsideOut`, `CRTScanlines` → `Lines`,
`DoubleVision` → `Double`, `TextureTileGrid` → `Tiles`).

### Emulator and standalone challenges

Chaos Mode registers three emulator challenges and five self-contained standalone games through the shared effect registry, in the **Challenges** category (default weight 5, manual/no auto-revert timer, `w_<effect id>` weights in `mods/data/chaos.cfg`). They use the common activation path (`effects.trigger` → `effects.activated`), so manual Now/test triggers count as activations. Clear, switching, level changes, unload and the universal quit release the controller block and restore the game picture.

**Emulator challenges:** `NesChallenge` (Super Mario Bros.), `NesLostLevelsChallenge` (SMB2/Lost Levels, FDS) and `N64Sm64Challenge` (Super Mario 64). Two independent libretro engine instances are kept (one NES/FDS, one N64); NES and N64 can stay loaded at the same time, switching games in one engine unloads the old ROM first, and the other engine is untouched. `Clear` pauses an emulator challenge (core and ROM stay loaded, input block released, picture restored); re-triggering the same game resumes it; `RefreshGameKey` unloads/reloads the active ROM with fresh random-level selection (or restarts an active standalone game); disabling the Chaos mod or shutdown closes the engines.

Configuration lives in `chaos.cfg` and on the **Chaos Mode → Challenges** page:

| Keys | Meaning / defaults |
|---|---|
| `nes_core` (`nescore/fceumm_libretro.so`), `nes_dir` (`nescore`), `nes_rom` (`nescore/smb1.nes`), `nes_lost_levels_rom` (`nescore/smb2j.fds`) | User-supplied NES/FDS core and ROMs; `nes_dir` is both libretro system and save directory and must contain `disksys.rom` for FDS |
| `n64_core` (`n64core/mupen64plus_next_libretro.so`), `n64_dir` (`n64core`), `n64_rom` (`n64core/sm64.z64`), `n64_renderer` (`hardware`) | User-supplied N64 core/ROM; `hardware` = GLideN64 OpenGL FBO, `software` = Angrylion |
| `nes_user_index` / `n64_user_index` / `standalone_user_index` (0..3), `nes_broadcast` / `n64_broadcast` / `standalone_broadcast` (`true`) | Raw controller slot fed to the challenge and whether the game's own input is blocked on all slots or only that slot |
| `mute_music` (`false`), `mute_music_toggle_vk` (`0x75` = F6), `auto_stop_on_level_complete` (`true`), `random_level_start` (`true`), `include_hard_worlds` (`false`, parked/inert for SMB as in the source), `debug_force_world` (`0`, 1..8), `debug_force_level` (`0`, 1..4), `debug_force_hard_world` (`false`, parked/inert) | NES-specific source behavior (MuteMusic via NES RAM music queues; level-complete detection via world/level/operation RAM; RandomLevelStart writes world/level RAM; debug overrides force the pick) |
| `test_clear_vk` (`0x76` = F7), `refresh_game_vk` (`0x52` = R), `nes_test_trigger_vk` (`0x77` = F8), `nes_lost_levels_test_trigger_vk` (`0x74` = F5), `n64_test_trigger_vk` (`0x4E` = N), `standalone test keys` (default 0 = off) | Virtual-key codes; `0` disables a key |
| `chess_ai` (`true`), `minesweeper_width` / `minesweeper_height` (9 / 9), `minesweeper_mines` (10) | Standalone game options (chess AI on = opponent, off = two players) |

Relative paths resolve against the mods folder. Missing core/ROM/BIOS files are logged with the reason and the effect is not applied (so it cannot unlock its achievement); auto-chaos also skips `NesLostLevelsChallenge` when `disksys.rom` is absent. No core, ROM or BIOS is bundled. Input mapping while active: NES raw pad A→libretro A (bit 8), B/X→libretro B (bit 0), Start, Back→Select, D-pad/left stick→directions, plus FDS disk-swap handling that watches NES RAM `DiskIOTask` changes 2/3 and pulses libretro R (id 11). N64 maps Xbox A→Retro B (N64 A), X→Retro Y (N64 B), Start, LB/RB→L/R, left trigger (>30)→L2 (Z), D-pad and left/right sticks with negated Y (positive down). The N64 core options are forced to the source's hardware set (`gliden64`, `dynamic_recompiler`, `hle`, deadzone 15, sensitivity 100, texture cache/LOD/shaders on, cache 8000) or software set (`angrylion`, `dynamic_recompiler`, `cxd4`, deadzone 15, sensitivity 100). There are no save states, rewind or per-core option UI.

**Standalone challenges:** `PongChallenge`, `SnakeChallenge`, `TetraminosChallenge`, `ChessChallenge` and `MinesweeperChallenge` are hand-written pure-Lua games (`mods/lib/challenge_games.lua`) with opaque full-screen drawing (`mods/lib/challenges.lua`; 640x480 4:3 canvas centered with black bars on wider screens), using no copyrighted assets, cores, ROMs or BIOS. Input is read raw from the configured controller (game input blocked as above) and keyboard: arrows/WASD move, Space/Z action, X/C secondary, Enter start, Backspace back; Back+Start (keyboard Backspace+Enter) held for 0.5 s quits. Rules: Pong has two paddles, ball physics, scoring, CPU opponent, win/restart; Snake has movement, growth, self/edge collision, scoring, game over/restart; Tetraminos has 7 pieces, spawn/move/rotate, collision, line clears, score, game over/restart on a 10x20 board; Chess enforces complete legal moves (castling, en passant, promotion, check, checkmate, stalemate) with an optional simple AI or two-player mode; Minesweeper guarantees first-click safety and supports reveal/flag, valid mine generation (configurable width/height/mines), win/loss and restart. Clear (or quit) stops the game, releases input and restores the picture; there is no auto-revert timer.

**Challenge achievements (`mods/challenges.lua`):** one achievement per challenge with stable IDs `challenges.nes`, `challenges.nes_lost_levels`, `challenges.n64_sm64`, `challenges.pong`, `challenges.snake`, `challenges.tetraminos`, `challenges.chess`, `challenges.minesweeper` (5 points each). They unlock once on the first inactive-to-active activation via the shared `effects.activated` hook, never on loading the mod, changing settings, Clear/expiry, or a refused activation (missing files); re-activation is idempotent and unlocks persist in `achievements.txt` by ID. The achievements come from this separate mod, so disabling it hides them without deleting saved lines, while the Chaos challenge effects remain available.

Headless tests: `lua5.4 tools/test/challenge_games_test.lua` (123 rule-logic checks: chess perft/castling/en passant/promotion/checkmate/stalemate, AI legality, Pong/Snake/Tetraminos/Minesweeper), `lua5.4 tools/test/challenges_lifecycle_test.lua` (295 mocked lifecycle/input/achievement checks) and `python3 tools/test/challenges_test.py` (real title-screen runs with `tools/test/mock_libretro.c` as a synthetic 32-bit core: raw bridge frames/formats/variables/RAM/input/pulse/hardware FBO/missing files/rollback/cleanup, NES features/FDS/Clear/refresh/pixels, N64 software+hardware, raw input while blocked, all eight unlocks and persistence, standalone canvases/quit, live disable/enable/reload and absent-mod save lines, native achievements unchanged). Real commercial cores/ROMs/BIOS, audible audio, and Windows/Android/Xbox loading remain to be verified separately.

## Twitch chat overlay (`mods/twitch_chat.lua`)

Standalone mod (page **Twitch Chat**, config `mods/data/twitch_chat.cfg`) porting
`mad2twitchchat`: read-only anonymous Twitch IRC on `irc.chat.twitch.tv:6667`,
no OAuth token, no chat sending (only the login/join and PONG replies the IRC
server requires). The default `channel` is empty, which disables both the
overlay and all network activity. Config keys: `channel` (case-insensitive,
leading `#` removed), `emotes_dir` (default `emotes`, relative to
`mods/data/` or absolute), `max_messages` (default 15, max 100),
`font_size` (default 16; maps to the built-in 8×12 bitmap font scale with line
height `max(12*scale + 6, emote_size + 4)`), `width` (default 350),
`margin_right` (20), `margin_top` (20), `emote_size` (16), and
`message_lifetime_seconds` (120; system/status messages share the same cap and
lifetime). `host`/`port` default to Twitch and can be changed for a local mock
server/tests.

The panel is right-aligned to the top of the screen, draws the purple
`Twitch Chat (#channel):` header, purple usernames, white message text and gold
system messages (`Connecting...`, `Connected...`, `Connection failed...`,
`Disconnected...`, `Reconnecting (requested by Twitch)...`) into the same
message list, word-wraps at `width` (continuation indent 16 px), and removes
messages older than the lifetime even when the channel goes quiet. It handles
`PING` → `PONG`, `PRIVMSG` parsing, Twitch `:tmi.twitch.tv RECONNECT` (closes
and retries after 1 s; ordinary disconnects retry after 2 s, connect failures
after 5 s), and logs status and chat lines with `Twitch chat:` in the runtime
log. Settings changes (channel, host/port, emote folder, sizes) are applied
live: a changed channel/host closes the old connection, clears messages and
reconnects.

Local emotes are matched case-insensitively by filename (stem) to chat words:
`.png` (static) and `.gif` (static or animated, using `gfx.load_image` frame
delays) are supported; `.webp` files are ignored with a one-time warning. No
emote images are bundled. Test hooks: `mod.test_snapshot()`,
`mod.test_emote_frame(word, now_ms)` and `mod.test_state()`. Headless checks:
`lua5.4 tools/test/twitch_chat_test.lua` (mock `net`/server logic: handshake,
PING/PONG, PRIVMSG, RECONNECT/retry timing, cap/lifetime pruning, emote
scanning/frame timing, layout and unload cleanup) and
`python3 tools/test/twitch_chat_test.py` (real runtime title-screen run against
a local mock IRC server: IRC handshake/PONG/reconnect, log checks and rendered
overlay pixels for header/system colors plus PNG/GIF emotes). Platform limits:
the socket API (`net`) is stubbed on UWP/Xbox; Android has `INTERNET` permission
but real phone networking was not hardware-verified; live Twitch connectivity
needs a real network and was not part of the headless tests.

## Twitch channel-point controls (`mods/twitch_controls.lua`)

Standalone mod (page **Twitch Controls**, config `mods/data/twitch_controls.cfg`)
porting `mad2twitchcontrols`: authenticated Twitch EventSub over WebSocket plus
Helix subscription creation. It is **off by default** (`Enabled=false`). Config
keys match the source names: `OAuthToken` (user access token with
`channel:read:redemptions`), `ClientId`, `BroadcasterUserId`, `MappingCount`
(default 1, 0–32), and numbered `Reward<N>`/`Effect<N>` pairs; mapping 1
defaults to `Reverse My Controls` → `JoystickReversal` (the stable alias of
the recomp `Reversed` effect). Empty reward or effect names are skipped.
Reward titles are trimmed and matched case-insensitively; effect names are
resolved through the Chaos Mode registry/aliases via
`modloader.emit("effects.trigger", effect, "twitch")`. Optional
`EventsubUrl`/`HelixUrl` config keys default to
`wss://eventsub.wss.twitch.tv/ws` and
`https://api.twitch.tv/helix/eventsub/subscriptions` and may point at a local
`ws://`/`http://` mock or TLS proxy.

Protocol behavior matches the source: connect, require `session_welcome`,
store its session id, POST a version 1
`channel.channel_points_custom_reward_redemption.add` subscription with
`condition.broadcaster_user_id` and `transport {method="websocket", session_id}`
and the `Authorization: Bearer ...`/`Client-Id`/`Content-Type` headers, expect
HTTP 202 (other statuses are logged without the response body and leave the
WebSocket connected for keepalives until the next session). Notifications read
`payload.event.reward.title`, log `Reward '...' -> Effect '...'`, and activate
the mapped effect. `session_keepalive` is ignored; `session_reconnect` uses the
source's documented v1 simplification: close the WebSocket/HTTP request, then
reconnect from scratch (new welcome and new subscription) after 1 s; ordinary
disconnects retry after 2 s, connect failures and a 15 s welcome timeout retry
after 5 s. Config changes to connection fields reconnect immediately.
Credentials are never logged — config summaries only report `token set=`,
`client id set=` and `broadcaster id set=` booleans, and HTTP bodies/response
bodies are not logged. The OAuth token is stored in the plaintext config file,
as in the source.

The settings page has text rows for the credentials/endpoints and mappings,
the mapping count, **Reconnect now** and **Reset Twitch Controls defaults**.
Test hooks: `mod.test_snapshot()` (state without credentials) and
`mod.test_match_reward(title)` (mapped effect or `nil`). Headless checks:
`lua5.4 tools/test/twitch_controls_test.lua` (mocked HTTP/WebSocket:
disabled/missing-credential modes, welcome/subscription JSON and headers,
HTTP 202/401, case-insensitive/trimmed rewards, JSON escapes/surrogates,
reconnect/disconnect/timeout timings, platform-unavailable handling, settings
page/config persistence, credential redaction and unload cleanup) and
`python3 tools/test/twitch_controls_test.py` (real runtime title-screen run
against local mock HTTP + WebSocket servers over plain `http://`/`ws://`:
handshake, welcome, Helix POST, reward notification -> Chaos effect activation,
`session_reconnect` reconnection/resubscription and log redaction). Platform
limits are the same as `http`/`ws` above: Windows desktop can use real
`wss://`/`https://` via WinHTTP; Linux/Android builds can use plain local
mock/proxy URLs but have no TLS; UWP stubs the API. Live Twitch validation
needs real user credentials and network and was not part of headless tests;
Windows WinHTTP, phone and console networking remain hardware-unverified.

## PodcastBreak and Podcast HUD (`mods/chaos.lua`, `mods/podcast_hud.lua`, `mods/lib/media_status.lua`)

**PodcastBreak** is the `PodcastBreak` chaos effect (`display`: `Podcast Break`, default weight 5 in the `Podcast` category). It picks a random clip from the folder configured by `podcast_folder` in `mods/data/chaos.cfg` (default `podcast` = `mods/data/podcast`; relative folders are under `mods/data`, absolute paths are accepted, subfolders are scanned recursively). Supported clips are `.wav` (8 or 16-bit PCM) and `.ogg` (Ogg Vorbis); no clips are bundled and `.mp3`/`.m4a` are not decoded. Without a playable clip the effect refuses to activate and logs the reason instead of getting stuck active.

The effect starts the clip with `duck=true` (so looping background audio, including the game's own audio and shuffleboard music, is at 25% while it plays), has no auto-revert timer, ignores a re-trigger while already active, and self-clears when `sound.playing` reports the clip finished. External `clear`, a level change, unload or `Clear all` stops the voice, releases the cached clip and clears status. `Socket`/`mad2music`, excluded player processes and the full background-music player are not used.

`podcast_test_vk` in `chaos.cfg` is the test-trigger virtual key (default `120` = F9, as in the source mod; `0` disables it; the IGT timer also uses F9 by default). The page shows the folder/clip count and a **Rescan podcast clips** button. The test key triggers PodcastBreak in play even when automatic chaos is off.

**Podcast HUD** is a separate mod (`mods/podcast_hud.lua`, page "Podcast HUD", config `mods/data/podcast_hud.cfg` keys `enabled` default on, `font_size` default 16, `x` default 20, `y` default 230). It draws `Music: <track>` (color `#96DCFF`) and/or `Podcast: <track>` (color `#FFC83C`) at `(x, y)`, with `x`/`y` in screen pixels and `font_size` mapped to the built-in bitmap font scales (`16 -> 1`, `24 -> 2`, `36 -> 3`, line spacing `12*scale + 6`). Unknown track names show `(unknown)`. It loads without the chaos mod and draws only while status is fresh: with no published update for 3 seconds (`mad2musichud`'s timeout), both lines hide. The `music` slot exists in the shared interface but currently has no background-music producer in the recomp, so normally only the podcast line appears.

Both feed through `require("media_status")` rather than a socket or external process: `publish({ podcast = { playing = true, track = "Episode" } })` (or `set_podcast`/`set_music`) refreshes the status clock, `clear("podcast"|"music"|nil)` hides slots, `snapshot(now_ms, stale_ms)` returns copies with `fresh`, and `subscribe(fn)` receives snapshots on changes. PodcastBreak heartbeats once per frame while a clip is active. Test hooks: `mod.test_inject(snapshot, now_ms)`, `mod.test_clear(slot, now_ms)` and `mod.test_snapshot(now_ms)` on the HUD mod (or `media_status.inject/clear/snapshot` directly). Headless tests: `lua5.4 tools/test/podcast_test.lua` (status, manual/tick effects, HUD layout/staleness/config, chaos trigger/hotkey/cleanup, fallback failures) and `cc -O1 -ffunction-sections -fdata-sections -Wl,--gc-sections tools/test/modsound_test.c -o /tmp/mad2_modsound_test -lm -lpthread` (WAV/OGG decoding, cache, voice status, duck flag, stop/release, wall-clock finish; includes a synthetic 0.2 s Ogg Vorbis fixture). Actual audio mixing through an output device and real Windows/phone/Xbox playback remain to be verified separately.

## Randomizer (`mods/randomizer.lua`, 2026-12-28; guaranteed routes 2027-01-01)

It works on **new games**: switch it on in the recomp menu (`), page Randomizer, then start one. The drawing belongs to that save (`save_gameN.randomizer`
beside it), so ordinary saves next to it stay ordinary, and a randomized one goes on as it was drawn, whatever the settings say later. With the mod
off, such a save is an ordinary one that has got as far as its flags say.

- **Levels.** The story has 17 places and the arcade 8, and any level can have any place. Finishing the level in a place leads to where the story would have gone from there.
  A mini-game in the story counts as finished when you leave it ("Exit Minigame" on the pause page, or "Quit" in its own menu, where it goes when it is over); a story level in the arcade is played as in the story.
- **Guaranteed 100% completion — definition and scope.** For every accepted seed/settings combination the generated mapping is proved completable:
  - **Everything required to finish:** all 25 routed places are reachable and completed — the 17 story places ending with the Dam Busters place leading to Credits, and all eight arcade/mini-game units (Jungle Chess, Monkey Match, Diving, Mini Golf, Hot Durian, Juicy Juicy, Musical Chairs, Soccer; Diving/Mini Golf are one routed unit each). The Diving and Mini Golf units cover their location/course menus; shop-bought bonus diving locations, bonus mini-golf holes, alternate chess AIs, the bonus card-match card and the first game's golf remain optional purchases, not part of the route proof.
  - **All collectibles and their gates:** all 100 regular monkeys plus Pietro (101) and all 1600 coins must be reachable. This includes the four Volcano Rave songs bought for coins at the effective 25-coin tier (songs 1–3 each give one regular monkey, song 4 gives Pietro, and all four spawn Volcano Rave's 100 coins), the Waterhole's 25 monkeys and 120 coins, the 10-monkey Waterhole repair door, the Fix the Plane 20/30/40/60 monkey checks (its 100 check is goal text only) and the 300 coins/extras behind them, Welcome to Africa's 12 early monkeys plus 3 monkeys and 100 coins (and extras) after Rites of Passage has been played, the Waterhole hub's stage/door progression, the Watercaves→Wooing Gloria chain, and the Waterhole-side-trip/onward ordering. Old audited structural bans stay: the Dam Busters place never holds Fix the Plane or the Waterhole, and neither is ever placed in a mini-game place.
  - **In-level assumptions and exclusions:** traversal abilities, climb sections, local keys/items and individual pickups inside a level are vanilla and not moved by the route randomizer; only coins/monkeys/enemies are shuffled inside levels, so a loaded level is assumed completable as in the original. The audited scripts have no cross-level ability/key gate beyond the monkey counts and Volcano Rave song purchases above. Optional shop items (cheats, costumes, alternate AIs, bonus mini-game content), standalone quick-play Arcade mode of story levels (such as Dr. Melman/Volcano Rave arcade), and extra native achievements beyond finishing the levels are not required for this 100% guarantee.
  - **Romhack placements:** extra monkeys/coins placed in the 25 routed levels (including the golf/diving level aliases) are included in the targets and in gate/coin timing; placements in levels outside the routed places are not part of the route proof (their coin value still affects the host's scaled song price, which the checker enforces). The loader syncs all six effective gate thresholds, per-level extra monkeys and coin values, whether scaling counts Pietro, the effective 25-coin song price, and holds the vanilla policy until scaled thresholds are ready (`lua5.4 tools/test/romhack_route_sync_test.lua` checks this).
  - **Accepted settings/seeds:** any seeded draw, `levels` on (`all` mixes everything, `kind` keeps story and mini-games in their own pools) or off (`off` keeps the identity route), the in-level coin/monkey/enemy toggles, and any romhack price/gate policy for which a checked mapping exists. Every accepted mapping passes `R.check` (the complete conservative checker in `mods/lib/route.lua`): up to 1000 ordinary shuffles are tried; if all fail, a deterministic fallback tries the identity route and then fixed cyclic arrangements preserving the story/mini split, and returns the first mapping that passes. If no mapping can pass the current host policy (for example a price policy that makes the four required songs unaffordable from the available coins), `R.new` returns `checked=false` with the reason and `randomizer.lua` declines to start a randomized round (logs why, writes no sidecar) rather than accepting an unproved route.
- **Design (approaches compared):** (a) a constructive backbone/invariant buckets would need progression logic in the generator and shrinks seed variety; (b) a bare shuffle plus complete validator/reroll keeps the generator tiny but can stall under hostile host policies unless it has a repair/fallback; (c) the chosen hybrid keeps the plain shuffle and the two fixed structural bans, moves all progression knowledge into one complete checker (`R.check`), and adds deterministic fallback/repair when the reroll budget runs out. The old heuristic monkey-sum/threshold filter is gone. Seeds and generation are deterministic; `lua5.4 tools/test/route_test.lua 1000` proves 1000/1000 seeds for `all` and `kind` plus `off` in about 2 s. Under vanilla, every structurally valid random mapping sampled passed the checker; the checker still rejects adversarial maps/policies and reports why.
- **The map** shows the levels you have been to. The page of the mod lists them with their places, and can show the whole route.
- **Coins and monkeys** trade places inside their level, the same way each time it is loaded. Monkeys that dive or hang and those a script brings stay.
- **Crocodiles and lions** of the Watering Hole trade places too, if switched on.
- Achievements for finished levels count for the level that was really played.
- **State and tests.** The sidecar stores the mapping plus done/seen/played/won/at/hub state (unchanged format); restart/Continue keep the same route and progress. `lua5.4 tools/test/route_test.lua [SEEDS]` checks every generated seed, the exact 25-slot/101-monkey/1600-coin/4-song/Credits completion state, malformed and banned maps, exhaustive small permutations (5! and several 4-slot subsets), policy combinations (gates, Pietro counting, extras, coin scaling, song price), an 80-case native-formula policy sweep, deterministic fallback and explicit rejection of impossible policies, the exact hub/onward/Watercaves/Fix the Plane transitions, and a save/restart/Continue round-trip.

## Texture Shuffle (`mods/texture_shuffle.lua`, 2026-12-26)
Page "Texture Shuffle": scenery, models, and "mix" (one pot for both); "Shuffle again" deals anew, switching off puts everything back.
It looks through the engine's memory for texture bindings (vtable 0x2802add4: +0xc slot, +0x10 texture) and textures (0x2802ad64: +0x2c image; image 0x220be02c: +8 name, +0x18 format)
and exchanges the image pointers of textures that are bound to slot 0 only, within the same format. Left alone by name: shared textures, shaders, letters, sprites, particles, button icons, menus.
Before a level changes, everything is put back, and the new level is shuffled when it has loaded.

## Bob-omb Battlefield warps (not a Lua mod, 2026-12-19)

The SM64 Bob-omb Battlefield replacement level's four warp pads are native
in-level warps, not a Lua mod: the converter repurposes BNW trigger actors
(`Teleporter(0)Entrance`, `Teleporter(0)Exit`, `SteamVent(LowerExit)`,
`BBeam_03`) running the donor's own `BNW_Teleporter.ai` teleporter script, with
an extended startup branch table for the `0B<->0C` and `0D<->0E` pairs. The
earlier `mods/bob_warps.lua` + `mods/data/bob_warps.cfg` mod was removed. See
`SM64-LEVEL-CONVERTER-NOTES.md` for the in-level warp details.


## Romhack extra collectibles

The host layer (`source/runtime/native_romhack.h`) loads placement packs from
`mods/data/romhack/*.pack` and clones the level's own coin/monkey actors with
`AbstractPlacement::AddClone`. Extra actors carry IDs `>= 1000000`; the
one-time script patch built by `tools/content/build_packs.sh` (step
`tools/content/build_romhack.py`) keeps normal presentation, magnet/repulser
behavior and pickup removal while routing bookkeeping to the host. The game's
save file and format are untouched; collected extra IDs live in the per-save
sidecar `save_gameN.romhack` beside the slot (with `.replaced`, `.corrupt` and
`.deleted_by_game` preserved files).

Pack format (strict line-based ASCII, one directive per line):

```
romhack-pack 1
id test
name Waterhole test
version 1
seq Waterhole monkey 2
seq Waterhole coin 2
entry Waterhole coin 1 50.32 0.98 -94.49 0
entry Waterhole monkey 1 56.32 0.98 -94.49 0
```

- `id <pack>`: `[A-Za-z0-9_-]+`; `name` is plain words; `version` positive int.
- `seq <level> <kind> <next>`: next creation sequence for that level/kind (must be larger than every used/retired sequence).
- `retired <level> <kind> <seq>`: retired IDs are never reused.
- `entry <level> <kind> <seq> <x> <y> <z> <yaw> [value]`: value defaults to 1 (coins; 1..1000) and is always 1 for monkeys. The stable ID is `<pack>.<level>.<kind>.<seq>`.
- Canonical levels are the `.bld` basenames (`Waterhole`, `FixThePlane`, `BraveNewWild`, …).
- Caps: 16 packs, 4096 entries total, 256 per level, 512 live actors, 4096 collected records.
- Duplicate IDs, reused retired IDs, missing/duplicate seq counters, unknown levels/kinds, malformed lines and non-finite coordinates reject the pack. Same-kind entries within 0.1 m of each other are kept but logged as a warning.

For local testing, a pack under the per-install `mods/data/romhack/` folder can
place extra coins and monkeys (for example one coin and one monkey in Waterhole;
`mods/data/` is not part of the release). `romhack_loader.lua` exposes pack toggles, extra counts
and the scaling policies on its **Romhack** page; `romhack_dev.lua` is the
off-by-default authoring mod (F10 add monkey, F11 add coin, F12 undo by
default) that writes packs only and never edits level files or saves.

### Host API and persistence

Lua API (`mods/lib/romhack.lua` wraps the native table; collection emits the
`romhack_collected` event with the stable ID):

| Function | What it does |
|---|---|
| `romhack.reload()` | Re-reads `mods/data/romhack/*.pack`; keeps per-pack enabled preferences |
| `romhack.packs()`, `romhack.placements([level])` | Pack metadata and entries with stable ID, kind, coordinates and collected flag |
| `romhack.counts([level])` | Extra monkeys/coins and coin value totals/collected for all packs or one level |
| `romhack.collected()` / `romhack.is_collected(id)` / `romhack.collect(id)` | Collected ID query and host-side test hook (also marks dirty for the sidecar; the `romhack_collected` event fires once when a new ID is recorded) |
| `romhack.player()` / `romhack.level()` / `romhack.state()` | Capture query and live host state/error |
| `romhack.enabled([bool])` / `romhack.set_pack(id, bool)` | Enable/disable the layer or one pack; disabling removes live actors and stops policies |
| `romhack.set_price_policy(on, multiplier[, cap])` | Shared buyable price policy (default off, multiplier 1, cap 9999) |
| `romhack.set_gate_policy(on[, multiplier])` | Shared monkey-gate policy (default off, multiplier 1) |
| `romhack.policy()` | Current effective prices, gate thresholds/script remainders, totals, and per-group counters |

Sidecar format is `romhack-sidecar 1` followed by sorted `collected <pack>.<level>.<kind>.<seq>` lines. It is keyed only by stable IDs; records for absent/disabled packs stay preserved. Loading a corrupt/truncated/empty sidecar fails safe: it is copied to `.corrupt` and ignored, without marking anything collected. `save_gameN` bytes and format are untouched. `save_new` moves the slot sidecar to `.replaced`; `save_write` commits atomically (temp + rename); in-game delete moves it to `.deleted_by_game`. Write failures leave the old sidecar intact and report `romhack.last_error()`.

### Counters, HUD and wallet integration

The host maintains global values added by `tools/content/build_global.py` (defaults = vanilla) and writes them lazily to the loaded level's globals:

- Totals: `RH_Extra_Monkeys_Collected/Total`, `RH_Extra_CoinValue_Collected/Total`, `RH_Level_Extra_CoinValue`.
- 13 groups: `RH_<Group>_Monkeys_Collected/Total` and `RH_<Group>_CoinValue_Collected/Total` for `BraveNewWild`, `DamBusters`, `FixThePlane`, `IslandFever`, `JeepChase`, `MortsAdventures`, `PenguinSafari`, `PrepareToLaunch`, `RitesOfPassage`, `VolcanoRave`, `WaterCaves`, `Waterhole`, `WooingGloria`.

`tools/content/build_romhack_policy.py` patches the built scripts once:

- `PlayerUIController.ai`: current-level coin HUD counts `Level_CoinCount + RH_Level_Extra_CoinValue` in init, change detection, gained/populate paths and condition checks. The vanilla achievement condition (`Level_CoinCount == Level_CoincountMax`) is left untouched.
- `MonkeyPickup.ai` (all levels and the global copy) and DrMelman's `Monkey_Reward.ai`: collected-monkey HUD number adds `RH_Extra_Monkeys_Collected`.
- `PauseController.ai`: Progress rows add the matching group coins/monkeys and totals; its spendable balance includes `RH_Extra_CoinValue_Collected`. `DutyFree_master.ai`: `Total Money` adds `RH_Extra_CoinValue_Collected`; `UI_CoinCount = Total Money - Coins Spent` feeds both affordability and display.
- `map_master.ai`: the 7 area monkey counters add the corresponding group collected/total extras.
- Native `Good With Monkeys` (101), `Four of a Kind`, and the 10/20/40/60 monkey achievements keep their vanilla fixed-target predicates; extra progress is exposed to Lua for future mod achievements.

### Buyable price policy

Base prices are 5, 10, 25 and 50 coins. `DutyFree_master.ai` cost assignments and both pause-shop paths (`pausepage.py`: list cost display and selection copy) read the four shared globals `RH_Price_5/10/25/50`; `PauseController` copies the selected tier into its numeric price scratch (`math scratch 2`) for the confirmation dialog. With the policy off these globals hold the base prices.

When enabled, with `extra_coin_total` = sum of values of enabled pack coin entries and `price_multiplier`:
`ratio = ((1600 + extra_coin_total) / 1600) * price_multiplier; price = clamp(max(base, ceil(base * ratio)), base, price_cap)`.
Default base-coin total is the vanilla 1600. `Give Coins` is explicitly exempt: it stays fixed at 100 coins (99 net after the 1-coin return) in both shops. Display, affordability, debit, `Coins Spent` and `Number_Items_Purchased` all use the same effective price; the 72 Duty Free price branches and all pause-shop price sites are patched, and no price site remains on a hardcoded non-tier value except `Give Coins`.

### Monkey-gate policy

All monkey-count threshold comparisons were audited in level/global scripts. The scaled checks and stable IDs (base PC numbers are pre-patch positions in the current built scripts; the same effective global is shared by each threshold):

| Check ID | Base | Site(s) |
|---|---|---|
| `wh.repair.10` | 10 | Waterhole `Airplane_Repair_Gate_Keeper.ai`: worker chimp gate `>= 10` (base pc 46), repair cutscene trigger `< 10` (pc 67), cached `$How mana Monkeys collected` |
| `ftp.monkey.20` | 20 | FixThePlane `A_Start_Level.ai` (pc 235), `Activator_Crushing_Ball.ai` (pcs 33, 174), `Monkey_Barrier.ai` cached `$MonkeyCount` (pc 75) |
| `ftp.monkey.30` | 30 | FixThePlane `Gate.ai` (pc 4) |
| `ftp.monkey.40` | 40 | FixThePlane `A_Start_Level.ai` (pc 243), `Activator_Crushing_Ball.ai` (pc 1106), `Monkey_Barrier.ai` (pc 12) |
| `ftp.monkey.60` | 60 | FixThePlane `A_Start_Level.ai` (pcs 207, 251), `Gate.ai` (pc 32), `Monkey_Barrier.ai` (pc 61) |
| `ftp.monkey.100` | 100 | FixThePlane `A_Start_Level.ai` (pcs 39, 259) |

Other monkey-count hits are not thresholds (specific monkey-ID checks, HUD/gallery display, save initialization) and stay vanilla.

`RH_Gate_Waterhole_10` and `RH_Gate_FixThePlane_20/30/40/60/100` carry what the level scripts compare against. With `gate_multiplier` and `total_monkeys = 101 + all enabled extra monkeys`:
`effective = clamp(max(base, ceil(base * total_monkeys * gate_multiplier / 101)), base, pre_obtainable)`.
`pre_obtainable = 101 + enabled extra monkeys in all mapped story groups except `FixThePlane` and `Dam_Busters`; unmapped/minigame/golf extras are excluded from the prerequisite cap for safety. This is the per-check prerequisite ceiling: Fix the Plane checks never require monkeys placed behind themselves or in Dam Busters. Scripts compare the vanilla `MonkeyIDs` count (0..100, Pietro tracked outside): the host sets each gate global to `max(0, effective - extra_monkeys_collected - (Pietro if scaling on else 0))`; with scaling off the effective requirement is the unchanged base while collected extras can count toward it (Pietro stays excluded as in vanilla). Native fixed-collection achievements remain at vanilla targets.

When any gate is scaled (`RH_Gate_FixThePlane_60 != 60` for FixThePlane, `RH_Gate_Waterhole_10 != 10` for Waterhole), numeric monkey-goal display strings are replaced at runtime by the game's localized global `DEBUG_SGEd_CollectMonkeys` ("Collect Monkeys") so a shown number never contradicts the effective requirement; the original local/global strings remain in the inactive branch. Waterhole's `Goal String == Goal_Monkeys` checks accept the generic string under the same condition.

### Verification status

Headless Linux checks (2026-12-31): full pack rebuild and scope checks; shipped `patches/new-cheats` global delta applies to retail and matches the final `global.level.bld` byte for byte (including the identity-based pause `Give Coins` guard); pack parsing/rejection and duplicate warnings; spawning/live tracking with a cached global `MonkeyPickup` template in Island Fever and pickup/cleanup at authored positions; Host collection and counters, duplicate collection emits one event, and `PlayerUIController`/pause progress/map patches plus live pause Progress counts update; `romhack_dev.lua` capture, undo/retire, atomic write and reload; price-policy recompute/tiers/rounding/cap, ordinary 100-coin items and `Give Coins` checked in both Duty Free and pause (wallet 99 rejected, wallet 100 debit 100/99 net as appropriate), price lock; gate-policy recompute/caps/Pietro-remaining semantics and script dumps of all patched sites; randomizer route tests; `achievements.define`/progress/unlock persistence across restarts and duplicate collection; sidecar title-load commit with absent-pack records preserved, corrupt `.corrupt` preservation/ignore, new-game `.replaced`, delete `.deleted_by_game`, profile isolation, failing write left old sidecar intact and reported, plus a C unit harness for the same persistence paths. Final live checks covered Island Fever with extra spawn/pickup and pause Progress showing combined extra counts; real Windows/phone/Xbox verification is still separate and has not been done for the romhack system.
