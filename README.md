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

1. Install the compiler and the 32-bit libraries. The recomp is made on your computer, from your game:
   - Arch, CachyOS, Manjaro (multilib on): `sudo pacman -S clang lib32-glibc lib32-gcc-libs lib32-vulkan-icd-loader lib32-libx11
     lib32-libxext lib32-libxfixes lib32-libxcursor lib32-libxi lib32-libxrandr lib32-libxss lib32-systemd lib32-libpipewire` and one of
     `lib32-vulkan-radeon`, `lib32-nvidia-utils`, `lib32-vulkan-intel`
   - Ubuntu 22.04 and later, Debian 12 and later: `sudo dpkg --add-architecture i386 && sudo apt update && sudo apt install clang gcc-multilib
     libvulkan1:i386 mesa-vulkan-drivers:i386 libx11-6:i386 libxext6:i386 libxfixes3:i386 libxcursor1:i386 libxi6:i386 libxrandr2:i386
     libxss1:i386 libudev1:i386 libpulse0:i386`
   - Fedora: `sudo dnf install clang glibc-devel.i686 libgcc.i686 vulkan-loader.i686 mesa-vulkan-drivers.i686 libX11.i686
     libXext.i686 libXfixes.i686 libXcursor.i686 libXi.i686 libXrandr.i686 libXScrnSaver.i686 systemd-libs.i686 pipewire-libs.i686`

   Tried on fresh Ubuntu 22.04, Fedora and Arch systems; Debian and other versions were not.
2. Unpack `mad2recomp-1.0-linux.tar.gz` and start `./mad2launcher`.
3. Go on with *Install* below.

## Windows (beta)

Everything needed comes along, the compiler too. **It was only tested in Wine so far, not on a real Windows PC**; reports are welcome.

You need 64-bit Windows 10 or 11.

Known limit: letters like ä or ж in a path are not tested and may fail. That goes for the folder of the recomp, the game folder and your
Windows user name (the settings are in `%AppData%\mad2recomp-launcher`).

1. Unpack `mad2recomp-1.0-windows.zip` into a normal folder (not `Program Files`) and start `mad2launcher.exe`.
2. Go on with *Install* below.

## Install

1. **Game folder**: the one with `Mad2.exe`.
2. **Extra languages**: choose the folder of the Czech, then the Polish, then the Russian copy (a few seconds each; the folder with
   `Content` in it, or the one with the `.bld` files), or a folder with finished `.lang` files.
3. **Install to**: an empty folder. Then press **Install**. Step 1 translates and compiles the engine: about 100 seconds on a 12-thread processor, longer on
   smaller ones. Step 2 makes a compact copy of the game with everything built in: a few minutes and 4.3 GB. Your original is only read and is
   not needed afterwards, except for later updates.
4. Press **LAUNCH** or **LAUNCH DEMO**.

Updating: unpack the new release into a new folder, move your `patches/languages/*.lang` over, and press **Install [Update]**. Only what changed is done again.

If something goes wrong, the game's messages are in `~/.config/mad2recomp-launcher/last-run.log` (Windows: `%AppData%\mad2recomp-launcher`).

## Known limits

- Movies are not played.
- The levels of the first game are a test and not finished.
- Android: an app can be made and copied to a phone ([docs/ANDROID-NOTES.md](docs/ANDROID-NOTES.md)). It was installed on one phone so far and needs a controller.

## More

- [CHANGELOG.md](CHANGELOG.md)
- [BUILDING.md](BUILDING.md): how it is put together and how to build it from the source tree, for developers. The notes in `docs/` go into detail.
- [docs/CHEAT-CODES.md](docs/CHEAT-CODES.md), [docs/MODS.md](docs/MODS.md) (Lua mods; all are off until you switch them on)
- Licence: MIT ([LICENSE](LICENSE)); [THIRD-PARTY.md](THIRD-PARTY.md) lists what is by others and what belongs to the owners of the game

This project is not connected to DreamWorks, Activision or Toys for Bob.
