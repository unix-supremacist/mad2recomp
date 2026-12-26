# Water Caves like on the Wii (2026-12-22)

`MAD2_WII_CAVES=1`, launcher row "Water Caves" (on by default). Code: `source/runtime/native_cave.h`. The old attempt (`mad2modloader/mad2fogfix`) stopped before this.

## What differs
- **Light textures**: same bake, but the Wii's files have a grey floor removed. Measured per brightness step, all channels, exactly linear:
  `LM_sec1: wii = 0.66*(pc-58)`, `LM_sec2: wii = 0.41*(pc-73)` (0..255). That is where the teal, blue and yellow come from; on PC the grey hides them.
- **Lamp**: the PC multiplies the baked light with a warm directional light; the Wii does not.
- **Fog**: PC close and teal (far 23.4, factor 0.0433, min 0.2, colour 0.04 0.28 0.34); Wii deep blue and far. Fitted: far 70, factor 0.0143, colour 0.15 0.33 0.46.
- Rock, ceiling and floor pictures are the same.

## How it is done
No new files: constants of the PC's own shaders are replaced for the draws in this level (`psp_blendMode`, ambient, diffuse, fill, specular, `g_fogColor`, `g_fogParams`).
`light = saturate(blendMode.z*x + 1)` clamps the bright half, so `cave_patch` changes that one instruction to `+ blendMode.w` (unused by the game, sent as 1 everywhere else).
Normal maps and highlights of the PC stay (softened). The floor gets 0.46 because walls lose about half their light to the relief.
`MAD2_CAVE_TUNE=k,r,g,b,diffuse,fill,fogR,fogG,fogB,far,factor,max,min` overrides the numbers for a test.

Match at the first camera (Wii / PC before is grey-teal / PC now): far 40,84,113 / 38,84,117; left wall 40,79,75 / 40,75,66; right wall 54,68,63 / 57,67,66; ceiling 23,44,50 / 28,56,61.
The second cave was compared only with the old PC look, not with the Wii.

## Wii pictures
`mad2-consoles/dolphin-portable` runs offscreen: `LD_LIBRARY_PATH=.../usr/lib gamescope --backend headless -- dolphin-emu -u COPY_OF_USER -b -e iso/wii_watercaves.iso` with
`-C Dolphin.Movie.DumpFrames=True`; buttons through a fifo `user/Pipes/p1` (`Device = Pipe/0/p1` in WiimoteNew.ini). New Game in an empty slot starts in Water Caves on that disc.

The levels contain the complete pixel shader source as text (search `artistShadowColor` in an unpacked level.bld): comments, `calculateCastShadow`, `applyCaustic`, `applyFog`.

## Light that stays off (2026-12-26)
A player reported that this light and the Shaders option stopped after a while, with both still on in the launcher. Not reproduced: after eight levels in one session beta 1 still had both.
Found while looking, and changed: the list of shaders had 256 places and was never emptied (about 60 used after eight levels, so only a very long session fills it), now 4096 and emptied;
remembered textures are forgotten when a new one gets their address; and `native_gfx.h` gave up for good when its pictures could not be made once, now it tries again with less, and with the
player's settings again after a device Reset (`MAD2_GFX_TESTFAIL=n` fails the first n tries, `-n` the first n after a Reset). `MAD2_CAVE_LOG=1` logs the number of shaders.
What a report needs: `last-run.log` from right after it happened, before the next start. "mad2-gfx: ... look=1" shows that the setting arrived, "mad2-cave: light map" that the light worked.
