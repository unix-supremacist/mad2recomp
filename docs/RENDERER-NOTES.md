# The game's renderer (2026-12-28)

How Madagascar 2's drawing works, how our runtime hooks into it, and how the two
renderers (Direct3D 9 and our Direct3D 11 backend) differ. The options on top of it
are in `GRAPHICS-NOTES.md`; the performance measurements are in `PERFORMANCE-NOTES.md`.

## What the game does

The game is the 2008 PC engine of Toys for Bob (modules `igGfx`, `igDisplay`,
`igViewer`, `igSg`, `igAnim`, `Alchemy*`, ...). Everything is drawn with Direct3D 9:
the engine creates one `IDirect3DDevice9`, shader programs are shader model 2/3
bytecode, and UI/canvas/movie quads and some overlays use the fixed-function
pipeline. The runtime presents the same engine without the original EXE: the
translated DLLs call Direct3D 9 COM methods through the bridge in
`source/runtime/native_d3d9.h`.

The engine draws straight into the back buffer, with no post-processing pass of its
own. A frame is built from these parts:

1. **Shadow pass.** All moving shadows go into one 1024x1024 `R32F` texture
   (depth/stencil `D24S8`, viewport 1022x1022 at 1,1). Casters are drawn as
   orthographic geometry into it; the pixel shaders that read it sample the
   `DepthTex` sampler and filter 4x4 texels by hand, with `1024`, `1/1024` and
   `2/1024` baked into their bytecode.
2. **Back buffer.** `SetRenderTarget` returns to the `A8R8G8B8` back buffer and its
   depth surface: clear depth, draw the sky, clear depth again, draw the world
   (perspective), clear depth before the HUD, draw the HUD and menus (orthographic),
   `EndScene`, `Present`.
3. **Movies** are Bink files decoded by our own `native_bink.h` and drawn as
   fixed-function quads; the credits draw through the screen effect copy, now
   done on the card (`native_screencopy.h`) instead of read back every frame.

`MAD2_GFX_TRACE=<present number>` prints one frame's device call sequence. One
early Waterhole frame (present 600, 1280x720) was:

```
BeginScene
Clear                    (back buffer target+depth, black)
SetRenderTarget          1024x1024 R32F   (shadow map)
SetDepthStencil          1024x1024 D24S8
Viewport 1,1 1022x1022
Clear flags=3            (shadow map)
  13 draws               (shadow casters, orthographic)
SetRenderTarget          1280x720 A8R8G8B8 (back buffer)
SetDepthStencil          1280x720 D24X8
Clear depth
  3 draws                (sky)
Clear depth
  124 draws              (world, perspective)
Clear depth
  2 draws                (HUD, orthographic)
EndScene
Present
```

That was 142 draws in an early/small frame; in gameplay the same level had about
612 device draw calls a picture (shadow pass included). Of those 142 draws, cull
mode counted 82 with culling off, 53 clockwise and 7 counter-clockwise; 52 were
alpha-tested and 20 alpha-blended. The level's `ViewportInfo.farClip` differs per
level (golf 500 feet, Island Fever 850, Waterhole 900), which is why the
experienced draw distance can be changed at the traversal context
(`native_widescreen.h`, `mad2_ws_far`).

### How much state the engine sets

