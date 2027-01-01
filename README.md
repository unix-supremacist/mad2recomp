# Madagascar: Escape 2 Africa, recompiled

The PC game from 2008 as a native program for Linux and Windows: its engine is translated from machine code to C and compiled together
with a new runtime. No emulation, and on Linux no Wine.

What it adds: any resolution and wide screens with a correct HUD, high frame rates with the 60 fps speed everywhere, anti-aliasing and
render scale, sharper shadows, optional light effects, controllers and keyboard at the same time with the right button pictures, mouse
support, the demo levels, restored costumes, new cheats, a new Volcano Rave song, Lua mods, and all ten languages of the game in one copy.

## What you need

- **Your own copy of the game**: the international (English) PC version. Any `Mad2.exe` will do, also one that was changed to run without the disc.
- **The Czech, Polish and Russian texts and voices.** The levels are put together for all ten languages, so all three are needed. They are not part of
  the download. The launcher takes them from a copy of the game in that language and keeps them in one file per language
  (`patches/languages/CZECH.lang`, `POLISH.lang`, `RUSSIAN.lang`, about 270 MB each). You need each copy only this once; keep the `.lang` files and
  you never need it again.
- Optional: **Madagascar (2005) for PC**, for its moves, minigames and levels. Its folder has to stay where it is as long as you use them.
- About 6 GB of free space, and a graphics card with Vulkan (Linux) or Direct3D 9 (Windows).

## Linux

1. The game is a 32-bit program and uses the system's own graphics driver, so the system needs a few 32-bit libraries (if you have Steam, most
   are there). The launcher says what is missing.
   - Arch, CachyOS, Manjaro (multilib on): `sudo pacman -S lib32-glibc lib32-vulkan-icd-loader lib32-libx11 lib32-libxext lib32-libxfixes
     lib32-libxcursor lib32-libxi lib32-libxrandr lib32-libxss lib32-systemd lib32-libpulse` and one of `lib32-vulkan-radeon`,
     `lib32-nvidia-utils`, `lib32-vulkan-intel`
   - Ubuntu 22.04 and later, Debian 12 and later: `sudo dpkg --add-architecture i386 && sudo apt update && sudo apt install libc6:i386
     libvulkan1:i386 mesa-vulkan-drivers:i386 libx11-6:i386 libxext6:i386 libxfixes3:i386 libxcursor1:i386 libxi6:i386 libxrandr2:i386
     libxss1:i386 libudev1:i386 libpulse0:i386`
   - Fedora: `sudo dnf install glibc.i686 vulkan-loader.i686 mesa-vulkan-drivers.i686 libX11.i686 libXext.i686 libXfixes.i686
     libXcursor.i686 libXi.i686 libXrandr.i686 libXScrnSaver.i686 systemd-libs.i686 pulseaudio-libs.i686`
2. Download `mad2recomp-1.0-beta2-rc25-x86_64.AppImage`, make it executable (file manager: *Properties*, or `chmod +x`) and start it.
3. Go on with *Install* below.

The AppImage brings its own compiler. It works in `~/.local/share/mad2recomp` (about 2 GB with the language files; mods go to `mods/` there).
After a newer AppImage the *Install* row says *Out of date [Update]*: press it once.

Without the AppImage: build from this tree ([BUILDING.md](BUILDING.md)). That uses the compiler of the system: also install
`clang lib32-gcc-libs` (Arch), `clang gcc-multilib` (Ubuntu, Debian) or `clang glibc-devel.i686 libgcc.i686` (Fedora).

## Windows (beta)

Everything needed comes along, the compiler too. **It was only tested in Wine so far, not on a real Windows PC**; reports are welcome.

You need 64-bit Windows 10 or 11.

Known limit: letters like ä or ж in a path are not tested and may fail. That goes for the folder of the recomp, the game folder and your
Windows user name (the settings are in `%AppData%\mad2recomp-launcher`).

1. Unpack `mad2recomp-1.0-beta2-rc25-windows.zip` into a normal folder (not `Program Files`) and start `mad2launcher.exe`.
2. Go on with *Install* below.

