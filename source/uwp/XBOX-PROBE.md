# Mad2 UWP test app: what to do on the Xbox

This is an **empty probe app** (our code only, no game files). It checks whether the Xbox lets a
UWP x64 app do the memory, file, D3D11, pad and sound things the game needs. It is **not the game**
and we cannot tell whether the Xbox port works until we see its log. "Not tried on an Xbox" until then.

Files you need:

- `Mad2UwpTest.appx` — the app (our code, signed with a test certificate)
- `mad2recomp-uwp.cer` — the public certificate for that signature
- this file (`XBOX-PROBE.md`)

The private key is not in any of these files or in git.

## On the Xbox (Developer Mode, as it already is)

1. On the Xbox, open **Dev Home** → **Home** tab → **Remote Access** → **Remote Access Settings**.
   Make sure **Enable Xbox Device Portal** is on and a username/password are set there. Note the
   https address shown under Remote Access (usually `https://<xbox-ip>:11443`).
2. On a PC browser open that address. Accept the warning about the Xbox's own certificate (Details →
   Go on to the webpage), then sign in with the Device Portal username/password.
3. Install the certificate once: in the Device Portal's **Home** / **Apps manager** page, use
   **Install certificate** (or the certificate box in the install dialog) and choose
   `mad2recomp-uwp.cer`. If there is no separate certificate button, choose it in the app install
   dialog below; the console must trust `CN=mad2recomp` before it will install the app.
4. Set new UWP apps to Game mode: in the Device Portal go to **Settings** → **Preference Settings** →
   tick **Treat UWP apps as games by default** (Game mode gives 5 GB of memory; App mode only 1 GB).
   Alternatively after installing, in Dev Home select the app, press the View button, View details,
   and set **App type** to **Game**.
5. Still in the Device Portal **Home** page, under **My games & apps**, choose the add/install app
   control, select `Mad2UwpTest.appx` as the app (and `mad2recomp-uwp.cer` if it asks for a
   certificate), and start the install. Wait for it to finish.
6. Start **Mad2 UWP test** from Dev Home (Games & apps). The screen is grey for a moment and then changes
   its colour every second (also when you press a pad button). **Please note which colours**: many
   different ones = good; only bright and dark red = the memory test failed; only white and black = no
   log could be written. It plays a short tone once.
   You can press buttons on a pad; after 60 seconds it stops by itself, or press the pad's **Back**
   (View) button to stop it sooner. On screen, the colours are enough; the text is in the log.

## What to send back

In the Xbox Device Portal open **File Explorer** (left side) → **LocalAppData** →
`Mad2Recomp.UwpTest_...` → **LocalState** and download/select **`mad2-uwp-log.txt`**.

Send that `mad2-uwp-log.txt` back. It is written line by line and flushed after every line, so it
is complete even if the app is stopped. If the app did not start at all, say what the Device Portal
showed (error text/code) and, if possible, take a screenshot on the Device Portal **Media capture**
page. The log already contains:

- Windows version, device family, app memory limit, core count, D3D11 feature level, Game mode state
- whether the 4 GB + 64 KB reservation and 1 GB commit work, whether the fixed low address ranges
  work, whether page protection changes and file mappings work
- whether the vectored exception handler is called
- whether files can be written/read/deleted in the app's own folder
- whether XAudio2 plays and what the pad reports
- one line each second while the colours change (with the Present result)