The engine is immediate-mode and re-sets nearly everything per draw. Measured on
the main thread during a held gameplay picture at 1920x1080 (Waterhole, after the
runtime's state dedupe):

| Call | Calls a frame | Notes |
|---|---:|---|
| `DrawIndexedPrimitive` / `DrawPrimitive` | 612 | one draw = one D3D11 draw |
| `SetTexture` | 1 428 | 1 366 actually change a slot |
| `SetStreamSource` | 1 224 | all change; the engine binds two streams per draw |
| `SetIndices` | 603 | 492 change |
| `SetVertexShaderConstantF` | ~786 | matrices, bones, material values |
| `SetPixelShaderConstantF` | ~879 | light/fog/blend values |
| `SetVertexShader` / `SetPixelShader` | 220 | all change |
| `SetRenderState` | 324 | all change after dedupe |
| `SetSamplerState` | 146 | 56 change after dedupe |
| `SetRenderTarget` / `Clear` | ~24 / ~9 | target changes include shadow/effects targets |
| `SetVertexDeclaration` / `SetFVF` / `SetViewport` / `SetScissorRect` | tens | |

Before the runtime hooks' dedupe the engine makes about twice as many state calls;
for example `SetSamplerState` reached 2 535 calls a frame in the same test.
This explains why the cost of translating a D3D9 call and keeping state translation
cheap matters so much: a few thousand calls per picture cross the host bridge.

## Where our renderer code lives

| File | What it does |
|---|---|
| `source/runtime/native_d3d9.h` | The Direct3D 9 COM ABI bridge: generated method tables and arity-specialised host calls (`d3d9_abi_generated.h`, `native_d3d9_calls_generated.h`), object registry and vtable hash, window/device creation, state dedupe fast lane, shadow/depth-format fix, D3DX helper emulation, back-buffer dumps and the FPS line |
| `source/runtime/native_mirror.h` | Mirror Mode: finds perspective view-projection matrices in vertex-shader constants and fixed-function transforms, mirrors clip-space X, swaps culling for 3D draws only, inverts X input |
| `source/runtime/native_gfx.h` | Anti-aliasing (FXAA/TAA/MSAA), render scale (FSR 1 EASU/RCAS or supersampling) and "look" post effects; redirects sky/world into its own target and inserts passes before the HUD |
| `source/runtime/native_motion.h` | Per-draw motion vectors for TAA/upscalers: compares draw notes between pictures, rebuilds a bone texture for skinned shells, draws moved geometry again into a `G16R16F` target |
| `source/runtime/native_cave.h` | "Water Caves" like the Wii by rewriting a handful of shader constants and one blend instruction in the PC's own pixel shaders |
| `source/runtime/native_sm3.h` | Shader legality checks and repairs for Microsoft's `ps_3_0` rules (512 slots, one constant register per instruction); dumps shaders with `MAD2_DUMP_SHADERS` |
| `source/runtime/native_screencopy.h`, `source/patches/igGfx.screencopy.edit` | Screen effect copy (`copyD3DSurfaces`): whole-picture same-size render-target copy on the card with `StretchRect`, falling back to the original `GetRenderTargetData` + `UpdateSurface` for partial or other copies; adapted from setLore's mad2patch (MIT) |
| `source/runtime/native_bones.h`, `source/patches/igGfx.bones.edit` | Skips `updateMatrixPalette`'s bone inversion while `softwareBlending` (+0x68) is off, keeping the original count at +0x70; adapted from setLore's mad2patch (MIT) |
| `source/runtime/native_names.h`, `source/patches/igCore.names.edit` | Caches the string pool's canonical strings by text address while drawing on the main thread (igCore 0x6d970, the target of `setString` and its inlined copies), comparing the text again and holding a reference; adapted from setLore's mad2patch (MIT) |
| `source/runtime/native_bink.h`, `native_photos.h`, `native_menu.h`, `native_lua.h`, `native_cursor_draw.h` | Movie playback, photo-mode readback rules, the Nuklear overlay and Lua mod drawing, cursor on top of Present |
| `source/runtime/native_upscale.h`, `source/d3d9on11/upscale.h`, `dlss_ngx.h` | FSR/XeSS/DLSS hand-off through a D3D11-to-D3D12 shared-texture bridge (64-bit Windows, D3D11 backend only) |
| `source/d3d9on11/d3d9on11.cpp` | The Direct3D 11 backend's device, formats, textures/surfaces, vertex/index buffers, shader objects, swap chain and COM glue |
| `source/d3d9on11/device.h` | D3D9 state block model and its translation to D3D11 in `Device::prepare`; drawing, clears, copies, readback, state blocks, Reset |
| `source/d3d9on11/sm3_hlsl.h` | D3D9 shader model 2/3 bytecode -> HLSL source (registers, relative constants, texture/sampler, clip planes, alpha test, fog slot) |
| `source/d3d9on11/compiler.h` | HLSL -> DXBC through Microsoft's `d3dcompiler_47.dll` (Windows) or vkd3d-shader, with an on-disk hash cache |
| `source/d3d9on11/upscale.h` | D3D11/D3D12 bridge and FSR/XeSS/DLSS calls; the game talks to it through the private `mad2_upscale` export |

### The Direct3D 9 bridge and runtime hooks

The translated game is 32-bit x86 code that calls COM virtual methods. The runtime
does not let those calls enter a real `d3d9.dll` blindly: it intercepts them in
`native_d3d9.h`.

- Every D3D9 object created by the real driver is registered in a hash table with
  its interface kind (device, texture, surface, vertex buffer, ...). A call target
  is validated against the registered vtables (`mad2_native_is_target`); then the
  slot is found with a direct-mapped cache, and an exact-arity native call is
  issued (`mad2_native_invoke_plain`).
- **Fast lane** (`mad2_dq_*`): the device calls that make up nearly every frame have
  their own small handlers and are remembered at the call site by the translator.
  Only the calls our own features look at are traced. With no diagnostics or
  effects active, repeated `SetRenderState`, `SetTextureStageState`,
  `SetSamplerState` and `SetTexture` values are answered as `D3D_OK` without
  reaching the driver (about 53 % of state calls at the time it was added).
  Switches: `MAD2_NO_D3D_FASTLANE`, `MAD2_NO_D3D_DEDUP`.
- **Shadow fix** (`mad2_shadowfix`): on DXVK/RADV the engine's alpha-tested shadow
  pass made the R32F shadow map blank, so alpha test is forced off while target 0
  is the shadow map; `D3DFMT_D32` and `D24X4S4` are remapped to formats DXVK maps
  (`D24X8`, `D24S8`). `MAD2_SHADOW_FIX=0`, `MAD2_DEPTH_REMAP=0` for A/B.
- **D3DX helpers** the engine imports (`D3DXCreateTexture`,
  `D3DXLoadSurfaceFromMemory`) are reimplemented on the registered device's own
  creation/lock methods because they are not device vtable methods.
- **Capabilities** are reported from a constant table copied from what DXVK's D3D9
  answered (`CAPS`), so the game sees the same GPU with either backend. Display
  modes are clamped/synthesised for headless and odd X setups.
- **Shaders**: every `CreateVertexShader`/`CreatePixelShader` goes through
  `native_sm3.h` (checks/dump/repair) and the shadow-map constants are rewritten
  when `MAD2_SHADOW_RES` changes them.

### Our post-processing and effects hook (`native_gfx.h`)

The engine has no post pass, so the runtime inserts one where the game itself
splits the frame:

- While a frame is being rendered, `SetRenderTarget` to the back buffer is
  redirected to our own target (MSAA and/or render-scale sized) and a readable
  `INTZ` depth texture takes the place of the back buffer's depth.
- The first orthographic (non-world) draw after the world, or `EndScene`/`Present`,
  is the boundary. The last depth clear before the HUD is held back so TAA still
  has the world depth; `gfx_finish` runs the passes and then lets the HUD draw into
  the real back buffer at full resolution.
- World vs HUD is distinguished by the perspective flag of the view-projection
  matrix (`native_mirror.h`: `mad2_mirror_effective_persp`), not by object names.
  If the game reads the back buffer in the middle of the world (`RedBox`/history
  screens), `gfx_resolve(0)` copies the current scene first.
- Effects are captured/applied around our passes with a D3D9 `D3DSBT_ALL` state
  block, so the game's own state is restored afterwards.
- Pass graph in `gfx_resolve`: optional MSAA resolve -> TAA (motion vectors, depth,
  reprojection matrix) or FSR/XeSS/DLSS through the upscaler library -> bloom
  downsample/blur (`q[0..2]`, 1/4 resolution) -> 1x1 day/night adaptation ->
  look pass (bloom, outline, vibrance, contrast, gamma, vignette) -> EASU/RCAS or
  downsample -> back buffer. With effects off it is a plain copy.
- At presents 10, 40 and 200 it paints a test colour, runs the last pass, reads
  256 pixels back and falls back to plain copies if nothing arrives on a driver
  that cannot run our pass (`gfx_show`/`gfx_arrived`).

The shadow-map pass is detected as render target 0 being an R32F surface of the
shadow map size. `MAD2_SHADOW_RES=2048/4096` enlarges texture, depth, viewport and
the constants inside every shadow-reading pixel shader together. `MAD2_SHADOW_DIST`
scales the shadow box; `MAD2_DRAW_DIST` scales the level far plane; `MAD2_LOD_DIST`
scales the animal detail distance (`source/patches/igSg.lod.edit`).

### Mirror Mode, motion vectors and Water Caves

These are all hosted in the same device-call hook and only see calls when they are
switched on (`native_quiet.h` decides which calls the hooks need):

- **Mirror Mode** (`native_mirror.h`): identifies the camera view-projection matrix
  in vertex-shader float constants (its register comes from the shader's own
  constant table: `gMatMVP`, `t_matMVP`/`vsp_mvp`, usually `c0..c3` or `c6..c9`;
  fixed-function projection has the same test on `D3DTS_PROJECTION`), negates
  clip-space X, learns which draws are perspective, and swaps `D3DRS_CULLMODE` for
  perspective draws only (not shadow/2D). The HUD's 3D models upload orthographic
  matrices and are left alone.
- **Motion vectors** (`native_motion.h`): during the world pass every draw is
  noted (buffers, range, vertex declaration, matrix, bones; bones are always
  `c20..` up to 225 registers and stay 3 registers per bone). Before TAA, draws
  whose notes moved relative to the previous picture are re-drawn into a
  `G16R16F` target with old and new bone sets stored in a small float texture.
  Fur shells are reduced to the outermost shell. Grass/water moved in shaders,
  particles and other non-depth-writing things have no vectors.
- **Water Caves** (`native_cave.h`): for `Watercaves.bld`, replaces the shader
  constants `g_fogColor`, `g_fogParams`, `psp_blendMode`, `psp_light*` for the
  cave's draws and patches the `blendMode.z * x + 1` instruction to use
  `blendMode.w` (sent as 1 elsewhere) so the Wii light-texture formula fits the
  PC shaders. The Wii light textures are identified by their average colour; floor
  vs wall/ceiling by texture size.

### The Nuklear menu and mods

`native_menu.h` draws on `EndScene`, using the same fixed-function D3D9 road as
the game (no D3DX, no shaders, no state blocks of its own): it saves/restores the
state it touches and calls `mad2_d3d_dedupe_reset()`, because it invokes device
methods directly instead of going through the fast lane. Lua mods get separate
2D `hud` primitives and can use `gfx` textures.

## The Direct3D 9 path

On Linux/Android the renderer library loaded as `MAD2_DXVK_LIB` is DXVK Native's
`libdxvk_d3d9.so` (or `libdxvk_d3d9.so.0` on Linux); on Windows it is either
`C:\Windows\System32\d3d9.dll` or DXVK's 32/64-bit `d3d9.dll` placed beside the
program (launcher row **Renderer**). For graphics cards whose driver has only
Vulkan 1.1 there is also DXVK-Sarek v1.15.0 (`libdxvk_d3d9_sarek.so`), below.
The runtime's hooks preprocess/observe calls, then forward them through the
real Direct3D 9 vtable. DXVK translates D3D9 states and shader bytecode to
Vulkan; on Windows' own Direct3D 9 the driver does that.

## The Direct3D 11 backend

`source/d3d9on11/` builds a library (`libd3d9on11.so`, or `d3d9.dll` on Windows)
with the Direct3D 9 ABI. It is loaded exactly where DXVK is loaded
(`MAD2_DXVK_LIB`), so the game, runtime hooks, menu and mods are unchanged.
Under it sits Windows' own `d3d11.dll`/`dxgi.dll` or DXVK's
`libdxvk_d3d11.so.0`/`libdxvk_dxgi.so.0` (`MAD2_D3D11_LIB`; its DXGI is taken from
the same folder).

### State model and drawing

The backend keeps a D3D9 `State` in the device: 256 render states, 20x16 sampler
states, 8x33 texture-stage states, 256 vertex float constants + 16 int/bool, 224
pixel float constants + 16 int/bool, 20 textures, shaders, declaration, up to 15
stream sources, index buffer, viewport/scissor, 512 transforms, 6 clip planes,
material. Every setter only records the value and marks dirty bits. The D3D11
state is materialised lazily in `Device::prepare` before each draw:

- blend/depth-stencil/rasterizer/sampler states and their input structs are interned
  in `Cache<Desc, IUnknown>` objects; `SetRenderState`/`SetSamplerState` only mark
  the relevant dirty group;
- textures are bound as SRVs; sampler states are built from `S.ss` plus the
  texture's comparison depth flag and LOD range; shader resource bindings are
  tracked per slot (`bound_srv[20]`, `bound_ss[20]`);
- `programs()` chooses a variant of the vertex/pixel program for `Sm3Key`
  (`shadow` compare-sampler bits, `fill` channel masks, alpha-test func, clip
  planes in use, integer vertex inputs) and caches the D3D11 shader objects and
  input layouts by program and vertex declaration;
- shaders are compiled from `sm3_hlsl.h` output on first use. Windows prefers
  Microsoft's `d3dcompiler_47.dll` and falls back to vkd3d-shader; elsewhere
  vkd3d-shader is used. Results are hashed into `MAD2_D3D11_CACHE`;
- four dynamic constant buffers (`cb[0]` VS float up to 4 KB, `cb[1]` VS const
  struct half-pixel/ints/bools/view/clip, `cb[2]` PS float up to 3.5 KB, `cb[3]`
  PS const struct alpha ref/texture factor/ints/bools) are updated with
  `Map(D3D11_MAP_WRITE_DISCARD)` + memcpy + `Unmap` only when their dirty bit or
  needed size grew since the last upload;
- fixed-function draws get a generated vertex program (`fixed_vertex`, from the
  FVF/declaration and fixed-function transforms) and a generated pixel program
  (`fixed_pixel`, from texture-stage states), cached by their generated text; a
  full-screen blit program does Present/StretchRect/clear emulation;
- triangle fans are converted to index lists (`fan_indices`); `Draw*UP` copies
  vertices/indices into ring buffers; surfaces/textures implement lock/unlock with
  CPU memory and `UpdateSubresource` upload (with format conversion for L8/A8L8/
  L16/A2R10G10B10), readback via staging textures/resolve, `StretchRect` via
  `CopySubresourceRegion`/`ResolveSubresource` or a textured quad blit, and
  `Reset` via `ResizeBuffers` + new targets.

Present renders the game's back-buffer texture into the swap chain's buffer with
the full-screen blit program, then calls `swap->Present`. `forget()` resets the
cached D3D11 state and re-binds the constant buffers, because our own blit/upscale
passes bypass the normal state translation.

Not implemented (logged once as `mad2-d3d11: not done: ...`): instancing
(`SetStreamSourceFreq`), fog, sRGB read/write states, resolving depth textures,
recording state blocks, Copy between formats, some GetVolumeLevel/ProcessVertices
fallbacks. The game does not hit these on normal play; if it does, the log says so
instead of failing silently.

Log and debug switches: `MAD2_D3D11_LIB`, `MAD2_D3D11_CACHE`,
`MAD2_D3D11_DUMP=<dir>` (HLSL source), `MAD2_D3D11_DEBUG=1` (D3D11 debug layer),
`MAD2_D3D11_VKD3D=1` (skip Microsoft's compiler), and
`MAD2_D3D11=1` via `run-retail.sh`. Build:
`sh source/d3d9on11/build.sh linux32|linux64|win32|win64 OUT [dxvk-native folder]`.

## Why the Direct3D 11 backend was slower than Direct3D 9

Measured on Linux (DXVK 3.1.1, RADV, Radeon RX 6600), 1920x1080, `MAD2_BENCH`
held picture (drawing only) and one-step playing, median of rounds; see
`PERFORMANCE-NOTES.md` for the full tables. The game thread is CPU-bound in both
renderers at these settings.

Baseline (rc16/rc18 backend) profile of a held Waterhole picture on the main thread:

| | D3D9 (DXVK) | D3D11 (our backend + DXVK 11) |
|---|---:|---:|
| cycles a picture | ~8.0 M | ~10.3-12.0 M |
| instructions | 10.60 M | 11.97 M |
| `mad2-retail` + hooks | 76.7 % | 64.3 % |
| DXVK (D3D9 vs D3D11) | 20.4 % | 19.1 % |
| our backend library | - | 10.2 % |
| libc/libm | ~1.5 % | ~5.1 % |

So the extra ~2.2 M cycles a picture were not mostly DXVK's D3D11 frontend (it
was slightly smaller in absolute cycles than its D3D9 frontend). They were our
backend plus the extra work/cache misses it caused:

1. **Global lock on every hot call.** `SetTexture` (1 428/frame),
   `SetStreamSource` (1 224/frame) and `SetIndices` (603/frame) each took a
   `std::recursive_mutex`; glibc `pthread_mutex_lock`/`unlock` alone were ~2.3 %
   of cycles. Many other state setters were already lockless. Fix: a small
   recursive atomic owner lock (`RecursiveLock` in `d3d9on11.cpp`) and removal of
   the lock from those three pure-state setters (the device is single-threaded by
   D3D9's contract; draw/present still lock).
2. **Shader variant scan on every key change.** `programs()` ran 259 times a
   frame and scanned all 20 texture slots (5 180 slot checks a frame, each a virtual
   `GetType()` on a bound texture plus `shared_ptr` and format dereferences) to rebuild `shadow`/`fill` bits,
   even when only one texture changed. Fix: cache per-slot key masks
   (`tshadow_ps/tfill_ps/tshadow_vs/tfill_vs`), update them on `SetTexture`,
   cache `any_tex[20]`, and only set `D_KEY` when the variant inputs actually
   changed (or fixed-function texture presence changed).
3. **Sampler states rebuilt far too often.** A single slot mask + `D_TEX` marked
   every target change as touching all 20 slots, so `D3D11_SAMPLER_DESC` was built
   and cache-searched 1 198 times a frame while the game called `SetSamplerState`
   only 146 times. Fix: separate `srv_dirty` and `samp_dirty` bitmasks, cache the
   last built sampler inputs per slot (`S.ss[16]`, comparison flag, min LOD, world
   bias add), and rebuild only when one differs; after the change ~42 sampler
   binds/frame.
4. **SRV churn on target changes.** `set_targets()` invalidated all 20 bound SRVs
   with a sentinel and two wide `PSSetShaderResources(0,16)`/`VSSetShaderResources
   (0,4)` calls, then `prepare` re-bound every slot. Fix: clear only contiguous
   runs of actually bound SRVs, reset `bound_srv` to null, and bind only changed
   SRVs in contiguous runs (never letting a range span unbound slots).
5. **Per-draw redundant D3D11 calls.** `IASetPrimitiveTopology` was called every
   draw with the same triangle-list topology; `IASetVertexBuffers(0,15,...)` bound
   all 15 streams although the game uses two. Fix: cache topology and track a
   per-stream dirty mask; bind only through the highest bound stream.
6. **Still there after the fix:** Present still does an extra full-screen blit
   into the swap-chain image and `forget()` resets cached D3D11 state once a frame.
   Constant buffers are still `Map(WRITE_DISCARD)`ed 566 times a frame (~510 KB
   copied/frame) because the game changes VS/PS constants almost every draw.
   Most remaining backend cost is now per-call wrapper overhead and cache misses on
   the 3 100+ resource binds/frame (each `SetTexture`/`SetStreamSource`/`SetIndices`
   touches our wrapper object for refcounting/type and DXVK touches its own D3D11
   object; L1I misses ~63-93 k vs 47-78 k and L1D ~198-247 k vs 138-199 k for
   D3D9). A fix there would need a different object/refcount or command-batching
   design; the current numbers are documented so it can be revisited.

After the changes, Waterhole's held-picture cycles went from +25-35 % over D3D9 to
about +15-17 % (354 fps vs 408 fps on 1080p), instructions from +9.6-12.9 % to
+2.6-3.4 %, and its playing (one step/picture) case is within noise of D3D9.
Morts_Adventure still shows a larger relative gap (~+20-35 % on a held picture,
and more in one playing run) because its D3D9 baseline is cheaper while the
backend's per-call overhead is the same shape. Real Windows' own Direct3D 11 and
the upscaler paths have not been re-measured after this work; the numbers here
are from Linux/DXVK.

### Round 2 (2026-12-29)

The bug found by reading round 1 was real: `Block::Apply()` and `forget()` no
longer marked the vertex streams dirty, so after a state block `Apply` the old
streams stayed bound (the test drew the green right-hand geometry instead of
the captured red left-hand one); `DrawPrimitiveUP`/`DrawIndexedPrimitiveUP` still
clear stream 0 / the index buffer as D3D9 says. Fixed in `9e25f98`; `stateblock11`
checks it (10 checks, 0 bad, and `reset11` 0 bad / 0 references).

Next, the per-call and cache costs of round 1 were revisited. The final changes
(`7a04fa5`):
- `TexSlot` and `SampSlot` pack the texture and sampler cache fields per slot
  instead of five parallel arrays; texture format, image pointer, SRV pointer
  and lod are cached in `AnyTexture`.
- `any(t)` is a static pointer offset (with compile-time layout assertions for
  Texture2/Cube/3) instead of the virtual `GetType()` switch; this removed a
  dependent vtable load on every `SetTexture` (measured 3-9 % fewer cycles in
  the quick Waterhole/Morts runs, with fewer L1I/L1D misses and instructions).
- `SetTexture` only marks a sampler dirty when the sampler inputs (comparison,
  min lod) changed or the slot was not bound; lexicographic control still
  re-checks the 16 sampler registers in the sampler loop.
- When an upscaler is active (`world_bias != 0`), `set_targets()` marks all
  sampler slots dirty so the MipLODBias follows render-target changes (copy mode
  has zero bias and cannot show this).
- Rejected after measurement: a constant-buffer ring (`ID3D11DeviceContext1`,
  256-byte aligned slices, `Map(WRITE_NO_OVERWRITE)`, wrap with DISCARD) gave no
  gain over DXVK's `Map(WRITE_DISCARD)`; `UpdateSubresource` was slower (+13 %
  held, +16 % run) and is not equivalent for a 64-byte matrix into the 4 KB
  buffer; a shader-slot mask (`used_srv`) had mixed/no repeatable gain and was
  left out.

The goal of matching Direct3D 9 in three levels while playing was **not** met.
Final `bench.py` (same setup as the fourth round; table in
`PERFORMANCE-NOTES.md`): held Waterhole +11.6 %, playing Waterhole +9.7 %;
held Morts_Adventure +20.9 %, playing +22.0 %; held Watercaves +39.8 %, playing
+24.7 %. Instructions are only +1.8-3.5 % over Direct3D 9; the rest is cache
misses (icache +30-55 %, dcache +14-40 % over Direct3D 9) from our wrapper code
and DXVK's Direct3D 11 frontend, plus the Present blit and constant-buffer
copies. Some of that is DXVK's own 3D11 frontend; closing the rest would need a
different object/batching design, not micro-optimisation.

Checks on this final build: `cmp11.sh` on 12 levels (0 crashes, scenes match;
RMSE varies with simulation timing), AA/look/scale/MSAA combinations, state-block
and reset tests; Windows 64-bit in Proton: copy check 700 pictures
0 wrong pixels, FSR 3.1.5 and XeSS 2.0.2 at 640x360 -> 1280x720, DLSS without
NGX falls back to TAA with its log line; with OptiScaler in the package's
`bin64` the calls were accepted (only that, not real NVIDIA DLSS). (All four
builds compiled from the final source; the shipped Linux library came from Ubuntu 22.04 and the Windows
DLLs from the final source.)

## Working on it: tools and checks

- Comparisons: `tools/perf/bench.py` (needs `GAME=` and `EXE=`, see its header;
  `-p` records the game thread with perf) and `tools/perf/ab.py`; both run headless
  under gamescope. On this 32-bit program perf does not unwind stacks; use a
  debug-built backend (`-g`, no `-s`) and flat `perf report`, or
  `stacks.py`/`samp.c` for translated-code stacks.
- Game tests: `tools/test/run_game.sh`, `notes/test-tools/d11.sh` /
  `env11.sh` (run with `MAD2_D3D11=1`), `cmp11.sh` (D3D9 vs D3D11 pictures),
  `set11.sh` (AA/look/scale combinations), `reset11.cpp` (Reset with changing
  sizes and MSAA), `w11.sh` (Windows x86/x64 in Proton with system d3d11 and DXVK
  d3d11). Back-buffer dumps: `MAD2_D3D_DUMP_BB=1 MAD2_D3D_DUMP_BB_DIR=<dir>`
  (optionally `_AT=<present,...>`).
- Shader reading: `MAD2_DUMP_SHADERS=<dir>` (game bytecode), then
  `tools/gfx/shaderdis.py dir/*.bin`; `tools/gfx/check_sm3.py` checks Microsoft's
  `ps_3_0` limits. Direct3D 11 backend HLSL: `MAD2_D3D11_DUMP=<dir>`.
- Device diagnostics: `MAD2_D3D_TRACE=<n>` (first n device calls),
  `MAD2_D3D_FRAME=<n>`, `MAD2_D3D_DRAWS=<n>`, `MAD2_D3D_DRAWSTATE=1`,
  `MAD2_D3D_RT=1`, `MAD2_D3D_TEXTURES=1`, `MAD2_IMPORT_HIST=1` (top imports and
  D3D slots per frame), `MAD2_GFX_TRACE=<present>`, `MAD2_TRACE_FX=1`.
- Feature switches: `MAD2_GFX_OFF=1`, `MAD2_AA=...`, `MAD2_LOOK=1`,
  `MAD2_RENDER_SCALE=...`, `MAD2_SHADOW_RES=...`, `MAD2_SHADOW_FIX=0`,
  `MAD2_MIRROR=1`, `MAD2_MOTION=...`, `MAD2_WII_CAVES=1`,
  `MAD2_UPSCALER=fsr|xess|dlss|copy`, `MAD2_SM3_STRICT=1`.
- Build the shipped Linux backend in the Ubuntu 22.04 container
  (as in `tools/ship/build_parts.sh`) and copy it to `lib/libd3d9on11.so`; rebuild
  `d3d9on11-{x86,x64}.dll` of the package parts with
  `source/d3d9on11/build.sh win32|win64` whenever `source/d3d9on11` changes.

## Known limits and open ideas

- Direct3D 11: no instancing, fog, sRGB states, resolving depth textures or
  recorded state blocks (`BeginStateBlock`/`EndStateBlock`; a created block can
  be captured and applied); fixed-function pixel programs still build a
  `std::string` and map lookup per draw on the fixed-function path (not hot in
  the tested levels); constant-buffer uploads and the Present blit remain CPU
  costs; upscalers call `forget()` every frame when active. Round 2 left the
  cycle gap at +10-25 % in playing tests, mostly cache misses (see above).
- Direct3D 9 device calls on a separate thread (DXVK's share of the game thread is
  about 10-20 % of a picture) is still an open performance idea in
  `PERFORMANCE-NOTES.md`.
- `drawClippedScene` (18 % in Mort's level) and
  `igDxVisualContext::setBlendingMatrices` (~2 %) are game-code costs noted in
  `PERFORMANCE-NOTES.md`, independent of the renderer backend.
- A real Windows PC and the 64-bit/upscaler paths remain the least-tested areas;
  logs from a real machine are the quickest way to catch driver-specific problems
  (Microsoft's `d3d11`/`d3dcompiler_47` are stricter than DXVK/vkd3d).

## DXVK-Sarek (Vulkan 1.1, 2026-12-29)

DXVK 3.1.1 / 2.5.3 need Vulkan 1.3. Phones and old PCs whose driver stops at
Vulkan 1.1 (Redmi Note 8: Adreno 610, Vulkan 1.1.87) use **DXVK-Sarek v1.15.0**
instead, from its tag only, Direct3D 9 only. It stays an additional choice:
DXVK remains the default on Linux and Android; Sarek is picked automatically on
Android when the driver's highest device API version is below 1.3, and on Linux
the launcher row **Renderer** offers *DX9 + DXVK-Sarek* (never the default; the
other Linux choices are *DX9 + DXVK* (default), *DX11 + DXVK* and *Software
(slow)*), `MAD2_DXVK_SAREK=1` does the same, and `MAD2_DXVK_LIB` still names any library.
`MAD2_DXVK_SAREK=0` forces DXVK; the Android log prints `mad2-android: Vulkan
x.y -> DXVK-Sarek|DXVK`.

### Building it natively

Upstream Sarek v1.15.0 has no native (non-Wine) build. `tools/android/dxvk-sarek-1.15.0-native.patch`
adds the native Windows-type headers (from DXVK 2.x / hyperwin-dxvk, with the
MinGW DirectX header licence notice), the SDL3 WSI from DXVK 2.x, the native
build rules, and:
- BC1-BC3 decoding on upload with three compute shaders (`d3d9_convert_bc1/2/3.comp`);
  Sarek already enables BC only when the adapter supports it, but formats absent
  from the driver made texture creation fail, so the D3D9 lock layout is kept and
  the compressed blocks are expanded into RGBA8 images when BC is unavailable.
  This costs 4-8x the GPU memory of those textures; that path stays as the
  fallback when the game data has not been converted;
- ETC2 blocks behind the D3D9 DXT formats (`DXVK_SAREK_ETC2=1`): DXT1 uploads
  become `VK_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK` (1-bit punchthrough alpha) and
  DXT2-DXT5 become `VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK` (ETC2 RGB + EAC alpha);
  the SRGB variants are mapped too. `dxvk_format.cpp` gains the six ETC2 format
  infos and groups (same 4x4 blocks, 8 or 16 bytes), and the D3D9 device enables
  `textureCompressionETC2`. This keeps the compressed block size in GPU memory.
  `DXVK_SAREK_ETC2` could also be set on a PC to test; if the device has no ETC2
  the old BC decode still runs;
- `VK_SUBOPTIMAL_KHR` accepted on Android (as in the DXVK 2.5.3 patch);
- Sarek already fills unbound sampler/image/buffer slots with dummy resources
  when `VK_EXT_robustness2` is missing, so no robustness-2 patch is needed.
`DXVK_SAREK_FORCE_BC_FALLBACK=1` forces the BC decode for testing on a PC;
`DXVK_SAREK_STRICT=1` is Sarek's own strict extension check.

- Linux 32-bit: `tools/dxvk-sarek/build_linux32.sh SAREK_SRC OUT` (used by
  `tools/ship/build_parts.sh` in Ubuntu 22.04; SDL3 headers are this tree's);
  the result is `lib/libdxvk_d3d9_sarek.so`.
- Android: `DXVK_SAREK_SRC=<Sarek checkout with submodules> tools/android/build_libs.sh ...`
  builds the same source with the Android NDK (API 29, 16 KB pages) into
  `android/lib/{arm64-v8a,x86_64}/libdxvk_d3d9_sarek.so`; the APK builder packs
  it beside DXVK 2.5.3 and the runtime selects it as described above.
- License: zlib (`licenses/DXVK-Sarek.txt`); the native header/fix parts also
  carry the notices in `licenses/hyperwin-dxvk.txt` and
  `licenses/MinGW-w64-headers.txt`; the source tarball and patch are in the
  library sources of a release.

### Checks and what is left

`bctest` (notes/test-tools) uploads DXT1/DXT3/DXT5 blocks with known colours and
reads them back through D3D9: on the RX 6600 both hardware BC and
`DXVK_SAREK_FORCE_BC_FALLBACK=1` give the same colours (0 bad). On Linux, Sarek
was run on the title and all 12 story levels against DXVK 3.1.1 (pictures of the
level scenes, no crashes or not-done lines) and measured in `bench.py`: Waterhole
held 8.52 M cycles / 382 fps against 7.96 M / 398 for DXVK 3.1.1 (+7.1 %), run
12.63 M / 257 against 12.39 M / 261 (+1.9 %); Morts_Adventure held +6.6 %, run
+8.8 %; Watercaves held -0.2 %, run +0.3 % (Sarek's older frontend has slightly
fewer instructions and is close to or ahead on the cheapest scene). The Android
libraries build for arm64-v8a and x86_64, and the Android app builds with the
new runtime selection. Deployed on the Redmi Note 8 on 2026-12-29 (Android 10,
Vulkan 1.1.87, Adreno 610; app installed, game copied): the log says
`mad2-android: Vulkan 1.1 -> DXVK-Sarek` and `D3D9: BC textures are not
supported, decoding them when they are uploaded`; the title and Waterhole
pictures render correctly, 12-13 fps at 1560x720 and 21-22 fps at 1040x480,
with Present taking 28-58 ms (resolution/GPU bound). The only degraded warnings
are custom border colours and vertex attribute divisors; no crashes. After
that test the manifest was lowered to Vulkan 1.1 (`0x401000`) and the rebuilt
app installed again. Touch controls were not script-verified (adb refuses input
injection) and the emulator was not tried for Sarek. The main open risk is
memory: decoding BC textures to RGBA8 grows texture memory 4-8x, so ETC2
conversion on the PC is the better final answer.

### ETC2 conversion on the PC (2026-12-29)

`launcher/etc2/` is a pure-Go ETC2 encoder/decoder plus BC1/BC2/BC3 decoders:
DXT1 (including 3-colour alpha blocks) becomes ETC2 RGB8A1 with punchthrough
alpha, DXT3/DXT5 become ETC2 RGBA8 with EAC alpha. The encoder evaluates planar,
differential, individual, T and H blocks and picks the lowest squared-error
block; solid blocks have exact/short paths. On a 120-texture Waterhole subset
the result is about 38.6 dB RGB / 45.9 dB alpha; on the first full Waterhole
mip0 scan it was about 39.5 dB RGB / 48.3 dB alpha. Decoding matches the
reference decoder (including the Khronos planar example and random blocks);
the C decoder in `native_icons.h` matches the Go decoder on random RGBA8 blocks.

`launcher/etc2conv.go` rewrites an IGZ level in place: every `igImage2` whose
format key is DXT1/DXT3/DXT5 has its mip chain converted block by block; sizes,
handle table and offsets do not change, so the IGA archive stays valid. Other
formats (L8, BGRA/BGRX, raw RGBA8) are left alone. `launcher/etc2prepare.go`
builds a cached copy of the installed compact game for the phone (state folder
`etc2-phone`, invalidated by the source files' size/mtime and the converter
version): all 46 `.bld.pieces` lists and a fresh `levels-1.pool`, plus a fresh
`streams-2.pool` and converted `.arc.pieces` for the 7 streamed archives that
contain `.texs` (loadscreens, legal/victory/demo screens); `.arc.data` is not
rewritten. Inside the `.bld` archives the localized `.pak` entries that embed
pictures are converted too: `MAD2_LOGO_US.png` (the title scene's logo, 1024x512
DXT5 in every `<LANGUAGE>.pak` of `title.bld`) and `demo_logo.png` (in the two
demo levels' `<LANGUAGE>.pak` files). The new pieces list keeps data rows
pointing into the existing `.arc.data`. A full build on this PC takes about
3.5 min for 55 converted files (12,681 textures, 1.75 GB of texture bytes,
about 1.2 GB on disk); the cache is reused by later `--phone` runs. Conversion uses all cores; the
default Go deflate was chosen over the launcher's optimal packer because it is
about 9x faster with only ~1% larger output.

`launcher/icons.go` also makes an ETC2 icon file (`M2E2`, same records/block
layout as `M2IC`); `native_icons.h` detects it and adds an ETC2 RGBA8 decoder
for the first-game buttons. The launcher puts `DXVK_SAREK_ETC2=1` into the
phone's `settings.txt`; `native_android.h` selects Sarek when that flag is set
even on a Vulkan 1.3 device, because DXVK 2.5.3's format table is not patched.
`--phone` pushes the converted pools/lists/icon over the installed game,
leaving `saves`, `my-settings.txt` and `mods/data` alone.

Checked on the x86-64 emulator with SwiftShader (which exposes ETC2) and the
rebuilt emulator APK: the log shows `mad2-android: Vulkan 1.3 -> DXVK-Sarek (ETC2 textures)` and `D3D9: DXT1/DXT5 textures are ETC2 (converted game data)`,
`mad2-icons: 57 pictures in 9 styles, using 3 (modern)`; the title screen and
Waterhole level render with the converted textures (the touch controls' modern
buttons also use the ETC2 icon decoder). On the Redmi Note 8 (Adreno 610,
Vulkan 1.1.87) the log shows `mad2-android: Vulkan 1.1 -> DXVK-Sarek (ETC2
textures)`, `D3D9: DXT1/DXT5 textures are ETC2 (converted game data)` and
`mad2-icons: picture 0 (1024x2048) in style 3` (the game's atlas matched and
was replaced by the ETC2 modern icons); the converted loading/legal pictures,
title scene logo, crisp text and modern touch icons render correctly at
1040x480. The title scene logo was garbled on the first Redmi run because the
`.pak` entries were not converted yet (Sarek read their BC3 bytes as ETC2, so
the title logo broke into colored speckles); converting `.pak` pictures fixed
it and the logo now renders solid on the Redmi. The title/startup log ranged
from about 12 to 28 fps (with Present sometimes 60-65 ms). The BC fallback
tests still pass (`bctest`, 0 bad).