The row **Renderer** chooses what draws, and which program runs:

| Renderer | |
|---|---|
| Direct3D 9 | Windows' own; the normal choice |
| DXVK (Vulkan) | what the Linux version uses; may be faster or slower, depending on the graphics driver. Needs a driver with Vulkan 1.3; without one the game notices at the start and takes Direct3D 9 |
| Direct3D 11 | our own backend on Windows' own Direct3D 11: new, for trying out. The first minutes can hitch while it compiles the shaders; it keeps them |
| Direct3D 11, DXVK | the same backend on DXVK's Direct3D 11 (Vulkan) |
| Direct3D 11, 64-bit | the only one with **FSR**, **XeSS** and **DLSS** (row *Anti-aliasing*). They are files of AMD, Intel and NVIDIA, not part of this project: choose one and press Enter, and the launcher downloads it from its maker (with its licence text beside). DLSS needs an NVIDIA RTX card and is not tried on one yet |
| The four with "64-bit" | the same with the new 64-bit program. For trying out: about as fast (2 % slower in our test), but new. The first time, press **Install** once more, which compiles it |

## Install

1. **Game folder**: the one with `Mad2.exe`.
2. **Extra languages**: choose the folder of the Czech, then the Polish, then the Russian copy (a few seconds each; the folder with
   `Content` in it, or the one with the `.bld` files), or a folder with finished `.lang` files.
   With `mad2recomp-languages.zip`, all three in one (`tools/ship/make_languages.py` makes it from your `.lang` files): choose the folder it is in,
   still zipped. Next to the AppImage it is found by itself.
3. **Install to**: an empty folder. Then press **Install**. Step 1 translates and compiles the engine: about 100 seconds on a 12-thread processor, longer on
   smaller ones. Step 2 makes a compact copy of the game with everything built in: a few minutes and 4.3 GB. Your original is only read and is
   not needed afterwards, except for later updates.
4. Press **LAUNCH** or **LAUNCH DEMO**.

Updating with the AppImage: start the new one and press **Out of date [Update]**. On Windows: unpack the new release into a new folder, move your `patches/languages/*.lang` over, and press **Install [Update]**. Only what changed is done again.

If something goes wrong, the game's messages are in `~/.config/mad2recomp-launcher/last-run.log` (Windows: `%AppData%\mad2recomp-launcher`).

## Xbox (experimental, untested)

Build a private package from your own installed game using the [Xbox builder instructions](launcher/README.md#xbox-uwp). Only the separate probe app has run on a console. The package includes SDL3-UWP as an optional second backend (`--xbox-backend sdl3`, or a marker file in LocalState); the default is still our built-in Xbox code.

## Known limits

- The levels of the first game are a test and not finished.
- Android: the launcher makes an app from your game and copies both to the phone (page **Android phone**; [docs/ANDROID-NOTES.md](docs/ANDROID-NOTES.md)). It has touch controls and works with a controller. Tried on one phone and in Google's emulator so far.

## More

- [CHANGELOG.md](CHANGELOG.md)
- [BUILDING.md](BUILDING.md): how it is put together and how to build it from the source tree, for developers. The notes in `docs/` go into detail.
- [docs/RENDERER-NOTES.md](docs/RENDERER-NOTES.md): how the game's renderer works, our Direct3D 9 hooks and both backends
- [docs/CHEAT-CODES.md](docs/CHEAT-CODES.md), [docs/MODS.md](docs/MODS.md) (Lua mods; all are off until you switch them on), [docs/ACHIEVEMENTS.md](docs/ACHIEVEMENTS.md)
- Licence: MIT ([LICENSE](LICENSE)); [THIRD-PARTY.md](THIRD-PARTY.md) lists what is by others and what belongs to the owners of the game

## Thanks

- setlore: the mod behind the option "Game logic" (a fixed number of steps a second), and mad2patch (MIT), whose research, crash, loading, drawing and mouse fixes this project draws on

This project is not connected to DreamWorks, Activision or Toys for Bob.
