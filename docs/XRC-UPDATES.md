# Full merge to upstream ef19e66 (2026-12-19)

`source/XRC` is now upstream `ps4star/XRC` **`ef19e66`** (latest, 2026-12-18) plus the MAD2 fork changes. This
supersedes the "not merged" verdicts and the recommendation in the 2026-12-18 section below.

- (2026-12-23: upstream main is still `ef19e66`. The workspace below is gone from the cache; clone upstream and fetch the bundle to get it back.)
- Workspace: `XRC-upstream`, branch `mad2-fork`: `c567a06` (the fork's files committed on its base
  `7e66d6e`) -> `5fd5dc7` (merge of `ef19e66`) -> `8b5ef81` (atomics + fixes). Durable copies in the project:
  `source/XRC/patches/mad2-fork/mad2-fork-on-ef19e66.diff` (the fork delta over upstream, `src/` + `include/`) and
  `mad2-fork.bundle` (`git clone`/`fetch` it on top of upstream; prerequisite `ef19e66`).
- Old tree and binary: `.cache/xrc-merge-backup/XRC-pre-ef19e66/`, `source/XRC/xrc.pre-merge`.

Conflict resolution:
- `src/xrc.odin`: upstream's. The fork's copy was byte-identical to `39ad2c5`; all six conflicts were upstream
  removing the old `--llvm` IR mode (`xrc_ir.odin`), which MAD2 never used.
- `src/xrc_copy.odin`, `src/xrc_xmask.odin`: upstream's (the fork had verbatim `39ad2c5` copies).
- `src/xrc_fp.odin`: the fork's (a superset: upstream's CRT import effects plus `x87_slot`, and flex forwarders).
- `include/xrc.h`: the fork's 64-bit atomic `XIc` / `XCALL` (not upstream's two-entry cache; `XCtx` layout unchanged,
  checked with offsetof), the fork's `XRC_MAP32` copy helpers, plus upstream's new `XRC_XMASK_CHECK` block.
- `src/config.odin`, `src/xrc_stack.odin`: merged cleanly (`x87_slot`, `XRC_STACK_SPEC` kept).
- `src/xrc_fwd.odin` (new upstream frame-slot forwarding): handles the fork's `Esp_Ind` stack state as unknown.

New in the fork: **atomic lock-prefixed read-modify-writes**. `lock add/sub/and/or/xor/inc/dec/xadd/cmpxchg` on memory
and `xchg` with memory are emitted as one `__atomic_*` operation (flags from the old value), because MAD2 runs guest
threads in parallel. Upstream emits them as plain load/op/store ("guest threads are not run concurrently").
`XRC_ATOMIC=0` restores that. Operands the forwarding pass keeps in a local are left plain (frame slots are
thread-private). The shipped `gen/` was patched to the same effect by `tools/atomics/patch_atomics.py`
(FMOD-STATUS.md); retranslating with `xrc.pre-merge` would silently drop it.

Verification of the merged translator (`XRC_NO_COPYRUN=1 XRC_XMASK=0`, same flags for the fork binary as control):
- igCore: 8137 functions, 8136 ok, as with the fork; the identical set of 183,515 distinct instruction addresses.
  All 366 distinct lock sites (335 xadd, 25 xchg, 6 cmpxchg; the same set the fork emits) are atomic. The fork's
  output has more *copies* of them (726 xadd occurrences vs 335) only because it inlines differently.
  447 `lock` instructions in the compiled objects.
