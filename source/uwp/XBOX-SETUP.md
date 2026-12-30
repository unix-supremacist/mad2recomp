# Mad2 Recomp for Xbox: what to do on the Xbox

This is the **game package**, built on this computer from the player's own installed copy of the game. It is
not for sharing. "Not tried on an Xbox" for this package until its log says otherwise.

Files you need (all in the same folder as this file):

- `Mad2Recomp.appx` — the game app (about 4.3 GB, signed with the test certificate)
- `mad2recomp-uwp.cer` — the public certificate for that signature
- this file (`XBOX-SETUP.md`)

The private key is not in any of these files or in git.

## On the Xbox (Developer Mode)

1. On the Xbox, open **Dev Home** → **Home** tab → **Remote Access** → **Remote Access Settings**.
   Make sure **Enable Xbox Device Portal** is on and a username/password are set there. Note the
   https address shown under Remote Access (usually `https://<xbox-ip>:11443`).
2. On a PC browser open that address. Accept the warning about the Xbox's own certificate (Details →
   Go on to the webpage), then sign in with the Device Portal username/password.
3. If the certificate `mad2recomp-uwp.cer` is not already trusted on the console from the test app,
   install it once: **Home** / **Apps manager** → **Install certificate**, or choose it in the app
   install dialog. The console must trust `CN=mad2recomp` before it will install the app.
4. Set new UWP apps to Game mode: in the Device Portal go to **Settings** → **Preference Settings** →
   tick **Treat UWP apps as games by default** (Game mode gives 5 GB of memory; App mode only 1 GB).
   Alternatively after installing, in Dev Home select the app, press the View button, View details,
   and set **App type** to **Game**.
5. Still in the Device Portal **Home** page, under **My games & apps**, choose the add/install app
   control, select `Mad2Recomp.appx` as the app (and `mad2recomp-uwp.cer` if it asks for a certificate),
   and start the install. The package is about 4.3 GB: wait for the upload/install to finish.
6. Start **Madagascar 2 Recomp** from Dev Home (Games & apps). First goal is the title screen with
   sound. If the screen stays black or the app stops, the log tells how far it got.

## Optional SDL3 backend

The package includes `SDL3.dll` from SDL3-UWP (XboxEmulationHub fork, 3.4.22). By default the game uses its
own window, XInput and XAudio2 code. To try the SDL3 backend without rebuilding the package, create an empty
file named `mad2-uwp-backend-sdl3.txt` in LocalState (the same folder as `mad2-uwp-log.txt`). To make it the
package default, build with `--xbox-backend sdl3` (adds `uwp-backend-sdl3.txt` to the package).

SDL3 needs Microsoft's UWP C++ runtime DLLs (`MSVCP140_APP.dll`, `VCRUNTIME140_APP.dll`,
`VCRUNTIME140_1_APP.dll`, `vccorlib140_app.DLL`). If they or `SDL3.dll` cannot be loaded, the log says so and
the game falls back to the built-in backend. The SDL3 backend has not been run on an Xbox.

## What to send back

In the Xbox Device Portal open **File Explorer** (left side) → **LocalAppData** →
`Mad2Recomp.Game_...` → **LocalState** and download/select **`mad2-uwp-log.txt`**.

Send that `mad2-uwp-log.txt` back. Diagnostics are written without buffering. A solid red screen
for about ten seconds means the app could not open its log in LocalState. If the app did not start at all, say what the Device Portal
showed (error text/code) and, if possible, take a screenshot on the Device Portal **Media capture**
page. The log already contains:

- the chosen Xbox backend (built-in or SDL3, and any fallback message), CoreWindow size, `d3d9on11.dll` load result and `mad2_uwp_d3d_init` result
- the renderer device/feature level, first shader compile through `libvkd3d-shader-1.dll`, and the first `Present`
- audio setup (XAudio2 master voice / first stream) and XInput polling
- the game's own boot progress and any crash or stop line
