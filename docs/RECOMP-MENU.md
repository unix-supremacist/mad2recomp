# Nuklear debug menu in the native recomp (2026-12-17)

An in-game Nuklear overlay for the native32 Linux recomp, modelled on
`mad2debugmenu` (the mod's D3D9 + Nuklear debug menu):
same fixed-function D3D9 rendering style and category-list / content split.
The feature pages (Live Cheats + recomp cheats, Player Coords editor + HUD,
Save Editor) and the IGT timer / input display overlays are now **Lua mods**
loaded by the embedded Lua 5.4 modloader (see `MODS.md`), while the built-in C
menu keeps the recomp-specific Graphics/Mods/Runtime/Diagnostics/Help pages
and hosts the Lua mod pages dynamically. The **Mods** page toggles mods live
(unload / load from disk) and reloads edited `.lua` files without restarting.

## Files

| File | What it is |
|---|---|
| `source/runtime/third_party/nuklear/nuklear.h` | Vendored Nuklear header (copied from mad2debugmenu's copy) |
| `source/runtime/native_menu.h` | Overlay backend + core pages (Graphics/Runtime/Diagnostics/Help) + input/event handling + Lua menu-page hooks |
| `source/runtime/native_xinput.h` | SDL3 gamepad bridge + generic layered input overrides (`input.add_override` / `update_override` / `remove_override`) |
| `source/runtime/native_lua.h` | Embedded Lua 5.4 modloader, host API (mem/input/cheatvars/gfx/hud/ui/events/calls), HUD 2D draw layer, BMP textures, 8x12 bitmap font |
| `source/runtime/native_lua_font.h` | Built-in 8x12 HUD bitmap font (ASCII 32..126) |
| `source/runtime/third_party/lua/` | Vendored Lua 5.4.8 interpreter sources |
| `mods/*.lua`, `mods/assets/input_display/*.bmp`, `mods/assets/game_effects/coordinates.yaml` | Shipped Lua mods: `igt_timer`, `input_display`, `live_cheats`, `text_sound_shuffle`, `texture_shuffle`, `player_coords_editor`, `player_coords_hud`, `save_editor`, `chaos`, `monkey_name_randomizer` (see `MODS.md`) |
| `mods/lib/level.lua` | Shared Lua library: current-level tracking from generic `file_open` events (loaded with `require("level")`) |
| `mods/lib/effects.lua` | Shared Lua library: reusable effect registry/timer used by the Chaos Mode (`require("effects").new()`) |
| `source/runtime/native_settings.h` | The phone's **Settings** page (`MAD2_SETTINGS_FILE`, writes `my-settings.txt`): game quality Low/Medium/High, live picture height, upscaling, anti-aliasing, shaders, shadows, distances, frame cap, touch controls |
| `source/runtime/native_touch.h` | Touch screen controls: left walking stick, whole free screen as a mouse trackpad for the camera (or the old right camera stick with `MAD2_TOUCH_CAMERA_STICK=1`; forced on in Volcano Rave), buttons; fingers in the menu |
| `source/runtime/native_d3d9.h` | Calls the overlay from the D3D9 dispatcher (`CreateDevice`, `Reset`, `EndScene`); exposes `mad2_d3d_dedupe_reset()` for the state cache |
| `source/runtime/linux_runtime.c` | Includes `native_menu.h`; blocks game input while the menu is open |
| `source/runtime/native_widescreen.h` | Hooks stay installed even with `MAD2_WIDESCREEN=0` so the menu can toggle widescreen live |
| `source/runtime/native_oobwarp.h` | Hooks stay installed even with `MAD2_OOBWARP=0` so the menu can toggle OOB warp live |
| `source/runtime/native_xinput.h` | Gamepad state is neutralised while the menu is open |
| `tools/rebuild-recomp-runtime.sh` | Compiles the runtime + Lua 5.4 objects and relinks `bin/mad2-retail` |
| `MODS.md` | Lua modloader scripting API + included mod docs |
| `lib/libvulkan.so` | Symlink to bundled `libvulkan.so.1` (see "Vulkan loader note" below) |

## Usage

Default toggle key is **grave/tilde (`)**. While the menu is open, keyboard,
mouse, DirectInput and XInput/gamepad input are all blocked from the game; the
window cursor is released if the game had captured it. Drag the menu title bar
to move it, drag the bottom-right corner to resize it, mouse wheel scrolls
long pages, and property widgets can be dragged, stepped with the arrow
buttons, or clicked to type a number.

Environment variables:

| Variable | Effect |
|---|---|
| `MAD2_MENU=0` | Disable the Nuklear menu overlay (Lua mods/HUDs still run) |
| `MAD2_MENU_OPEN=1` | Start with the menu already open (useful for tests/dumps) |
| `MAD2_MENU_SCALE=1.5` | Size of the menu; default: grows with the picture, 1 at 720 lines |
| `MAD2_MENU_KEY=grave` | Toggle key: `grave`, `F1`..`F12`, `tab`, `space`, `home`, `insert`, `pause`, `delete`, an SDL scancode name, or `0xNN`; default grave/tilde |
| `MAD2_MENU_PAGE=Live Cheats` | Start on a given page (core pages or any Lua mod page title) |
| `MAD2_MODS_DIR=<dir>` | Override the Lua mods directory (default `./mods`) |
| `MAD2_MENU_DUMP=/path/out.ppm` | Debug: dump one backbuffer PPM from the Present hook after EndScene (works with the menu open or closed; default present >= 1) |
| `MAD2_MENU_DUMP_AT=N` | Debug: only dump once `present count >= N` |

## Pages

Built-in C pages:

- **Settings** (when `MAD2_SETTINGS_FILE` is set, on the phone): Game quality Low/Medium/High (`MAD2_QUALITY`; saves and starts the level again so
  its shaders link anew, on the title the next level uses it), Lines of the picture (`MAD2_ANDROID_LINES`, live picture resize and device reset),
  FSR upscaling, anti-aliasing, Shaders, Shadows, distances, Water Caves, frame cap and touch controls (shown, size, solidity, classic camera stick; live).
- **Graphics** — live `MAD2_WIDESCREEN` switch (Hor+ FOV + HUD canvas),
  unstretched HUD canvas, vertical FOV scale, aspect override (0 = window),
  shadow-pass alpha-test fix (`MAD2_SHADOW_FIX` equivalent), depth format
  remap (`MAD2_DEPTH_REMAP` equivalent), and reset-to-defaults. Also a fixed
  rate for the game's logic with its steps a second (`MAD2_TICK60=N`, 10 to
  1000, off by default, only to compare) and "No speed boost out of a landing" (off by default; turning it on
  removes the original landing boost via `MAD2_LANDING_SLIDE=0`), `docs/PHYSICS-NOTES.md` section 4.
- The achievements have a window of their own: Tab, or Select on a controller
  (docs/ACHIEVEMENTS.md).
- **Mods** — live enable/disable checkboxes for every Lua mod (unloads/loads
  it from disk), per-mod Reload, Enable all/Disable all/Reload all. All mods are
  off until switched on, here or in the launcher (Mods); both use the list
  `mods/data/enabled_mods.txt` (the older `disabled_mods.txt` is ignored).
- **Runtime** — live PS2 OOB Warp mode (0 off / 1 cheat-gated / 2 always),
  OOB counters, current level, save directory, cheatvars thread status, menu
  toggle key.
- **Diagnostics** — FPS, present count, backbuffer/window size, module bases,
  widescreen/shadow/OOB status and loaded Lua mods.
- **Help** — controls and environment variables.

Lua mod pages (registered dynamically from `mods/*.lua`; see `MODS.md`):

- **IGT Timer** (`mods/igt_timer.lua`) — IGT/RTA/Playtime HUD overlay (top-left
  default), persists to `mods/data/igttimer_*.txt` every 15 s, reset with F9
  (VK `0x78`) or START+BACK, settings page for visibility/position/scale/keys.
- **Input Display** (`mods/input_display.lua` + `mods/assets/input_display/*.bmp`)
  — controller HUD at bottom-left with icon textures, dpad dot, stick
  indicators and L3/R3 badges; settings page for icons/margins/index.
- **Live Cheats** (`mods/live_cheats.lua`) — recomp cheat variables
  (`Cheat_Debug_FixThePlane`, `Cheat_Debug_VolcanoRave`, `Cheat_Debug_Checkpoint`,
  `Cheat_Debug_Upwarp`, `Cheat_Debug_MinigameFix`, `Cheat_Golf_Hole10/11/12`)
  with 0 = Locked / 1 = Off / 2 = On plus mad2debugmenu's 18 in-memory live
  cheats (`AlchemyCommonLib.dll+0x535DC` chain).
- **Player Coords** (`mods/player_coords_editor.lua`) — live X/Y/Z editor
  (`ActorInfoLib.dll+0x1A030` chain, `+0xD0` floats).
- **Player Coords HUD** (`mods/player_coords_hud.lua`) — separate
  mad2playercoords-style HUD overlay + settings page.
- **Save Editor** (`mods/save_editor.lua`) — save_game0..9 editor (18 cheat
  values, Climb Ability, Monkey Collectibles, Amount Spent, level coins, CRC32
  footer; PC/Wii endian detection).
- **Chaos Mode** (`mods/chaos.lua`): switches, times, names on the screen, and for every effect how often it comes, "Now" and "Stop" (see `MODS.md`)

## Implementation notes

- Rendering hooks `IDirect3DDevice9::EndScene` in `native_d3d9.h` and draws
  with fixed-function D3D9 through the existing native bridge (`SetFVF`,
  `SetRenderState`, `SetTextureStageState`, `SetSamplerState`, `SetTransform`,
  `SetViewport`, `SetScissorRect`, `SetTexture`,
  `DrawIndexedPrimitiveUP`, plus `CreateTexture`/`LockRect`/`UnlockRect` for
  the Nuklear font atlas). No D3DX, no shaders, no state blocks.
- All touched device state (FVF, shaders, vertex declaration, render states,
  sampler/texture-stage state, world/view/projection transforms, viewport,
  scissor rect, texture stage 0) is saved and restored around each draw, and
  the runtime's state-set dedupe cache is invalidated afterwards because the
  overlay calls DXVK directly instead of going through the cache.
- On `Reset` the font texture is released before the real reset and recreated
  lazily on the next draw.
- Input is observed with `SDL_AddEventWatch` (the runtime already pumps SDL
  to keep the window healthy, and `PeekMessage` drains the queue), so the
  overlay never steals events from the game's SDL queue. Toggle key state is
  handled the same way; while open, game-facing key/mouse/gamepad state is
  zeroed in `mad2_refresh_key_snapshot`, `mad2_pump_keys`, `mad2_fill_dik`,
  `mad2_fill_dimouse`, `mad2_mouse_sample`, `mad2_xi_get_state` and the queued
  window-message drain is dropped.
- Nuklear `NK_WINDOW_TITLE` + group scrollbars: keep non-wrapped labels shorter
  than the content panel; a too-wide non-wrapped label makes Nuklear's
  horizontal `max_x` overflow and visibly corrupts the two-column layout.
- Lua mods are loaded once after engine modules are bound (`mad2_lua_init` in
  `linux_runtime.c`); `on_frame` runs every EndScene, `on_hud` draws through a
  separate D3D9 2D layer (same state save/restore and dedupe reset), and Lua
  page callbacks run inside the Nuklear content group. The shipped mods and
  the scripting API are documented in `MODS.md`.

## Memory and a damaged picture

The menu draws from its own fixed memory (`native_menu.h`: `mmap`, no guest heap) and checks its own data; damage is written to the log
instead of being drawn. That did not cure the missing letters: they came back on 2026-12-24 with nothing in the log. Whole triangles are
missing then, which points to the graphics driver (RX 6000 cards with Mesa 26.3.x), not to the menu's data. Not proven yet.

## Build / test

    ./tools/rebuild-recomp-runtime.sh
    # quick visual check (writes a backbuffer PPM while the menu is open):
    MAD2_MENU_OPEN=1 MAD2_MENU_DUMP=/tmp/menu.ppm MAD2_MENU_DUMP_AT=60 \
        sh ./run-retail.sh

The script runs `launcher/mad2launcher --build` (BUILDING.md), which compiles only what changed. To check on another page use
`MAD2_MENU_PAGE="Live Cheats"` (etc.) with `MAD2_MENU_OPEN=1`.

No new link-time dependencies were added: SDL3 calls are resolved through
`dlsym` on the runtime's loaded SDL handle, and only SDL3 headers are used for
types/constants (same pattern as `native_audio_sink.h`).
