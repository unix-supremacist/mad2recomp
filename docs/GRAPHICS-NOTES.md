# Graphics options (recomp only)

The game's own renderer, its frame structure, the Direct3D 9 hooks and both
backends are described in [RENDERER-NOTES.md](RENDERER-NOTES.md).

Launcher rows *Anti-aliasing*, *Render scale*, *Shaders*. Code: `source/runtime/native_gfx.h`; shaders: `tools/gfx/post.hlsl`,
compiled into `source/runtime/native_gfx_shaders.h` by `tools/gfx/build.sh` (needs only the bundled vkd3d).

| Launcher / Settings | Variable | What it does |
|---|---|---|
| Quality (also phone Settings) | `MAD2_QUALITY` = 0 / 1 / 2 (or `VideoQuality` in `alchemy.xml`) | the game's Low/Medium/High; High also allows the look shaders; a change in the menu saves and reloads the level for new shaders |
| Anti-aliasing | `MAD2_AA=fxaa / taa / msaa2 / msaa4 / msaa8` | MSAA also smooths leaves and grass (alpha to coverage) |
| Render scale | `MAD2_RENDER_SCALE=0.5 .. ` | below 1: FSR 1 (EASU + RCAS); above 1: supersampling |
| Shaders (only with Quality High) | `MAD2_LOOK=1` | bloom, outlines, vibrance, contrast, vignette |
| Shadows | `MAD2_SHADOW_RES=2048 / 4096` | finer shadows of characters (scenery shadows are baked into the levels) |
| Shadow distance | `MAD2_SHADOW_DIST=1..4` | how far from the player shadows are drawn |
| Draw distance | `MAD2_DRAW_DIST=1..4` | how far away the scenery itself is still drawn |
| Detail distance | `MAD2_LOD_DIST=1..4` | how far away animals keep their fine model (the game: 6 m butterflies, 16 m lemurs, 32 m the friends, 40 m elephants) |
| - | `MAD2_SHARPEN=0..1` | sharpening; default 0.8 when upscaling, 0.35 with TAA, else 0 |
| - | `MAD2_LOOK_ARGS=bloom,outline,vibrance,vignette,contrast,gamma,saturation` | default `0.35,1.5,0.24,0.4,0.38,1.14,1.05` |
| - | `MAD2_GFX_TRACE=<frame>` / `MAD2_GFX_OFF=1` | list one frame's passes / everything off |

Day or night (`ps_day`, `GFX_DAY`; 2026-12-25): the look is weaker in caves and at night. How bright a scene is comes from the whole picture, quickly in a new place and then changed over 20 seconds; taken from each frame alone it made the
screen brighten and darken as the camera moved (Prepare to Launch, bottom edge, Melman: steps up to 0.51, now 0.00).

## How it hooks in
The game draws everything straight into the back buffer: shadow map, sky, clear depth, world, clear depth, HUD. There is no
post pass of its own. The sky and world are redirected into our own target; the depth clear before the HUD is held back,
the effects run there and write the back buffer, and the HUD follows at native resolution. So text and menus stay sharp.
World and HUD are told apart by the projection matrix (perspective or not).

## The look
Own code, made to resemble the ReShade preset (BloomingHDR, Cartoon, Vibrance, Vignette). No ReShade source was used: its
effects have mixed licences. EASU and RCAS follow AMD's FSR 1 (MIT, `tools/gfx/LICENSE-FSR1.txt`). Dark scenes (caves,
volcano) get less contrast and vignette, otherwise they turn black.

**Outlines** only darken the side of an edge that is dark already, by at most 55% (2026-12-22). Before, they went over everything between a bright and a dark
place, which turned the irises of the characters black.

