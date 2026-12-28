# KTP-ReAPI Changelog

This changelog includes both KTP fork changes and upstream ReAPI history.

---

## KTP Fork Releases

### [Unreleased] — `5.29.0.371-ktp`

**Changed**
- **A hook call whose handler changed the map no longer reaches the original function.**
  `.370` stopped the handler loops in that case but still ran the original, so a
  `changelevel` hook whose handler flushed a queued `changelevel` went on to queue the old
  one on the map that had just loaded, from strings owned by the old map. A void call is
  now skipped. A call that returns a value is skipped only when a handler has set one;
  otherwise it runs as before, because the caller needs a value. Calls during which no
  handler changed the map are unaffected.

**Fixed**
- **`rh_get_mapname(MNT_TRUE)` and `rh_reset_mapname` in `plugin_precache` no longer use the
  previous map's name.** The saved name is taken at activation, which comes later. Without
  an override the first now returns the engine's current name and the second does nothing.

### [5.29.0.370-ktp] - 2026-12-09 — `dda211ad96bb5271f74de67352d9af1a`

**Fixed**
- **A map change run from inside a hook handler no longer walks the next map's
  handlers.** If a handler flushes the command buffer (`server_exec()`) while a
  `changelevel` is queued, the whole map change, including the hook clear and the new
  map's registrations, runs inside that handler. The pre and post loops then carried on
  over lists that had been freed and refilled: the next map's handlers ran with this
  call's arguments, or freed handlers were read when the new list was shorter. Both
  loops now stop as soon as the clear generation moves, and the post loop is skipped if
  it moved at any point in the call, not only inside the original. The handler's own
  return still counts, so `HC_SUPERCEDE` from the handler that changed the map still
  skips the original. Not shown to occur on the fleet: in the normal halftime flow the
  buffer holds no second `changelevel` when KTPMatchHandler flushes it.
- **`rh_set_mapname` called from `plugin_precache` no longer makes the fake name the
  true one.** Extension mode captured the true name at activation, which runs after
  `plugin_precache`, so it copied the fake: `rh_get_mapname(MNT_TRUE)` returned it and
  the next `restart` tried to load a map that does not exist. `rh_set_mapname` now takes
  the true name from `sv.name` before overwriting it, and activation leaves it alone
  while an override is in place. The stored name is now 64 bytes like `sv.name`, so a
  real name longer than 31 characters restores whole. No fleet plugin calls it.
- **`engset_view` no longer crashes when the ReHLDS handshake failed.** The module stays
  loaded in that state, but the engine function table pointer was set only after the
  ReHLDS check, so `engset_view`, which is registered either way, read through a null
  pointer and took the server down. It is now set first; it does not depend on ReHLDS.

**Added**
- **`tests/hookchain_clear_test.cpp`**, a host-side test that runs the real dispatch
  loops from `hook_callback.h` against stub handler lists, and
  **`tests/mapname_test.cpp`** for the map-name bookkeeping, now in `mapname.h`. The CI
  Linux job builds and runs both.
- **CI also diffs `rehlds_interfaces.h` against KTP-ReHLDS.** It carries the `IGameClient`
  and `IRehldsServer*` vtables, and only `rehlds_api.h` was checked. The copy here was
  behind and is synced.

**Documented**
- **When hookchain handlers have to be registered.** Registrations are cleared at every map
  change, so load-time hooks go in `plugin_precache`; `reapi_engine_const.inc` says so.

### [5.29.0.369-ktp] - 2026-12-02 — `3e40532ad30891ea74caf4d0c2aad685`

**Changed**
- **A refused ReHLDS handshake is now loud.** The module still loads, but prints
  `[ReAPI] FATAL: engine API mismatch` to the server console (and the AMXX log) on every
  map, so the wave verify can grep for it. Plugins check with the existing `is_rehlds()`.
- **Post handlers on `RH_Host_Changelevel_f` no longer run after a map change that went
  through.** The whole change, including the hook clear and the new map's `plugin_init`,
  happens inside the hook's original call, so the post list held the new map's handlers and
  they ran with the old map's arguments. Any hookchain call whose handlers were cleared
  during its original now skips its post loop. No fleet plugin registers a post handler
  there. `RH_SV_ActivateServer` is unaffected: KTPAMXX's own activation hook is outermost
  and reloads plugins after reapi's chain returns.
- **`SV_UpdatePausedHUD` now calls `chain->callNext()`**, so an engine-side subscriber
  registered after reapi is no longer skipped. One indirect call per paused frame.

**Fixed**
- **`rh_set_mapname` is undone at the next map change, restart or reload.** The restore
  was Metamod-only (`ResetGlobalState`); extension mode now does it from an
  `SV_InactivateClients` hook, so `restart` no longer tries to load the fake name. No fleet
  plugin calls it.
- **Extension-mode shutdown undoes the VTC and ReGameDLL registrations** the Metamod
  detach path already removed. Inert on DoD, which has neither.

**Corrected** (2026-12-03, docs only, no binary change)
- **The `.367` and `.369` entries describe a call point that no longer exists.** Both
  reason from `modules_callPluginsUnloading()` running inside `KTPAMX_ReloadPlugins()`,
  after `SV_ActivateServer`'s `callNext()`. Since KTPAMXX #202 it runs at deactivation, in
  `SV_InactivateClients_RH` after that chain's `callNext()`, before the next map's
  `plugin_precache`. So `AMXX_PluginsUnloading()` now runs while the old map is torn down
  and before anything of the new map is published. Above, the `.369` post-skip
  conclusion still holds (the clear still happens inside `RH_Host_Changelevel_f`'s
  original), but the clear is no longer part of activation, and `RH_SV_ActivateServer`
  handlers are now registered in `plugin_precache` or not at all for that map: the list
  is empty at activation and a `plugin_init` registration is cleared before the next one.
