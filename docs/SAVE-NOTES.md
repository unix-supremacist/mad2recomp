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
Waterhole started without a crash. Windows 32/64 runtime syntax checks pass. Not
tried on real Windows, the phone or Xbox.

Not yet done here: treating a 0-byte save file as missing and atomic save writing
(mad2patch C2).