## Shadows
All moving shadows go into one 1024x1024 R32F texture (cleared, then drawn with a 1022x1022 viewport at 1,1). The pixel shaders with the sampler `DepthTex` filter 4x4
texels by hand, so 1024, 1/1024 and 2/1024 are constants in their bytecode. `MAD2_SHADOW_RES` enlarges the texture and its depth buffer when they are created,
scales the viewport during the pass and rewrites those constants in `CreatePixelShader` (`native_d3d9.h`, `mad2_shadow_*`). Shadows get sharper by the same factor.
Reading shaders: `MAD2_DUMP_SHADERS=dir`, then `tools/gfx/shaderdis.py dir/*.bin`.

## Distances (2026-12-25)
- **Draw distance**: every level has its own far plane (`ViewportInfo.farClip`: golf 500 feet, Island Fever 850, Waterhole 900). `mad2_ws_far` (native_widescreen.h) multiplies it in the traversal context, so clipping and the drawing tree
  follow. Small things that the levels fade out themselves stay as they are.
- **Shadow distance**: the shadow picture covers a box of 30 x 30 m around the player (`mad2_shadow_box`). The factor makes the box larger; the picture keeps its size, so shadows get coarser by the same factor: raise the shadow resolution with it.

## Mouse pointer (2026-12-25)
Drawn on top of the finished picture right before Present (native_cursor_draw.h), system pointer hidden; hidden in the very frame the game hides its own, or it would be in the photos. `MAD2_CURSOR=system` = the way before, `0` = desktop arrow.

## Mirror Mode and culling (2026-12-25)
Which way a triangle faces depends on where a shader keeps its camera matrix. That was remembered by the shader's address, and addresses are used again after a level change: whole grounds were culled the wrong way round. Now it is read
from the shader's own constant table. `MAD2_MIRROR_KEEP=2` brings the old fault back for comparison.

## Cost
2560x1080, High, Waterhole, headless: 27 fps without, 26 with MSAA 4x, 27 with TAA + shaders. The processor is the limit
there, so FSR brings no speed on a normal graphics card; it is for weak ones.

## Limits
- TAA: `source/runtime/native_motion.h` finds out where every point was in the last picture. The camera comes from the first thing that names its place in the world (`vsp_world`); the first matrix of a picture is no good,
  it is the sky's, which goes along with the player. Every draw is compared with the same one in the last picture, and what moved is drawn once more into a picture of motion vectors (characters with both sets of bones, from a
  small float texture; of fur only the outermost shell). Not covered: grass and water, which their shaders move, and particles.
  Tests: `MAD2_MOTION=0` without it, `MAD2_MOTION_VIEW=1` shows the vectors, `=2` the difference to the last picture (black = right), `MAD2_MOTION_LOG=1` counts.
- FSR (AMD), XeSS (Intel) and DLSS (NVIDIA): only in the 64-bit Windows program with the renderer Direct3D 11, see the last section.

## The Direct3D 11 backend (`source/d3d9on11/`)

A library with the interface of Direct3D 9 that draws with Direct3D 11. The game, our effects and the menu do not know about it: it is loaded where DXVK is loaded (`MAD2_DXVK_LIB`). It contains nothing
of the game and is shipped finished; `tools/ship/build_parts.sh` makes it.