- **`api_cfg.ServerDeactivate()` stays unported, for a new reason.** The `.367` reason
  (nulling `g_pGameRules` would strand the new map's pointer) was a property of the old
  call point and is void: at deactivation nulling it would be safe. It is left out
  because it does nothing on this platform. `CAPI_Config::ServerDeactivate()` only acts
  when the ReGameDLL API is present, and DoD has no ReGameDLL, so the call is inert and
  porting it would change the fleet md5 for no behaviour. Port it if this module ever
  runs on a ReGameDLL game. `g_pEdicts = nullptr` stays out for a reason that still
  holds: extension mode republishes it only at activation, so natives called from
  `plugin_precache` would index from null.

### [5.29.0.368-ktp] - 2026-08-26

**Changed**
- **`REHLDS_API_VERSION_MINOR` 15 → 16, mirroring KTP-ReHLDS.** The fork's
  `IRehldsHookchains` carries 69 pure virtuals against upstream's 56 —
  `SV_UpdatePausedHUD` **inserted at slot 42**, 12 more appended — while minor sat at
  upstream's 15 in both copies. The handshake asserted a compatibility the layout does
  not have.

  Nothing here is symbol resolution: consumers call `vtable[N]` with `N` baked in at
  compile time, and the sole dynamic lookup (`VREHLDS_HLDS_API_VERSION001`) succeeds
  either way. A mismatched pairing is a **silent wrong-virtual-call**, and the one guard
  — `minorVersion < REHLDS_API_VERSION_MINOR`, `mod_rehlds_api.cpp:68` — is
  one-directional, firing only when the *engine* is behind.

  So this bump buys exactly one thing: a reapi built at 16 now **refuses the ReHLDS
  handshake** on an engine still at 15, instead of corrupting silently. The module still
  loads, with every `rh_*` native and ReHLDS hook disabled (corrected in `.369`, which also
  makes the refusal loud). The reverse (engine 16, reapi 15)
  still loads silently, which is why **the sanctioned activation order is modules-first.**

  ⚠️ **This changes the binary** — unlike the build/CI work below, the constant is
  compiled into the guard. `.368` must be rebuilt and cannot reuse `.367`'s artifact.

  ⚠️ **The queued `.367` (`ea5f1801a98650f1c7e20a4636b39685`) is NOT invalidated.** It
  embeds `minor < 15` and the unchanged 69-entry layout, so it passes against the live
  engine (reports 15) *and* against an engine at 16, and no virtual moved. It may still
  ship on its own schedule. What it does not get is the new guard — it will keep loading
  against any engine ≥ 15 regardless of later vtable edits. That protection begins only
  with `.368`.

  ⚠️ **`.368` may not ship alone.** Engine + KTPAMXX core + reapi + DODX stage together
  and swap at one nightly restart; a reapi-only wave onto the 15 engine now loads with
  ReHLDS natives and hooks disabled, so `rh_set_server_pause` does nothing and `.tech`
  stops pausing.

Below this line: build and CI only — **no version bump and no new binary.** `reapi_ktp_i386.so` rebuilds
to `ea5f1801a98650f1c7e20a4636b39685`, byte-identical to the `.366`+`.367` artifact, which
is the point: none of this reaches the shipped module. ReAPI builds are deterministic, so
that md5 is a real check rather than a claim.

**Fixed**
- **The Windows build has been broken since 2025-12-03 and nothing noticed.** The MSVC
  project never listed `extension_mode.cpp`. `CMakeLists.txt` picked the file up when
  extension mode landed; the `.vcxproj` was never updated. The last successful Windows build
  predates that commit.
  ⚠️ **The missing-symbol failure is inferred, not observed** — the only Windows build ever
  run on this fork died at *compile*, on `engine_api.cpp`, and never reached the linker. What
  would actually go unresolved, checked call site by call site: `g_bExtensionMode`
  (`amxxmodule.cpp`), `g_pengfuncsTable` (`natives_common.cpp`, `natives_misc.cpp`, and every
  `EMESSAGE_BEGIN`/`EWRITE_*` inline in `reapi_utils.h`), `g_nExtRequestId` via
  `MAKE_REQUESTID` (`queryfile_handler.cpp`), `ExtensionMode_Init` (`main.cpp`),
  `ExtensionMode_Shutdown` (`amxxmodule.cpp`), `ExtensionMode_GetGameInfo`
  (`mod_regamedll_api.cpp`) and `ExtensionMode_MDLL_Spawn`/`_Touch` (`reapi_utils.cpp`).
  **Not** `g_pFunctionTable` — every use of it is Metamod-guarded and `reapi_utils.h` only
  declares it `extern`, so its definition here is belt-and-braces. **Not** the two
  `ExtHook_*` callbacks either: nothing outside `extension_mode.cpp` names them. **And not
  `ExtensionMode_GetUserMsgID`**, which this list carried until the comment sweep below went
  looking for its call site: the only one is `main.cpp:88`, inside `#ifndef
  REAPI_NO_METAMOD`, and the `.vcxproj` neither defines nor `/U`-undefines that macro — so
  the block is preprocessed out on MSVC exactly as it is on Linux, and the symbol is never
  referenced anywhere.
  Two more Windows-only breakages sat behind it, invisible until the project compiles the
  right set of files: `engine_api.cpp` is in the `.vcxproj` but not in `CMakeLists.txt`, and
  it needs `ENGINE_INTERFACE_VERSION`, which only reaches a TU through `meta_api.h` — a
  header `precompiled.h` stops including under `REAPI_NO_METAMOD`. And `reapi.def` still
  exports `GiveFnptrsToDll`, which `h_export.cpp` no longer defines, which is an unresolved
  external at link. `engine_api.cpp` is now guarded whole, the way `meta_api.cpp`,
  `dllapi.cpp` and `h_export.cpp` already are, rather than dropped from the project — the
  point of that pattern is that upstream still merges.
  ⚠️ **Unverified on Windows.** There is no Visual Studio on the machine this was written
  on. The fix is derived from the CI compiler output and the symbol sets, not observed. The
  new CI job is what will prove it.
- **Upstream's `build.yml` could still be reached on this fork, and failed when it was.** It
  exists to sign and publish upstream's releases, so it needs GPG and PFX secrets and a
  `master` branch the fork does not have. `push` was already scoped to `master`;
  `pull_request` was not, so the first PR opened here would have gone red on both jobs, and
  `release`/`workflow_dispatch` reach it regardless of branch — a manual dispatch is exactly
  how the one red run on this fork happened. Filtered `pull_request` to `master` and gated
  all three jobs on `github.repository != 'afraznein/KTP-ReAPI'`, which is what actually
  makes it inert whatever the trigger. Its Linux job also still moved and glibc-tested
  `reapi_amxx_i386.so`, a name the KTP CMake rename retired; corrected in place rather than
  left as a path that cannot exist.

**Added**
- **A Windows compile gate**, `build-windows` in `ktp-ci.yml`. The MSVC project and
  `CMakeLists.txt` carry independent source lists and there is no mechanism keeping them in
  step, so only a Windows compile catches a file added to one and not the other. Compile
  gate only; nothing here ships a `.dll`.

**Corrected**
- **The extension-mode user-message comments described a path that does not exist.**
  `ExtHook_SV_ActivateServer` claimed the `rg_*` natives "will get them on-demand if
  needed"; there is no on-demand lookup anywhere. `gmsg*` stay 0 in extension mode because
  their only setter is the Metamod-guarded `ServerActivate_Post`, and
  `ExtensionMode_GetUserMsgID`/`GetUserMsgName` return failure sentinels and have no live
  call site — the only `GET_USER_MSG_ID` use is itself inside `#ifndef REAPI_NO_METAMOD`.
  Inert on DoD, where every consumer sits in `Misc_Natives_RG` and is stubbed out without
  ReGameDLL; on a CS extension-mode deployment `rg_send_audio` would `EMESSAGE_BEGIN` with
  message id 0, which `PF_MessageBegin_I` answers with a fatal `Sys_Error` — process down,
  not a console error. The comments now say that, and point at capturing `PF_RegUserMsg_I` as
  the fix if it is ever wanted. The dead `extern int
  gmsgSendAudio, …` in `extension_mode.cpp` — unused in that translation unit — went with
  them. **Comments and one unused declaration only; codegen is untouched, so
  `ea5f1801a98650f1c7e20a4636b39685` still stands.**
- **`.gitignore`'s `*.sh`, `*.bat` and `*.ps1` matched the build tooling itself** —
  `build.sh`, `build_linux.sh`, `appversion.sh`, `glibc_test.sh`, `appversion.bat`,
  `PostBuild.bat`. All are in the repo, but only because they were force-added; nothing
  structural held them there and the next one added would have disappeared from `git add -A`
  without a word. Replaced with the personal wrappers named by path. Nothing in the tree
  today changes state — the new patterns are a strict subset, so nothing is newly hidden and
  nothing currently present is newly exposed — but the point of the change is that it
  narrows what gets caught *in future*. ⚠️ **That cuts both ways in a public repo:** an
  ad-hoc `deploy.sh` carrying fleet credentials used to be swallowed by `*.sh` and is now one
  `git add -A` from being committed. Nothing here needs such a script; if one ever does, give
  it its own ignore line before writing it.
- **"CMake's `appversion` target never runs" is wrong**, and it had been repeated into a
  code comment in `meta_api.cpp`. `add_custom_target(appversion DEPENDS COMMAND …)` does run
  the script: CI regenerates `appversion.h` on every clean build. What actually freezes the
  header is `appversion.sh` using `$APPVERSION_FILE` unquoted in its output redirects, so a
  checkout path containing a space is split apart — and the script still exits 0. Left as
  found rather than patched, since it is upstream code and the version of record is the
  `.so` md5 either way. The real reason `APP_VERSION` cannot back `Plugin_info.version`
  is simpler and unchanged: it is generated from the commit count and reads `-dev`, never
  the release tag.

### [5.29.0.367-ktp] - 2026-08-09

**Fixed**
- **Entity callbacks survived a map change holding dangling entity pointers.**
  `AMXX_PluginsUnloading()` cleared the three hook managers but never ran
  `EntityCallbackDispatcher::DeleteAllCallbacks()`, which the Metamod-only
  `ServerDeactivate_Post()` does. `EntityCallback::m_pEntity` is a raw `CBaseEntity*`,
  and map teardown releases entity private data via ReHLDS's `SV_ClearEntities()`, which
  calls `ReleaseEntityDLLFields()` **directly and never through `ED_Free`** — so
  `ExtHook_ED_Free()`, the only thing that prunes per-entity callbacks, does not fire
  during teardown. Every surviving entry then held a dangling pointer, and dispatch
  matches on raw pointer equality, so a next-map entity recycled onto the same address
  would run the previous map's callback. Dormant on the fleet today — no shipped `.sma`
  uses the `SetThink`/`SetTouch` natives — so this is a latent defect, not an observed one.
  ⚠️ **Three things `ServerDeactivate_Post()` also does are deliberately NOT ported.**
  `g_pEdicts = nullptr` and `api_cfg.ServerDeactivate()` (which nulls `g_pGameRules`) are
  both *republish-then-null* hazards here, not omissions: KTPAMXX runs
  `KTPAMX_ReloadPlugins()` → `modules_callPluginsUnloading()` **after**
  `SV_ActivateServer`'s `callNext()`, so by the time this function runs the new map's
  state is already published and nulling it would strand the pointer for the whole map.
  `api_cfg.ServerDeactivate()` is a no-op on this fleet only because DoD exports no
  ReGameDLL API — correct by configuration, not by design, which is exactly why it is
  left out rather than carried. The `g_pFunctionTable->pfnSpawn` restore is excluded
  because `g_pFunctionTable` is null outside Metamod and the store would segfault.
  📌 **So RA-04's `ServerDeactivate()` half is declined with cause, not deferred** — porting
  it as filed would have introduced a bug on any ReGameDLL platform.
- **`Plugin_info.version` was seven releases stale** — hardcoded `5.25.0.0-ktp`, which is
  the string AMXX reports for this module, so every `amxx modules` listing on the fleet has
  named a version last shipped 2025-12-03. It cannot be sourced from `APP_VERSION`:
  CMake's `appversion` custom target is written `DEPENDS COMMAND …`, which makes the script
  a dependency rather than a command, so it never runs and `appversion.h` has been frozen at
  `5.29.0.360-dev+m` / commit `ed8c2d4` since 2025-11-28. Bumped by hand with a comment
  saying it must be bumped by hand.

**Corrected**
- **The `5.29.0.366-ktp` entry below overclaimed.** It was filed as fixing both RA-03 and
  RA-04; the commit is 12 insertions in one file, all inside `AMXX_Detach`, which is the
  *process*-teardown leg only. RA-04's per-map leg — the `AMXX_PluginsUnloading()` omission —
  was untouched and stayed open until this release. The `.366` heading is left as shipped
  and corrected here rather than rewritten, since it is the version the record has to match.

### [5.29.0.366-ktp] - 2026-08-07

⚠️ **This entry overclaimed — see the `5.29.0.367-ktp` correction above.** It closed the
process-teardown leg (`AMXX_Detach`) only; the per-map leg remained open.

**Fixed**
- **Extension-mode teardown never ran (RA-03).** `ExtensionMode_Shutdown()` and
  `ExtensionMode_UnregisterHooks()` existed but were called from nowhere. Under
  Metamod, `Meta_Detach` owns teardown; in extension mode nothing did, so ReAPI's
  `SV_ActivateServer` and `ED_Free` hooks outlived the module and only ReHLDS
  `.928`'s `ClearAllHooks` backstop kept that from biting. `AMXX_Detach` now calls
  `ExtensionMode_Shutdown()`, guarded by `g_bExtensionMode`. ⚠️ **That guard is decorative, not a
  safety property:** the symbol is initialised `true` and assigned nowhere, and `REAPI_NO_METAMOD`
  is hardcoded — this fork is always extension mode. Kept as documentation of intent; do not read
  it as protecting a Metamod path that cannot exist here. Note this would have been dead code before KTPAMXX 2.7.21 — extension
  mode only began reaching `AMXX_Detach` then, which is presumably why it was left
  empty. Wired rather than deleted: relying on a backstop in a different repo is
  the arrangement that produced the chi1 shutdown segfault.

**Build**
- `build_linux.sh` no longer reports success on a failed compile. Upstream `build.sh`
  exits 0 regardless of the compile result, so a broken build previously printed
  "BUILD COMPLETE!" and staged nothing. Staging now requires a `reapi_ktp_i386.so`
  newer than the run that produced it, which also catches a stale artifact left in
  `build/`. Upstream `build.sh` is deliberately not patched (merge-ability).

**Documentation**
- **Corrected the 5.29.0.364 compiler-flag entry**, which documented
  `-march=native -mtune=native` — reverted the same day by `43de01b` and never
  deployed as written. Left the history intact with a correction note, since an
  operator "restoring" those flags ships an illegal-instruction binary to Denver.
- **Version Information block was three releases stale** (`5.29.0.362-ktp` in a
  README whose own header said `.365`). Also restated "Based on ReAPI 5.26+", which
  nothing in the repo supported.
- **KTPAMXX floor raised 2.6.9 → 2.6.10** in both places it appears. 2.6.10 is the
  first version that calls `modules_callPluginsUnloading()`; below it this module's
  `AMXX_PluginsUnloading()` export is never invoked and hookchains accumulate across
  map changes — the exact bug 5.29.0.363 shipped to fix.
- **Documented two plugin-facing contracts the README never stated:** hookchain
  registrations are cleared on every map change in extension mode (register in
  `plugin_init`, never cache a handle across maps — a real divergence from
  Metamod-mode ReAPI), and `RegisterHookChain` returns `INVALID_HOOKCHAIN` on
  failure rather than aborting the caller (5.29.0.365). The usage example ignored
  the return value, which is precisely the case that release made detectable.
- **"Changes from Upstream" file table listed paths that don't exist** — the `src/…`
  rows are all under `reapi/src/`. The table had been mixing two path conventions.
- **Extension mode is not a toggle.** The README called `REAPI_NO_METAMOD` a
  "compile flag"; it is an unconditional `#define`, no CMake option gates it, and
  every build of this fork is extension mode. Also reworded the comparison table's
  "Backward compatible: Yes", which read as deployment compatibility and contradicted
  the README's own (correct) "NOT compatible with Metamod" line.
- **Include-authority statement flipped** to match the working practice recorded in
  the 5.29.0.365 entry: includes are mastered here and mirrored into
  `KTPAMXX/plugins/include/` on release. (No drift today — the two copies are
  byte-identical.)
- `modules.ini` snippet now shows the bare `reapi` the deployed config actually uses.
- `CLAUDE.md`: engine funcs come from `g_amxxapi.GetEngineFuncs()`, not
  `MF_GetEngineFuncs()`.

---

### [`5.29.0.365-ktp`] - 2026-07

> Deploy note: the binary's embedded appversion banner lags (the version-stamping script fails on spaced paths and leaves a stale `appversion.h`) — verify deployments by .so md5, never by banner. Failure logs name the registering plugin.

**Native-table OOB fix + checkable RegisterHookChain failures**

#### Fixed
- `Natives_Checks[]` was missing its `{ nullptr, nullptr }` terminator — KTPAMXX's native-bind walker iterates until a null sentinel, so every native bind read past the end of the array

#### Changed
- `RegisterHookChain` failures now log to the AMXX log and return `INVALID_HOOKCHAIN` (0) instead of raising a native error that aborted the calling public — plugin-side guards on the returned handle (e.g. KTPMatchHandler's `HOOK_REGISTER_FAILED` branches) are now reachable
- `reapi.inc` `RegisterHookChain` doc + gamedll/rechecker dead-surface banners updated to the checkable-failure contract (direct natives on dead surfaces still abort). **Dual-copy rule: mirror into KTPAMXX `plugins/include` when this ships**

#### Documentation
- `SV_UpdatePausedHUD`'s original-function anchor now carries a comment stating it never calls `callNext` — harmless while reapi is the sole subscriber of the no-op engine anchor, but a second engine-side subscriber registered after reapi would be silently dropped

---

### [`5.29.0.364-ktp`] - 2026-04

**Compiler optimizations**

#### Changed
- `-march=native -mtune=native` replaces `-mtune=generic -msse3` — enables SSE4.2, AVX, BMI instructions on server hardware.
  > **Reverted the same day** by `43de01b` and never fleet-deployed as written. The tree
  > builds `-march=ivybridge -mtune=haswell` (`reapi/CMakeLists.txt:71`). `native` targets
  > the *build host*, which is Haswell (E3-1271 v3); Denver is Ivy Bridge (E3-1240 v2) and
  > gets an illegal-instruction binary. **The baseline must be the oldest CPU in the fleet.**
  > Do not "restore" the flags as first written above.
- `-flto` (link-time optimization) — enables cross-translation-unit inlining for hook callback paths
- `-fno-math-errno` — eliminates redundant errno stores after math calls

---

### [`5.29.0.363-ktp`] - 2026-02

**Extension Mode: Hookchain Cleanup on Map Change**

#### Added
- `AMXX_PluginsUnloading()` now clears all hookchain plugin callbacks (`g_hookManager.Clear()`, `g_messageHookManager.Clear()`, `g_queryFileManager.Clear()`)
  - Hookchain pre/post vectors are 100% plugin-owned (registered via `RegisterHookChain` native)
  - Without cleanup, hooks accumulate on each map change in extension mode, firing N times after N map changes
  - Plugins re-register during the upcoming `plugin_init`
  - Engine-level hookchains are unregistered and re-registered on first `RegisterHookChain` call per hook

#### Purpose
In KTPAMXX extension mode, `plugin_init` fires on every map change without clearing subsystem registrations. ReAPI hookchain vectors grew unbounded, causing hooks to fire multiple times per event. This fix works in conjunction with KTPAMXX 2.6.10's `modules_callPluginsUnloading()` call before `plugin_init`.

---

### [`5.29.0.362-ktp`] - 2026-01

**New KTP-ReHLDS Hooks: Map Change Interception**

#### Added
- `RH_PF_changelevel_I` hook for intercepting game DLL pfnChangeLevel calls
  - Parameters: `s1` (map name), `s2` (landmark/startspot)
  - Enables plugins to intercept map changes triggered by game logic
- `RH_Host_Changelevel_f` hook for intercepting console changelevel commands
  - Parameters: `map` (target map), `startspot` (landmark, usually empty)
  - Enables plugins to intercept `server_cmd("changelevel ...")` calls
  - Used by KTPMatchHandler for OT continuation and match state persistence

#### Purpose
These hooks enable KTPMatchHandler to intercept map changes during match flow, allowing proper handling of overtime (staying on same map) and match state persistence across map changes.

---

### [`5.29.0.361-ktp`] - 2025-12-26

**New KTP-ReHLDS Hook: RH_SV_Rcon**

#### Added
- `RH_SV_Rcon` hook for RCON command audit logging
  - Called when an RCON command is received by the server
  - Parameters: `command` (string), `from_ip` (string), `is_valid` (bool)
  - Enables security logging of all RCON attempts with source IP
  - Used by KTPAdminAudit for comprehensive RCON audit trails

#### Purpose
This hook allows plugins to monitor and log all RCON commands, including failed authentication attempts, enabling security audit logging and intrusion detection.

---

### [`5.29.0.360-ktp`] - 2025-12-19

**Extension Mode: Additional ReHLDS Hook Headers**

#### Added
- 10 new ReHLDS hook typedefs to `rehlds_api.h` for extension mode support:
  - `PF_changelevel_I` - for server_changelevel forward
  - `PF_setmodel_I` - for entity model tracking
  - `SV_ClientUserInfoChanged` - for client_infochanged forward
  - `PF_RegUserMsg_I` - for capturing message IDs in extension mode
  - `SV_ClientCommand` - for client_command forward in extension mode
  - `SV_InactivateClients` - for plugin_end forward before map change
  - `AlertMessage` - for register_logevent in extension mode
  - `PF_TraceLine` - for DODX TraceLine_Post
  - `PF_SetClientKeyValue` - for DODX SetClientKeyValue
  - `SV_PlayerRunPreThink` - for DODX PlayerPreThink_Post
- Added hook registry entries to `IRehldsHookchains` interface

#### Purpose
These hooks enable KTP-ReAPI extension mode to properly intercept engine events that were previously only available through Metamod, supporting both core AMXX functionality and DODX plugin compatibility.

---

### [`5.25.0.0-ktp`] - 2025-12-03

**Major: Extension Mode Implementation (No Metamod Required)**

#### Added
- `REAPI_NO_METAMOD` compile flag for Metamod-free operation
- `extension_mode.h/cpp` with Metamod macro stubs
- ReHLDS hookchain registration (SV_ActivateServer, ED_Free)
- AMXX module requests engine functions from KTPAMXX
- `build_linux.sh` for native Linux/WSL builds
- `build_linux_wsl.ps1` for WSL builds from Windows PowerShell
- `build_windows.bat` for Visual Studio builds

#### Changed
- All Metamod-specific code guarded with `#ifndef REAPI_NO_METAMOD`
- Updated `CMakeLists.txt` with extension mode source files

#### Requirements
- **KTPAMXX required** (not standard AMX Mod X)
- **KTP-ReHLDS required** for full functionality
- **Metamod NOT supported** in extension mode

---

### [`5.25.0.0-ktp-v1.0`] - 2025-11-16

**Initial KTP Fork**

#### Added
- `RH_SV_UpdatePausedHUD` hook support for real-time pause HUD updates
- KTP-ReHLDS 3.14 headers integration

#### Changed
- Upgraded to Visual Studio 2022 (v143 toolset)
- Comprehensive documentation for KTP competitive infrastructure

#### Compatibility
- Full backward compatibility with standard ReAPI plugins
- Graceful fallback when KTP-ReHLDS not present

---

## Upstream ReAPI Releases

## [`5.24.0.300`](https://github.com/rehlds/ReAPI/releases/tag/5.24.0.300) - 2023-12-12

> [!CAUTION]
> This version is compatible with [ReGameDLL](https://github.com/rehlds/ReGameDLL_CS/) version [5.26.0.668](https://github.com/rehlds/ReGameDLL_CS/releases/tag/5.26.0.668) and higher!
>
> `Older versions are not supported.`
>
> Update `only` with [ReGameDLL](https://github.com/rehlds/ReGameDLL_CS/).

### Added
* `API`:
  * Implemented `RG_CreateWeaponBox` hook by @dystopm in https://github.com/rehlds/ReAPI/pull/275
  * Implemented `RG_PM_LadderMove` hook by @ShadowsAdi in https://github.com/rehlds/ReAPI/pull/254
  * CSPlayer and CKnife additions + headers refactory by @dystopm in https://github.com/rehlds/ReAPI/pull/277
  * Added rg_set/get_global_iteminfo natives by @dystopm in https://github.com/rehlds/ReAPI/pull/279
  * Implement `RH_ExecuteServerStringCmd` hook by @ShadowsAdi in https://github.com/rehlds/ReAPI/pull/263
  * New `gamedll` hookchains by @dystopm in https://github.com/rehlds/ReAPI/pull/280
* Added ITEM_FLAG_NOFIREUNDERWATER to cssdk_const.inc by @fl0werD in https://github.com/rehlds/ReAPI/pull/267
* Added a new argument removeAmmo to the rg_remove_items_by_slot native by @Javekson in https://github.com/rehlds/ReAPI/pull/283
* Added  new trace flags to cssdk_const.inc by @justgo97 in https://github.com/rehlds/ReAPI/pull/278
* Added m_flEjectBrass description by @RauliTop in https://github.com/rehlds/ReAPI/pull/274
* `rg_give_defusekit()`: 
  * Added player team check by @Giferns in https://github.com/rehlds/ReAPI/pull/234
* Added GetBodygroup, SetBodygroup, GetSequenceInfo natives by @dystopm in https://github.com/rehlds/ReAPI/pull/294
* Implemented RH_SV_AllowPhysent hook by @justgo97 in https://github.com/rehlds/ReAPI/pull/265
* Implemented `rh_get_client_connect_time()` native by @FEDERICOMB96 in https://github.com/rehlds/ReAPI/pull/259
* Implemented CCSEntity members to export in AMXX headers by @dystopm in https://github.com/rehlds/ReAPI/pull/296

### Changed
* `API upgrade`: 15 new natives by @dystopm in https://github.com/rehlds/ReAPI/pull/297
  * rg_spawn_grenade: Spawns a grenade entity with specified parameters.
  * rg_create_weaponbox: Spawns a weaponbox entity with specified properties.
  * rg_remove_entity: Removes an entity using gamedll's UTIL_Remove function.
  * rg_decal_trace: Creates a decal in the world based on a traceresult.
  * rg_emit_texture_sound: Emits a sound based on a traceresult simulating a bullet hit.
  * rg_add_ammo_registry: Generates an ammo slot in the game's logic.
  * rg_weapon_deploy: Deploys a weapon attached to a player.
  * rg_weapon_reload: Reloads a weapon or a player's active weapon.
  * rg_weapon_shotgun_reload: Forces shotgun reload thinking on a weapon or a player's active weapon.
  * rg_weapon_send_animation: Sends a weapon animation to a player.
  * rg_weapon_kickback: Emits a recoil effect on a weapon's player.
  * rg_switch_best_weapon: Switches a player's current weapon to the best one on their inventory.
  * rg_disappear: Makes a player disappear from the world.
  * rg_set_observer_mode: Sets a player's current Observer mode.
  * rg_death_notice: Emits a death notice.
* Refactored `rg_remove_items_by_slot` and updated the return logic by @Javekson in https://github.com/rehlds/ReAPI/pull/288
* Updated the return logic of `rg_drop_item` and `rg_drop_items_by_slot` by @Javekson in https://github.com/rehlds/ReAPI/pull/289
* Headers update, rename `m_bHasSecondaryAttack`, `CSPlayer` member additions by @dystopm in https://github.com/rehlds/ReAPI/pull/293
* Improved include descriptions `rg_fire_bullets`, `rg_fire_buckshots` and `rg_fire_bullets3` by @RauliTop in https://github.com/rehlds/ReAPI/pull/245
* Improved description for `rg_get_weapon_info` by @Nord1cWarr1or in https://github.com/rehlds/ReAPI/pull/269

### Fixed
* Fixed `TimeBasedDamage enum` typo at cssdk_const.inc by @RauliTop in https://github.com/rehlds/ReAPI/pull/256
* Fixed error 029: invalid expression for IsRoundExpireEvent by @Javekson in https://github.com/rehlds/ReAPI/pull/286
* Fixed `rg_transfer_c4`: prevent C4 destruction on arg receiver = 0 by @Javekson in https://github.com/rehlds/ReAPI/pull/291
* Fixed GiveC4 hook callback return type by @dystopm in https://github.com/rehlds/ReAPI/pull/295

## New Contributors
* @justgo97 made their first contribution in https://github.com/rehlds/ReAPI/pull/265
* @RauliTop made their first contribution in https://github.com/rehlds/ReAPI/pull/245
* @Giferns made their first contribution in https://github.com/rehlds/ReAPI/pull/234
* @dystopm made their first contribution in https://github.com/rehlds/ReAPI/pull/275
* @Javekson made their first contribution in https://github.com/rehlds/ReAPI/pull/283

**Full Changelog**: [5.22.0.253...5.24.0.300](https://github.com/rehlds/ReAPI/compare/5.22.0.253...5.24.0.300)

## [`5.22.0.254`](https://github.com/rehlds/ReAPI/releases/tag/5.22.0.254) - 2022-09-19

### Added
* Implemented `RH_*_Precache_*`, `RH_SV_AddResource`, `RH_SV_ClientPrintf` & `RH_SV_CheckUserInfo` hooks by @ShadowsAdi in https://github.com/rehlds/ReAPI/pull/249

## New Contributors
* @ShadowsAdi made their first contribution in https://github.com/rehlds/ReAPI/pull/249

**Full Changelog**: [5.21.0.252...5.22.0.254](https://github.com/rehlds/ReAPI/compare/5.21.0.252...5.22.0.254)

## [`5.21.0.252`](https://github.com/rehlds/ReAPI/releases/tag/5.21.0.252) - 2022-02-04

### Added
* Added a new native `REU_GetAuthKey`
* Add `GitHub Action` for Remove old artifacts by @wopox1337 in https://github.com/rehlds/ReAPI/pull/230

### Changed
* Reverted "Add `GitHub Action` for Remove old artifacts" by @wopox1337 in https://github.com/rehlds/ReAPI/pull/231

### Fixed
* Fixed wrong native error description by @Nord1cWarr1or in https://github.com/rehlds/ReAPI/pull/236

**Full Changelog**: [5.21.0.248...5.21.0.252](https://github.com/rehlds/ReAPI/compare/5.21.0.248...5.21.0.252)

## [`5.21.0.248`](https://github.com/rehlds/ReAPI/releases/tag/5.21.0.248) - 2021-10-25

### Added
* Added `ClientConnected()` hook by @bionext03 in https://github.com/rehlds/ReAPI/pull/223
* Added `pr_dlls.h` & fix `GetEntityInit()` return type by @wopox1337 in https://github.com/rehlds/ReAPI/pull/228
* Implemented `GetEntityInit()` hook by @francoromaniello in https://github.com/rehlds/ReAPI/pull/215
* Implemented `SV_EmitPings()` hook by @francoromaniello in https://github.com/rehlds/ReAPI/pull/212
* Implemented `rh_get_net_from()` native by @francoromaniello in https://github.com/rehlds/ReAPI/pull/221
* Implemented `SV_ConnectClient()` hook by @francoromaniello in https://github.com/rehlds/ReAPI/pull/220
* Implemented `Con_Printf()` hook by @francoromaniello in https://github.com/rehlds/ReAPI/pull/222
* API members for new CVars `sv_enablebunnyhopping` and `sv_autobunnyhopping` by @aleeperezz16 in https://github.com/rehlds/ReAPI/pull/225
* cssdk_const.inc: Added `ScoreAttrib` constants by @Nord1cWarr1or in https://github.com/rehlds/ReAPI/pull/214
* API: Added hooks `ED_Alloc()` and `ED_Free()` by @DarthMan in https://github.com/rehlds/ReAPI/pull/227

## New Contributors
* @bionext03 made their first contribution in https://github.com/rehlds/ReAPI/pull/223
* @aleeperezz16 made their first contribution in https://github.com/rehlds/ReAPI/pull/225
* @DarthMan made their first contribution in https://github.com/rehlds/ReAPI/pull/227

**Full Changelog**: [5.20.0.236...5.21.0.248](https://github.com/rehlds/ReAPI/compare/5.20.0.236...5.21.0.248)

## [`5.20.0.236`](https://github.com/rehlds/ReAPI/releases/tag/5.20.0.236) - 2021-09-14

### Fixed
* `player.h`: fix `ForEachItem()` items iteration @wopox1337;
* `ReAPI_gamedll_const.inc`: fix: `m_rgbTimeBasedDamage` description @wopox1337;
* Fixed desc typo by @Vaqtincha in https://github.com/rehlds/ReAPI/pull/213
* Fixed desc typo in EntVars by @FEDERICOMB96 in https://github.com/rehlds/ReAPI/pull/216

**Full Changelog**: [5.20.0.231...5.20.0.236](https://github.com/rehlds/ReAPI/compare/5.20.0.231...5.20.0.236)

## [`5.20.0.231`](https://github.com/rehlds/ReAPI/releases/tag/5.20.0.231) - 2021-09-02

### Added
* Added defines for CBasePlayer members by @FEDERICOMB96 in https://github.com/rehlds/ReAPI/pull/195
* Implemented `CBaseEntity::Fire<Bullets[3]|Buckshots>` hooks. by @FEDERICOMB96 in https://github.com/rehlds/ReAPI/pull/202
* Implemented player `Pain`, `DeathSound` and `JoiningThink` hooks by @fl0werD in https://github.com/rehlds/ReAPI/pull/209
* Implemented  `RG_CBasePlayer_Observer_SetMode` hook by @Lopol2010 in https://github.com/rehlds/ReAPI/pull/208
* Implemented `RG_CBasePlayer_Observer_FindNextPlayer` hook  by @francoromaniello in https://github.com/rehlds/ReAPI/pull/210
* Added new natives `rg_spawn_head_gib` and `rg_spawn_random_gibs` by @FEDERICOMB96 in https://github.com/rehlds/ReAPI/pull/200
* Added new native: `rg_fire_buckshots` by @FEDERICOMB96 in https://github.com/rehlds/ReAPI/pull/204
* Added player zoom constants by @Nord1cWarr1or in https://github.com/rehlds/ReAPI/pull/190

### Fixed
* Fixed `rg_plant_bomb` by @francoromaniello in https://github.com/rehlds/ReAPI/pull/196
* Minor fixes by @Vaqtincha in https://github.com/rehlds/ReAPI/pull/193
  * fixed `rg_remove_items_by_slot()` c4 slot;
  * fixed `rg_remove_items_by_slot()` weapon hud;
  * added `RG_SpawnRandomGibs()` victim arg.
* Fixed `rg_round_end` WINSTATUS_NONE code by @francoromaniello in https://github.com/rehlds/ReAPI/pull/201
* Fixed conflict interfaces `vgui.dll` & `swds.dl`l (fix listenserver crash) by @Vaqtincha in https://github.com/rehlds/ReAPI/pull/206

## New Contributors
* @Lopol2010 made their first contribution in https://github.com/rehlds/ReAPI/pull/208

**Full Changelog**: [5.19.0.217...5.20.0.231](https://github.com/rehlds/ReAPI/compare/5.19.0.217...5.20.0.231)

## [`5.19.0.217`](https://github.com/rehlds/ReAPI/releases/tag/5.19.0.217) - 2021-06-14

### Changed
* hook_list.cpp: Reworked argument parser

### Fixed
* ReAPI_gamedll_const.inc: fixed AMXX compiler warning
* Fixed arg_amount not used in rg_get_user_ammo by @francoromaniello in https://github.com/rehlds/ReAPI/pull/192
* Fixed rg_round_end return type by @etojuice in https://github.com/rehlds/ReAPI/pull/194

## New Contributors
* @etojuice made their first contribution in https://github.com/rehlds/ReAPI/pull/194

**Full Changelog**: [5.19.0.211...5.19.0.217](https://github.com/rehlds/ReAPI/compare/5.19.0.211...5.19.0.217)

## [`5.19.0.211`](https://github.com/rehlds/ReAPI/releases/tag/5.19.0.211) - 2021-02-05

### Changed
* Removed unnecessary filters: `set_rebuy` fix tag mismatch

### Fixed
* Fixed `AMXX` include files

**Full Changelog**: [5.19.0.210...5.19.0.211](https://github.com/rehlds/ReAPI/compare/5.19.0.210...5.19.0.211)

## [`5.19.0.210`](https://github.com/rehlds/ReAPI/releases/tag/5.19.0.210) - 2021-01-04

### Added
* Added a new native "rg_plant_bomb" by @francoromaniello in https://github.com/rehlds/ReAPI/pull/178

### Fixed
* Fixed `get_ucmd`, `get_pmtrace` natives. https://github.com/rehlds/ReAPI/pull/182

**Full Changelog**: [5.18.0.205...5.19.0.210](https://github.com/rehlds/ReAPI/compare/5.18.0.205...5.19.0.210)

## [`5.18.0.205`](https://github.com/rehlds/ReAPI/releases/tag/5.18.0.205) - 2020-12-18

### Added
* CSSDK: 
  * Implemented DECLARE_CLASS_TYPES for all game classes

### Fixed
* set/get_member_s: fix missing check for members CCSPlayer/CCSPlayerWeapon

**Full Changelog**: [5.18.0.203...5.18.0.205](https://github.com/rehlds/ReAPI/compare/5.18.0.203...5.18.0.205)

## [`5.18.0.203`](https://github.com/rehlds/ReAPI/releases/tag/5.18.0.203) - 2020-12-17

### Changed
* API Interfaces:
  * make virtual functions pure to explicitly define tables of RTTI. GCC can't resolve them

### Fixed
* Fix load on Linux

**Full Changelog**: [5.18.0.202...5.18.0.203](https://github.com/rehlds/ReAPI/compare/5.18.0.202...5.18.0.203)

## [`5.18.0.202`](https://github.com/rehlds/ReAPI/releases/tag/5.18.0.202) - 2020-12-16

### Added
* Implemented g/set_member safe version

### Changed
* Enabled RTTI
* Adjusted version script

**Full Changelog**: [5.17.0.200...5.18.0.202](https://github.com/rehlds/ReAPI/compare/5.17.0.200...5.18.0.202)

## [`5.17.0.200`](https://github.com/rehlds/ReAPI/releases/tag/5.17.0.200) - 2020-12-01

### Added
* Implemented native to get the current hookchain handle in amxx callback by @afwn90cj93201nixr2e1re in https://github.com/rehlds/ReAPI/pull/173
* Added API check if is player can respawn by @fl0werD in https://github.com/rehlds/ReAPI/pull/174

**Full Changelog**: [5.16.0.198...5.17.0.200](https://github.com/rehlds/ReAPI/compare/5.16.0.198...5.17.0.200)

## [`5.16.0.198`](https://github.com/rehlds/ReAPI/releases/tag/5.16.0.198) - 2020-10-10

### Added
* Implemented IsReAPIHookOriginalWasCalled which determine whether original function was called or not by @afwn90cj93201nixr2e1re in https://github.com/rehlds/ReAPI/pull/172

**Full Changelog**: [5.15.0.197...5.16.0.198](https://github.com/rehlds/ReAPI/compare/5.15.0.197...5.16.0.198)

## [`5.15.0.197`](https://github.com/rehlds/ReAPI/releases/tag/5.15.0.197) - 2020-07-16

### Added
* Implemented members for knife weapon by @afwn90cj93201nixr2e1re in https://github.com/rehlds/ReAPI/pull/168

### Changed
* Some changes by @afwn90cj93201nixr2e1re in https://github.com/rehlds/ReAPI/pull/172

### Fixed
* Compile warn fix by @Vaqtincha in https://github.com/rehlds/ReAPI/pull/167

**Full Changelog**: [5.14.0.195...5.15.0.197](https://github.com/rehlds/ReAPI/compare/5.14.0.195...5.15.0.197)

## [`5.14.0.195`](https://github.com/rehlds/ReAPI/releases/tag/5.14.0.195) - 2020-05-27

### Added
* Implemented CGib by @fl0werD in https://github.com/rehlds/ReAPI/pull/164

### Changed
* backed compatibility

### Fixed
* new line fix

**Full Changelog**: [5.13.0.194...5.14.0.195](https://github.com/rehlds/ReAPI/compare/5.13.0.194...5.14.0.195)

## [`5.13.0.194`](https://github.com/rehlds/ReAPI/releases/tag/5.13.0.194) - 2020-05-14

### Added
* Added m_bCanShootOverride offset By @fl0werD in https://github.com/rehlds/ReAPI/pull/160

### Changed
* Updated SDK

### Fixed
* Fixed typo

**Full Changelog**: [5.12.0.192...5.13.0.194](https://github.com/rehlds/ReAPI/compare/5.12.0.192...5.13.0.194)

## [`5.12.0.192`](https://github.com/rehlds/ReAPI/releases/tag/5.12.0.192) - 2019-12-14

### Added
* Added API to set if player can hear another player by @fant1kua in https://github.com/rehlds/ReAPI/pull/158

**Full Changelog**: [5.11.0.191...5.12.0.192](https://github.com/rehlds/ReAPI/compare/5.11.0.191...5.12.0.192)

## [`5.11.0.191`](https://github.com/rehlds/ReAPI/releases/tag/5.11.0.191) - 2019-12-07

### Added
* added missed offsets by @fl0werD in https://github.com/rehlds/ReAPI/pull/156

**Full Changelog**: [5.11.0.190...5.11.0.191](https://github.com/rehlds/ReAPI/compare/5.11.0.190...5.11.0.191)

## [`5.11.0.190`](https://github.com/rehlds/ReAPI/releases/tag/5.11.0.190) - 2019-11-09

### Added
- Implemented RG_CBasePlayer_DropIdlePlayer hook by @d3m37r4 in [#148](https://github.com/rehlds/ReAPI/pull/148)

**Full Changelog**: [5.11.0.189...5.11.0.190](https://github.com/rehlds/ReAPI/compare/5.11.0.189...5.11.0.190)

## [`5.11.0.189`](https://github.com/rehlds/ReAPI/releases/tag/5.11.0.189) - 2019-10-30

### Added
- Implemented `RG_CBasePlayerWeapon_CanDeploy` & `CBasePlayerWeapon_DefaultDeploy` hooks by @fant1kua in [#150](https://github.com/rehlds/ReAPI/pull/150)
- Implemented `RG_CBasePlayerWeapon_DefaultReload` hook
- Implemented `RG_CBasePlayerWeapon_DefaultShotgunReload` hook

**Full Changelog**: [5.10.0.188...5.11.0.189](https://github.com/rehlds/ReAPI/compare/5.10.0.188...5.11.0.189)

## [`5.10.0.188`](https://github.com/rehlds/ReAPI/releases/tag/5.10.0.188) - 2019-09-06

### Changed
* Re-configured `publish.gradle`

**Full Changelog**: [5.10.0.187...5.10.0.188](https://github.com/rehlds/ReAPI/compare/5.10.0.187...5.10.0.188)

## [`5.10.0.187`](https://github.com/rehlds/ReAPI/releases/tag/5.10.0.187) - 2019-09-04

### Fixed
* Fixed `set_pmove`/`get_pmove` natives by @greymood09 in https://github.com/rehlds/ReAPI/issues/119

**Full Changelog**: [5.10.0.186...5.10.0.187](https://github.com/rehlds/ReAPI/compare/5.10.0.186...5.10.0.187)

## [`5.10.0.186`](https://github.com/rehlds/ReAPI/releases/tag/5.10.0.186) - 2019-08-30

### Added
* Implemented `RG_CBasePlayer_UseEmpty` hook by @fant1kua in https://github.com/rehlds/ReAPI/pull/140
* Added rg_initial`ize_player_counts native by @fant1kua in https://github.com/rehlds/ReAPI/pull/146
* Added native `rg_check_win_conditions` by @fant1kua in https://github.com/rehlds/ReAPI/pull/144
* Added `rg_restart_round` native by @fant1kua in https://github.com/rehlds/ReAPI/pull/145

### Fixed
* Fixed bug with change team if player is die #142 by @fant1kua in https://github.com/rehlds/ReAPI/pull/143

**Full Changelog**: [5.9.0.178...5.10.0.186](https://github.com/rehlds/ReAPI/compare/5.9.0.178...5.10.0.186)

## [`5.9.0.178`](https://github.com/rehlds/ReAPI/releases/tag/5.9.0.178) - 2019-08-02

### Changed
- Removed `debug` print 

**Full Changelog**: [5.9.0.177...5.9.0.178](https://github.com/rehlds/ReAPI/compare/5.9.0.177...5.9.0.178)

## [`5.9.0.177`](https://github.com/rehlds/ReAPI/releases/tag/5.9.0.177) - 2019-07-29

### Added
- Updated `ReAPI.inc` - added `ATYPE_BOOL` and `ATYPE_EVARS` types
- Added option flag `-static-libstdc++`
- Added native rh_client_drop by @d3m37r4 in https://github.com/rehlds/ReAPI/pull/135
- Added more information about error

### Fixed
- Fixed `SetHookChainArg` crash due to incorrect pointer to argument
  - `hookctx_t` gets the original function as the base address of the arguments, some compilers do UB and so for this reason `hookctx_t` has been reworked and now uses tuple.
- Fixed another crash due AMXX_Assert function.
- Fixed duplicate error and some another errors

**Full Changelog**: [5.9.0.171...5.9.0.177](https://github.com/rehlds/ReAPI/compare/5.9.0.171...5.9.0.177)

## [`5.9.0.171`](https://github.com/rehlds/ReAPI/releases/tag/5.9.0.171) - 2019-06-23

### Added
- `get_member_game`: support string

### Fixed
- `GCC` support and fixed warnings
- Fixes [#134](https://github.com/rehlds/ReAPI/issues/134) `rh_get_mapname` fixed incorrectly get length argument

### Changed
- Updated `README.md`

**Full Changelog**: [5.9.0.167...5.9.0.171](https://github.com/rehlds/ReAPI/compare/5.9.0.167...5.9.0.171)

## [`5.9.0.167`](https://github.com/rehlds/ReAPI/releases/tag/5.9.0.167) - 2019-06-06

### Added
- Implemented hook `CBasePlayer::HintMessageEx`.  Closes [#133](https://github.com/rehlds/ReAPI/issues/133)
  - Added native `rg_hint_message​`
  - Added news `CBasePlayer` members​
- Bump minor version `API​`

**Full Changelog**: [5.8.0.166...5.9.0.167](https://github.com/rehlds/ReAPI/compare/5.8.0.166...5.9.0.167)

## [`5.8.0.166`](https://github.com/rehlds/ReAPI/releases/tag/5.8.0.166) - 2019-04-17

### Fixed
- Fixed typo by @SmiteIsTrashBro in https://github.com/rehlds/ReAPI/pull/130
  - Little typo fix for `var_fuser*`, that are float instead of int.

### New Contributors
* @SmiteIsTrashBro made their first contribution in https://github.com/rehlds/ReAPI/pull/130

**Full Changelog**: [5.8.0.165...5.8.0.166](https://github.com/rehlds/ReAPI/compare/5.8.0.165...5.8.0.166)

## [`5.8.0.165`](https://github.com/rehlds/ReAPI/releases/tag/5.8.0.165) - 2019-02-13

### Fixed
- Merged pull request [#129](https://github.com/rehlds/ReAPI/pull/129) from `Vaqtincha/tmppatch-1` 
  - Fixed typo

**Full Changelog**: [5.8.0.163...5.8.0.165](https://github.com/rehlds/ReAPI/compare/5.8.0.163...5.8.0.165)

## [`5.8.0.163`](https://github.com/rehlds/ReAPI/releases/tag/5.8.0.163) - 2019-01-23

### Added
* Added `m_M4A1_flBaseDamageSil`, `m_USP_flBaseDamageSil` and `m_Famas_flBaseDamageBurst` members by @fant1kua in https://github.com/rehlds/ReAPI/pull/126

**Full Changelog**: [5.7.0.162...5.8.0.163](https://github.com/rehlds/ReAPI/compare/5.7.0.162...5.8.0.163)

## [`5.7.0.162`](https://github.com/rehlds/ReAPI/releases/tag/5.7.0.162) - 2019-01-07

### Added
- Add `m_flBaseDamage` member by @fant1kua in [#124](https://github.com/rehlds/ReAPI/pull/124)

**Full Changelog**: [5.6.0.161...5.7.0.162](https://github.com/rehlds/ReAPI/compare/5.6.0.161...5.7.0.162)

## [`5.6.0.161`](https://github.com/rehlds/ReAPI/releases/tag/5.6.0.161) - 2018-12-23

### Changed
- Minor update `cssdk`

**Full Changelog**: [5.6.0.160...5.6.0.161](https://github.com/rehlds/ReAPI/compare/5.6.0.160...5.6.0.161)

## [`5.6.0.160`](https://github.com/rehlds/ReAPI/releases/tag/5.6.0.160) - 2018-10-02

### Fixed
- Resolved [#121](https://github.com/rehlds/ReAPI/issues/121)
- Fixed conflict `cssdk_const.inc` due to `hlsdk_const.inc` update

> [!WARNING]
> Removed file `hlsdk_const.inc`, you need manually to take include from `AmxModX 1.9.0`

**Full Changelog**: [5.6.0.158...5.6.0.160](https://github.com/rehlds/ReAPI/compare/5.6.0.158...5.6.0.160)

## [`5.6.0.158`](https://github.com/rehlds/ReAPI/releases/tag/5.6.0.158) - 2018-07-09

### Fixed
- Fixed `pmove` pointer

**Full Changelog**: [5.6.0.157...5.6.0.158](https://github.com/rehlds/ReAPI/compare/5.6.0.157...5.6.0.158)

## [`5.6.0.157`](https://github.com/rehlds/ReAPI/releases/tag/5.6.0.157) - 2018-05-18

### Added
- `rg_round_end`: Add option trigger to all hooks

**Full Changelog**: [5.6.0.156...5.6.0.157](https://github.com/rehlds/ReAPI/compare/5.6.0.156...5.6.0.157)

## [`5.6.0.156`](https://github.com/rehlds/ReAPI/releases/tag/5.6.0.156) - 2018-05-18

### Fixed
- the bypass amxx warning 200 by @wopox1337 in https://github.com/rehlds/ReAPI/pull/113
  - warning 200: `symbol "RG_CBasePlayer_SetSpawnProtecti" is truncated to 31 characters`

**Full Changelog**: [5.6.0.155...5.6.0.156](https://github.com/rehlds/ReAPI/compare/5.6.0.155...5.6.0.156)

## [`5.6.0.155`](https://github.com/rehlds/ReAPI/releases/tag/5.6.0.155) - 2018-02-25

### Fixed
* Fixed copypaste errors by @In-line in https://github.com/rehlds/ReAPI/pull/103

### Changed
- Replaced `SetTouch` to `SetBlocked` in `CEntityCallback::SetBlocked` by @In-line in https://github.com/rehlds/ReAPI/pull/109
- Updated `regamedll api` version
- Added hookchain and getter/setter for spawn protection
  - Added hookchain for `IsPenetrableEntity`

**Full Changelog**: [5.5.0.150...5.6.0.155](https://github.com/rehlds/ReAPI/compare/5.5.0.150...5.6.0.155)

## [`5.5.0.150`](https://github.com/rehlds/ReAPI/releases/tag/5.5.0.150) - 2018-02-25

### Fixed
- Fixed `rg_set_iteminfo` allocate string via engine

### Changed
- Enhanced `rg_remove_item`: add new param remove ammunition

**Full Changelog**: [5.5.0.148...5.5.0.150](https://github.com/rehlds/ReAPI/compare/5.5.0.148...5.5.0.150)

## [`5.5.0.148`](https://github.com/rehlds/ReAPI/releases/tag/5.5.0.148) - 2018-02-09
 
### Added  
- Added `getAmxVector` to simplify vector converting code

### Fixed
- Fixed `RG_ThrowFlashbang` never be called

### Changed
- bump `minor` version

**Full Changelog**: [5.2.0.145...5.5.0.148](https://github.com/rehlds/ReAPI/compare/5.2.0.145...5.5.0.148)

## [`5.2.0.145`](https://github.com/rehlds/ReAPI/releases/tag/5.2.0.145) - 2018-01-28
 
### Added  
- `rg_round_end`: add safe checks to index of bounds

### Changed
- Updated `regamedll API` and implemented hookschain's:
  - `CSGameRules::CanPlayerHearPlayer`, 
  - `CBasePlayer::SwitchTeam`, 
  - `CBasePlayer::CanSwitchTeam`, 
  - `CBasePlayer::ThrowGrenade`, 
  - `CWeaponBox::SetModel`, 
  - `CGrenade::DefuseBombStart`, 
  - `CGrenade::DefuseBombEnd`, 
  - `CGrenade::ExplodeHeGrenade`, 
  - `CGrenade::ExplodeFlashbang`, 
  - `CGrenade::ExplodeSmokeGrenade`, 
  - `CGrenade::ExplodeBomb`, 
  - `ThrowHeGrenade`, 
  - `ThrowFlashbang`, 
  - `ThrowSmokeGrenade`

**Full Changelog**: [5.2.0.143...5.2.0.145](https://github.com/rehlds/ReAPI/compare/5.2.0.143...5.2.0.145)

## [`5.2.0.143`](https://github.com/rehlds/ReAPI/releases/tag/5.2.0.143) - 2017-12-11
 
### Fixed  
- Fixed crash `rg_get_iteminfo`

**Full Changelog**: [5.2.0.142...5.2.0.143](https://github.com/rehlds/ReAPI/compare/5.2.0.142...5.2.0.143)

## [`5.2.0.142`](https://github.com/rehlds/ReAPI/releases/tag/5.2.0.142) - 2017-11-27

### Added
* Natives misc by @s1lentq in https://github.com/rehlds/ReAPI/pull/6
* Added `rh_update_user_info` by @WPMGPRoSToTeMa in https://github.com/rehlds/ReAPI/pull/11
* Added `rg_reset_maxspeed` native by @ivanmaxlogiudice in https://github.com/rehlds/ReAPI/pull/28
* Added tag safety for `get`/`set_member` by @WPMGPRoSToTeMa in https://github.com/rehlds/ReAPI/pull/62

### Fixed
* Fixed return value to match api changes by @voed in https://github.com/rehlds/ReAPI/pull/5
* Fixed context data for nested hookchain forwards, added member natives by @theAsmodai in https://github.com/rehlds/ReAPI/pull/10
* Fixed `DeathNotice` hook crash (#12) by @WPMGPRoSToTeMa in https://github.com/rehlds/ReAPI/pull/13
* Fixed natives `rg_set_iteminfo`/`rg_get_iteminfo` in https://github.com/rehlds/ReAPI/pull/92

### Changed
* Refactoring by @theAsmodai in https://github.com/rehlds/ReAPI/pull/4
* Allow get knife info with `rg_get_weapon_info` by @ivanmaxlogiudice in https://github.com/rehlds/ReAPI/pull/38
* Allow get `WEAPON_C4` & `WEAPON_KNIFE` info by @ivanmaxlogiudice in https://github.com/rehlds/ReAPI/pull/52
* Grammar and spelling corrections in comments by @OciXCrom in https://github.com/rehlds/ReAPI/pull/74
* `StartDeathCam()` immediately when changing team to spectator via rg_set_user_team by @In-line in https://github.com/rehlds/ReAPI/pull/81
* Comments for parsing docgen by @s008nyx in https://github.com/rehlds/ReAPI/pull/90
* Comments & descriptions improvements by @voed in https://github.com/rehlds/ReAPI/pull/91

### New Contributors
* @theAsmodai made their first contribution in https://github.com/rehlds/ReAPI/pull/4
* @voed made their first contribution in https://github.com/rehlds/ReAPI/pull/5
* @s1lentq made their first contribution in https://github.com/rehlds/ReAPI/pull/6
* @WPMGPRoSToTeMa made their first contribution in https://github.com/rehlds/ReAPI/pull/11
* @ivanmaxlogiudice made their first contribution in https://github.com/rehlds/ReAPI/pull/28
* @OciXCrom made their first contribution in https://github.com/rehlds/ReAPI/pull/74
* @s008nyx made their first contribution in https://github.com/rehlds/ReAPI/pull/90

**Full Changelog**: [5.2.0.142](https://github.com/rehlds/ReAPI/commits/5.2.0.142)
