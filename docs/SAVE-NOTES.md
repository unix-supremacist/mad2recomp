# Saves that fail

Adapted from setLore's mad2patch v1.1 (`docs/research/saves.md`; MIT, `licenses/mad2patch.txt`).

If a save cannot be read or written (Windows' controlled folder access, a read-only
folder, a network share, a full disk, a removed stick), the original game can wait
for ever: the title's New Game stays at "Saving...", a failed autosave leaves its
request set, and a failed load never brings up the menu.

## What the recomp does

- **File errors reach the engine as Windows errors.** The host file layer maps
  `errno` to the Windows error code (`CreateFileA`/`CreateFileW`,
  `ReadFile`/`WriteFile`, `GetOverlappedResult`, `DeleteFileA`) instead of always
  reporting `ERROR_FILE_NOT_FOUND`. A read-only folder gives `ERROR_ACCESS_DENIED`
  (5), a full disk or failing flush gives `ERROR_DISK_FULL` (112), and an overlapped
  operation that failed stores its error in `OVERLAPPED.Internal` so
  `GetOverlappedResult` fails with it. Writes are flushed after each `WriteFile`
  so a full disk is noticed there.
- **Errors of a pending save operation finish the item.**
  `igWin32StorageDevice::update` (igCore 0x72e30) used to leave a failed pending
  item at status 1 ("under way"), blocking every file behind it. Right after the
  original update, `mad2_save_late_after` (`source/patches/igCore.savelate.edit`,
  `source/runtime/native_savefix.h`) sets the item's status with the game's own
  `getOSError` (igCore 0x6fe90) when the last error is not `ERROR_IO_INCOMPLETE`
  (996).
- **The save screens recover.** Around `System::tickSaveGame` (ScriptInfoLib
  0x4a01f260, `source/patches/ScriptInfoLib.savestate.edit`) the helper watches
  `_saveGameMirror` (0x4a0a2784). If it rests for 1 s in an error state (5..19,
  not 18) the remembered request (1 load, 2 save, 23 delete) is tried twice more;
  then the state becomes 0 (done after saving or deleting) or, after loading, 18
  (the game's own "Game data is corrupt ... Continue without saving / Delete Save
  Game" question). No new text is added.
- **Whole saves and empty saves.** A save written with `save_gameN` goes to
  `save_gameN.tmp`, is flushed and synced, and is renamed over the real file when
  the game closes the handle. A failed flush, sync or rename keeps the old save,
  removes the temporary file and returns failure with the Windows error. Read-only
  files, directories and symlinks keep the original open failure instead. A
  0-byte `save_gameN` opened for reading is reported as `ERROR_FILE_NOT_FOUND`
  and left untouched, so the game skips that slot and continues its save scan.

- **Non-ASCII save folders on Windows.** The launcher passes folder settings as
  Unicode, but Windows' narrow C environment turns letters outside the system
  code page into `?`. The Windows runtime now reads every `MAD2_*` setting from
  the wide environment as UTF-8 and converts paths back to UTF-16 for its file
  calls (`fopen`, `stat`, `mkdir`, `rename`, `remove`, `access`,
  `GetFileAttributesW`, `MoveFileExW`). It also finds its program folder with
  `GetModuleFileNameW` and sets the working folder with `SetCurrentDirectoryW`,
  so a Cyrillic user folder no longer breaks module loading or saves.

## Switches and tests

- `MAD2_SAVE_FIX=0` turns both hooks off (bits: 1 = update error status,
  2 = save screen retries; default 3).
- `MAD2_SAVE_TRACE=1` logs fixes, retries and finals.
- `MAD2_SAVE_LATE=TYPE:CODE` (test only) makes a pending save item of that type
  (2 write, 3 read) fail with the given Windows error code in `update`, forcing
  the completion-error path without a failing disk.

Headless Linux checks (installed copy, 1280x720, title keys):
read-only saves folder: "Saving..." recovered to the damaged-data question and
then the menu; `save_game0` -> `/dev/full`: `WriteFile` failed with 112, state 19
retried twice and then became 0 and the level started; `MAD2_SAVE_LATE=2:70` with
fix on gave five fixed errors, retries and a final state 0, while `MAD2_SAVE_FIX=0`
stayed at "Saving..."; normal New Game wrote `save_game0` (13568 bytes) and
Waterhole started without a crash. With whole saves and missing 0-byte saves: a
0-byte `save_game0` stayed 0 bytes, was logged as missing, slots 1-3 were tried
and the title slot menu showed New Game/Quit with no damaged-data question; a
normal New Game wrote `save_game0.tmp`, renamed it to a 13568-byte `save_game0`
with the same sha256 as before and no `.tmp` file left, and a second run read it
(profile `save_game0` active); a temporary file pointing to `/dev/full` failed
with 112, kept the old save and the savefix retry saved normally; `save_game0` as
a symlink to `/dev/full` still failed and recovered through the savefix. Windows
32/64 runtime syntax checks pass. In headless Proton with the Windows 64-bit
runtime and `MAD2_SAVE_DIR=Z:/home/.../Иван/saves`: the path kept its Cyrillic
letters, a fresh save folder was created with `mkdir`, New Game wrote
`save_game0.tmp` and renamed it to a 13568-byte `save_game0` with the same
sha256 as Linux, and the next scan read it back; the build before this fix
logged `????` and every save open failed. Not tried on real Windows, the phone
or Xbox.