- `sm3_hlsl.h` turns a program of the game (shader model 2/3) into HLSL text, `compiler.h` has it compiled (Windows: Microsoft's compiler, else and if that refuses vkd3d-shader) and keeps the result in the
  folder `MAD2_D3D11_CACHE`; `d3d9on11.cpp` has textures, buffers and formats, `device.h` the states, drawing, clearing, copying and the window.
- Variants of a program exist for: alpha test, depth textures that compare (shadows), formats with fewer channels, integer vertex data, clip planes.
- Direct3D 9's half pixel is added in every vertex program. Constants a program defines itself lie over those of the device when it reads them by an index (the bones' matrices need that).
- What is below: `MAD2_D3D11_LIB` = a `d3d11` library with its `dxgi` beside it (DXVK's), nothing = Windows' own. `MAD2_D3D11_DEBUG=1` asks for Microsoft's checks, `MAD2_D3D11_DUMP=folder` writes the
  HLSL texts, `MAD2_D3D11_VKD3D=1` leaves Microsoft's compiler out.
- Something it cannot do says so once in the log: `mad2-d3d11: not done: ...`.
- Device loss follows D3D9's contract: Present returns `D3DERR_DEVICELOST`, `TestCooperativeLevel` answers `D3DERR_DEVICELOST` or `D3DERR_DEVICENOTRESET`, and `Reset` rebuilds the Direct3D 11 device, swap chain, buffers, state caches, programs and views; managed textures are restored from CPU copies while volatile default-pool resources come back empty for the engine to restore. On UWP the CoreWindow swap chain is recreated on the UI thread via `mad2_uwp_d3d_pump`; on 64-bit Windows the upscaler objects are dropped and rebuilt. `MAD2_D3D11_TEST_LOST=N` simulates a loss at the Nth Present for headless tests.
- It keeps D3D9's state and sets D3D11's lazily before a draw. 2026-12-28: variant keys, sampler cache, SRV/stream dirty masks and the lock were reworked after measuring it slower than
  Direct3D 9; why it was slower and what is left is in [RENDERER-NOTES.md](RENDERER-NOTES.md) and the fourth round of PERFORMANCE-NOTES.md.

## FSR, XeSS and DLSS (64-bit Windows program, renderer Direct3D 11)
AMD's and Intel's libraries want Direct3D 12, so `source/d3d9on11/upscale.h` keeps a second device on the same card, four shared textures and a shared fence. The runtime
(`source/runtime/native_upscale.h`) hands over the picture, its depth, the motion of what moved by itself and the matrix from this picture to the last; the upscaler takes the place of TAA and FSR 1.
If anything is missing or fails, the game uses TAA (and FSR 1) and the log says why.
- The libraries are not part of this project. The launcher downloads them from AMD's, Intel's and NVIDIA's own repositories when the player asks for it (fixed version, checked by SHA-256) into `upscalers/`; the maker's licence text is saved beside the file.
- Which FSR draws is up to AMD's library and the card; the log names it (`upscaler: FSR 3.1.5, 640x360 -> 1280x720` on a Radeon RX 6600 in Proton). XeSS is not tied to Intel cards (tried on the same Radeon).
- **DLSS** takes the same four pictures directly on Direct3D 11. `source/d3d9on11/dlss_ngx.h` has our own small declarations, written from NVIDIA's public headers, and loads the NGX core of the NVIDIA driver; NVIDIA's headers, static library and DLL are not in this tree. `nvngx_dlss.dll` is only taken from `upscalers/`.
- DLSS is **not tried on an NVIDIA card yet** (our test PC has a Radeon RX 6600). In Proton, with OptiScaler (test only, not shipped) taking the NGX calls and drawing in its place, our init, capability query, feature creation and per-picture evaluation were accepted and the picture came out; that only shows the calls are accepted, not DLSS itself. Fixed version: 310.9.1, SHA-256 3975567b8943c53acce397f2b72380092f84f162d00b0d2c7d08a1025c563983 (58,956,912 bytes), from github.com/NVIDIA/DLSS. NVIDIA's licence: use only inside an application, terms passed on, never under an open source licence, and NVIDIA must be told before a commercial release.
- `MAD2_UPSCALER=fsr|xess|dlss`, `MAD2_UPSCALER_DIR`. Tests: `MAD2_UPSCALER=copy` with `MAD2_UPSCALER_CHECK=1` (through Direct3D 12 and back, counts wrong pixels), `MAD2_UPSCALER_VIEW=1` (motion vectors),
  `MAD2_UPSCALER_FLIP=1|2|3` and `MAD2_UPSCALER_BACKWARDS=1` (wrong on purpose: has to look worse).
- Tried in Proton only, not on a real Windows PC.
