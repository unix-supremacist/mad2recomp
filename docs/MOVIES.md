# Movies

The game's movies are Bink 1 files (`BIKi`, 1280x720, 30 fps, sound 48 kHz) inside the `.arc` files. `igBinkMovie.dll` (translated like the rest) plays them with 17 functions of `binkw32.dll`, which
is not part of the recomp: `source/runtime/native_bink.h` has these functions, `source/runtime/third_party/bink/bink.h` the decoder (FFmpeg's, one file, LGPL).

| Movie | Where |
|---|---|
| `dw_720`, Activision, Toys for Bob, `Movies/logo-1280x720.bik` (global) | start of the game; each can be skipped with a button |
| `intro.bik` (11 sound tracks) | title: Begin Story; shop |
| attract movie, Kung Fu Panda trailer | title, when nothing is pressed |
| `planecrash.bik` (11 sound tracks) | end of Up to the Plane; shop |
| `Mad2Credits3.bik` | credits (silent, the music comes from the level) |
| two more | shop |

- **Decoder checked** against FFmpeg: every frame of all 11 different movies has the same bytes, the sound differs by at most 1 of 32768.
- **Time**: a frame is due at n * div / fps. The first frame of a movie brings 0.76 s of sound in advance, and the log (`MAD2_MOVIE_LOG=1`) shows that the reserve stays the same to the end. After a hitch of over a second
  the movie goes on from where it was; if the sound is more than 0.1 s off, silence is put in or some is left out.
- **Languages**: the engine names two track ids, 0 and the language's; the last one that the file has is used.
- **Wide screens**: the engine stretches a movie over the window. It is told that the picture has the window's shape, and gets it with black sides (or above and below).
- **"Press Start to begin" over the intro**: from the title's own script, the same with untouched files.
- `MAD2_MOVIES=0`: no movie opens and the game goes on without. Good for scripted runs (the logos take 50 s; with a pad: a button about 1.5 s into each).
- The credits draw through the screen effect copy, which used to read every frame back (`GetRenderTargetData`); `native_screencopy.h` now copies that whole picture on the card with `StretchRect` (partial or other copies stay on the readback). `native_photos.h` still leaves long genuine photo readback series alone.