- AWL 1756/1756 ok; fmod (function map rebuilt from the shipped `xrc_table.c`) 3128/3169, the same as the fork.
- All generated pages of all three compile with the shipped `clang-23 -m32` flags against the merged headers; their
  undefined symbols all resolve against the runtime and module tables (except 3 fmod functions that the synthesized
  test map produced in both the fork's and the merged output, so not a merge issue). The merged translator's output
  has been compiled and symbol-checked, **not linked into a running build**.
- `linux_runtime32.c` compiles against the merged headers with an identical defined/undefined symbol set.
- The merged `xrc.h` changes codegen of *existing* pages (upstream rewrote helpers: `xbsf`/`xbsr`/isnan via builtins,
  simpler float->int range checks, new SSE integer `xvi_*` helpers). Upstream's `xbsf(0)` is undefined where the old one
  looped forever; both are only reached on a guest `bsf` of 0 with ZF ignored.
- **Installed and live-tested**: all 262 linked module objects and the runtime were recompiled from their `cmd.json`
  against the installed merged headers (0 failures) and `bin/mad2-retail` relinked. `tools/atomics/regress.sh`:
  Waterhole 200 s and SM64-Bob 200 s, 0 crashes, fps 58.7-60, 199/199 sink reports dropped=0, real FMOD critical
  sections active. To roll back the headers: restore `.cache/xrc-merge-backup/XRC-pre-ef19e66` to `source/XRC` and
  `.cache/xrc-merge-backup/build-native32` to `source/build/native32`, then run `tools/rebuild-recomp-runtime.sh`
  (`mad2-retail.atomics-oldhdr` there predates the AlchemyCommonLib atomics patch; do not use it alone).

**Update 2026-12-23: everything is retranslated now**, from the retail DLLs at every build (BUILDING.md, `launcher/build.go`; 3 seconds). Used with
`XRC_NO_COPYRUN=1 XRC_XMASK=0`; `XRC_INLINE=0` for AWL, ScriptInfoLib and ViewerCommonLib; `overrides/mad2-demo` for fmod and SoundRTLib, `mad2-retail`
for the rest. Compared with the C that was in use before (67,237 functions): 63,128 are the same text. 3,403 differ in text (callee pasted in or called,
added casts, comments) but have the same list of own instructions. 4 in ScriptInfoLib (4a031190, 4a0311b0, 4a0311c0, 4a0311d0) were cut short before
and are complete now. 702 are gone: 698 in ScriptInfoLib were data tables listed as code (empty bodies), 2 there began in the middle of an instruction
(4a031196, 4a0311ba), 2 in ActorRTLib are the atan2 import stubs, which go through the runtime (checked: called and right). All 415 atomic operations are
there plus one more (AWL 4201b5cd, an `xchg` that was plain).
The missing function lists: fmod's was found in the FMOD work of 2026-12-13, ScriptInfoLib's was put together from its old range report and the old C
(`tools/translate/map_from_c.py`), then corrected by hand (data tables and two false entries out, sizes); both are in `source/maps/`. Not used yet: upstream's copy runs, xmm masks and frame forwarding (`XRC_FWD`).

# XRC upstream review and merge (2026-12-18) -- superseded by the section above

Local toolchain: `source/XRC/` (fork based on upstream `7e66d6e`, with local changes and
the prebuilt `source/XRC/xrc`). Upstream: `ps4star/XRC` cloned to
`XRC-upstream`.

## Local fork differences from upstream 7e66d6e

Only these files carried local fork changes (verified against `git show 7e66d6e:<file>`):

- `include/xrc.h`: optional `XRC_MAP32` guest-address mapping for the native32 bring-up;
  32-bit Windows/Wine TLS fallback; **64-bit atomic `XIc` inline-cache word** (target +
  function published together, different from upstream's two-field cache) and pointer
  casts.
- `src/config.odin`: `x87_slot ADDR TAKES GIVES` import-slot ABI declarations.
- `src/xrc_fp.odin`: `x87_slot` lookup for indirect absolute calls (igMath float ABI),
  subset search over guessed x87 calls, and x87 failure-depth diagnostics.
- `src/xrc_stack.odin`: `XRC_STACK_SPEC=1` / `XRC_STACK_SPEC_LIMIT` indirect-call stack
  speculation mode.
- `source/XRC/xrc` binary.

## Upstream commits since 7e66d6e

| Commit | Content | Merge verdict |
|---|---|---|
| `39ad2c5` | Per-call xmm sync masks (`XRC_XMASK`, `xmm_free.txt` mask lists); `rep movs/stos` forwards as block `memmove`/`memset`; dword copy runs (`src/xrc_copy.odin`); x87 IAT CRT import effects; stack audit notes | **Selectively merged** (see below) |
| `2a2967a` | FF13-2 overrides/data only (AlbaRecomp ports, zlib, etc.) | Not relevant to MAD2; skipped |
| `b7e7a70` | Frame-slot forwarding, PowerPC (Xbox 360) front end, LR overrides, removes `xrc_ir.odin`, adds `xrc_fwd.odin`/PPC files and large override changes | **Not merged**: massive refactor, conflicts with the fork's `xrc_ir` path and local ABI/stack/x87 changes; requires full retranslation and regression testing |
| `e00b0b2..ef19e66` | XRC_GDSE dead frame-store / forwarding / `ret n` / PPC codegen optimizations (7 commits) | **Not merged**: built on `b7e7a70`'s new frame-forwarding IR; not separable without that refactor |

## What was merged

From `39ad2c5`:

- **Copy runs / block copies**:
  - added `src/xrc_copy.odin` (runs of `mov r,[s+k]; mov [d+k],r` → one 4n-byte copy
    with overlap-safe fallback; `XRC_NO_COPYRUN=1` off),
  - merged the `xrc.odin` hooks (`x_copy_run`/`x_copy_emit`/`copy_skip`) and the
    `x_rep` `rep movs`/`rep stos` forward block path,
  - added `XRC_COPYN` and `xrc_copy_dw` helpers to `include/xrc.h` (`XRC_COPYN` is
    `__builtin_memmove` in the direct-memory build, a dword loop under `XRC_MAP32`).
- **Per-call xmm sync masks**:
  - added `src/xrc_xmask.odin` and merged the `xrc.odin` mask plumbing
    (`x_xm_scan`/`x_xm_close`/`x_page_xm_flush`, `XRC_XMASK`, `XRC_XMASK_ABI`),
  - added the `XRC_XOUTM_`/`XRC_XINM_`/`XCALLM*S`/`XCALLMA` macros to the fork's
    `include/xrc.h` portable branch (kept the fork's atomic direct-call cache and
    `XRC_MAP32` macros rather than taking upstream's unrelated header deletions).
- **Stack audit**: upstream `.Fail` computed-jump marking (`arg = 1`) and audit message
  merged into `src/xrc_stack.odin` alongside the fork's `XRC_STACK_SPEC`.
- **x87 CRT IAT effects**: added `x87_import_effect` and `imp_crt` handling to
  `src/xrc_fp.odin`; combined with the fork's existing `x87_slot` lookup (a declared
  `x87_slot` wins, otherwise MSVCR `msvcr*!name` import slots are modeled).

## Build / verification

- Built `source/XRC/xrc` with `odin-nightly-patched/odin` via
  `source/XRC/build.sh` (old binary backed up during the merge at
  `xrc-old`).
- Translated `input/recomp/AWL.dll` with `source/maps/ghidra-merged-demo/AWL` to
  `xrc_awl`: **1756/1756 functions ok**, 4 pages written; xmask report
  `1756 functions, 170 touch no xmm register, 1577 unknown`; copy-run and mask macros
  emitted (`xrc_copy_dw`/`XRC_COPYN`, `XCALLMDKS` with masks).
- Compiled all 4 generated AWL pages with `clang-23 -m32` against the merged
  `source/XRC/include/xrc.h` and the native32 include dirs: **all compile cleanly**.
- The generated runtime pages in `source/gen`/`source/gen-retail` and the installed
  `bin/mad2-retail` were **not** regenerated with the new translator in this pass; the
  improvements are dormant until a retranslate/rebuild. `examples/linux-i386` still uses
  the old two-field `XIc` layout (pre-existing fork/example mismatch, not changed here).

## Recommendation

- Keep the local fork and port isolated codegen/analysis fixes like `39ad2c5`; do not
  wholesale-merge `b7e7a70` or later GDSE commits unless there is time to retranslate
  all modules, rebuild the runtime, and re-verify the game. The next useful step for
  performance is a full retranslation with the merged translator, then A/B runtime tests
  (with `XRC_NO_COPYRUN=1` and `XRC_XMASK=0` as controls).

## Keep when merging: second round (2026-12-24, night)
`include/xrc.h`, all under `MAD2_NATIVE32`; what each brought is in PERFORMANCE-NOTES.md:
- `XEA_T` is `u32`. It was 64 bits wide in the 32-bit program: twice the registers and carries for every guest stack address.
- `XRC_CC` is `regparm(3)` on i386: the context and the arguments travel in registers. **A runtime function that is called as an `XFn` must be `XRC_CC` as well** (`mad2_fast_*`, `mad2_dq_*`);
  clang finds a forgotten one with `-Wincompatible-function-pointer-types`.
- `XCALL` tells the compiler that the remembered target is the likely one.
After translating, `launcher/bind.go` turns the calls between the libraries into direct ones (BUILDING.md, step 2). A change of the `XCALL*` macros' text must be followed there (`reSite`, `reRA`, `reCall`).

## Keep when merging: no GIL check at call sites (2026-12-24)
`include/xrc.h`: with `MAD2_NATIVE32` the macros `XRC_PREEMPT`, `XRC_PREEMPT_D`, `XRC_INL_PREEMPT` and `XRC_SPIN_YIELD` are empty. `xrc_gil_waiters` is never set in
this runtime, but the test stood at every call site of the game: without it the program is 13 % smaller (text 50.2 -> 43.7 MB) and compiles in less time. Upstream needs them, so a merge brings them back:
put the `#ifdef MAD2_NATIVE32` around them again. (If a real GIL is ever wanted here, take the `#ifdef` out.)
