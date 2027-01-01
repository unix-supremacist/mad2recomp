# source

| Folder | |
|---|---|
| `runtime/` | what the translated game runs on. `linux_runtime32.c` is the one file that is compiled; it includes `linux_runtime.c`, the `runtime_*.h` core pieces (module loading, import handlers, dispatcher, guest threads/heap/COM, config DOM, entry point) and the `native_*.h` feature parts: Direct3D 9 (`native_d3d9.h`), look and scaling (`native_gfx.h`), wide screen, input (`native_xinput.h`), sound (`native_audio_sink.h`), time step (`native_timestep.h`), Lua mods (`native_lua.h`), debug menu (`native_menu.h`) |
| `XRC/` | the translator from x86 machine code to C, with its own README |
| `maps/` | function lists per DLL (address, size). `retail-fixed/`: the three DLLs where the full game differs from the demo |
| `overrides/` | what the translator cannot find out itself: floating-point arguments and results of calls |
| `metadata/dlls.json` | the DLLs, their addresses and checksums |
| `patches/` | byte changes before (`*.txt`) and code changes after (`*.edit`) the translation |
| `demo-exe/` | the translated start-up program |
| `third_party/` | headers of SDL3 and vkd3d, Wine's `msvcr80.dll` |

`modules_generated.h`, `d3d9_abi_generated.h`, `native_d3d9_calls_generated.h` and `fmod_untrans_generated.h` were generated once from the DLLs
and the Direct3D headers.

How the game draws and how the Direct3D 9 hooks and the Direct3D 11 backend work: `docs/RENDERER-NOTES.md`.
