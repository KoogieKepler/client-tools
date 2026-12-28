# x64 Migration — TODO

Outstanding items from the x64 upgrade work. Fixed items have been removed; `git log` has the details. Per the branch goal, only core game, rendering and networking need to work on x64.

---

## Open Runtime Issues

### Crash: `cannot increment value-initialized map/set iterator` in combat — fixed (`79690b741`), needs retest

- **Symptom:** debug assertion in `_Tree_const_iterator::operator++` from `CuiCombatManager::updateDeferredCombatActions` (`CuiCombatManager.cpp:2772`). A tutorial stormtrooper attacked the player and its combat fly-text expired (`validateCombatActionText() found text - that was never removed`).
- **Cause (original SOE bug, not 64-bit specific):** once a `(attacker, defender)` key's action list was empty, the loop did `s_delayedDamageAction.erase(itr); ++itr;`, incrementing an erased iterator. The checked Debug STL catches it. Release would walk freed memory.
- **Fix:** `itr = s_delayedDamageAction.erase(itr)`, else `++itr`. A source-wide grep for the same `erase(it); ++it;` pattern found one more case, `DataTableWriter::unquotify` (sharedUtility, a `std::string` iterator). Fixed the same way. `sharedUtility` is shared, so mirror it in the server repo.
- **Why the action expired at all:** see "Stormtrooper fire animation is null" below.

### Stormtrooper fire animation is null (tutorial combat)

- **Log:** `appearance/hum_m.sat: tried to detach non-attached object/weapon/ranged/carbine/shared_carbine_e11.iff`, then `skeletal appearance had to report a container change back to object [shared_dressed_stormtrooper_m.iff]`, then `Got null animation for attacker's action from script [playback/fire_projectiles.pst]`, with an `AN:` dump that shows both animation channels `NULL` and `FireSetupActionTemplate: failed to retrieve fire-related info`.
- **Effect:** no projectile, and the combat action is never completed, so it only clears on the 10-second expiry path that crashed above.
- **Check:** whether the Win32 client shows the same warnings in the same tutorial fight. If it doesn't, suspect the x64 animation path: the skeletal animation controller or channel set-up, or the weapon attach/container-change notification.

### Chat room with id 0

- **Log:** `Inserted a room with zero id: 0, SWG.swg.system` (twice), then `received ChatOnEnteredRoom but room [0] doesn't exist on client`.
- **Check:** whether this is a server or stationapi config issue (no system room id assigned), or a client-side deserialisation problem. The client and server must agree on the `ChatRoomData` layout byte for byte (see the serialisation audit below).

### "110 warnings logged" at exit

- **What it is:** the count of every `WARNING` in the session, from `SetupSharedFoundation.cpp:299` (`GetNumberOfWarnings()`, flags `RF_print | RF_log | RF_dialog`), so it can also pop up a dialog.
- **Source:** mostly data warnings that the Win32 client prints too: `ship_components.tab` heron QA rows, commodities alias notes, missing mahjong/knowledgebase tables, duplicate expertise rows, `undead` moods and socials, invalid StringIds, NPE `tutorial` environment/snapshot/nebula files, `c3po.sat` animation resolver entries, sound attach failures (audio is off on x64). Plus Bink and NPClient load failures.
- **Check:** whether the Win32 client prints the `Hairstyles: No PTMP form for 'object/creature/player/shared_<species>_<gender>.iff'` warnings on the character creation screen. If it doesn't, the hairstyle/PTMP template reader is a 64-bit suspect. Optionally drop `RF_dialog` from the summary.
- **Not a problem:** the `X3206 implicit truncation of vector type` lines are compiler warnings from the D3DX shader compiler on SOE's HLSL sources. Rendering is correct.

### Retests

- **Clean exit** after the `PixCounter` fix (`996c6604c`).
- **Quest journal** in the tutorial (`5fd5cfb1f`).
- **Tutorial combat** after the `CuiCombatManager` fix.

---

## Mirror Shared Fixes in the Server Repo (`src` fork)

These files are also built by the server (`swg-main/src`), so the same fixes need to go there:

- `archive/AutoDeltaMap.h`: `onErase` used a dangling key reference (`e32563245`).
- `sharedDebug/PixCounter.cpp`: counters used after static destruction (`996c6604c`).
- `sharedMath/Transform.cpp`: SSE `multiply` translation lane (`7824afc04`).
- `sharedGame/TextManager.cpp` and `sharedDebug/RemoteDebug.cpp`: `npos` held in 32-bit variables (`a26f5d55d`).
- `sharedUtility/DataTableWriter.cpp`: `erase()` iterator invalidation (`79690b741`).

Then bump the `src` submodule in `swg-main`.

---

## Disabled on x64 (Out of Scope for This Branch)

- **Vivox voice chat:** `sLoadVivoxDLL()` returns false on `_WIN64`. The SDK binaries in `src/external/3rd/library/vivox/lib/` are x86-only, and a modern x64 Vivox SDK has a different API.
- **Logitech G15 LCD:** `USE_LCD` and `lgLcd.lib` are guarded off on x64. Logitech never shipped a 64-bit `lgLcd.dll` for this SDK generation.
- **Audio (Miles):** stubbed (`baa9be545`). Audio is silent.
- **Video capture / SoeUtil:** compiled out (`SWG_VIDEO_CAPTURE_ENABLED`).
- **Win32 Debug** still links with `/FORCE`. x64 doesn't.

---

## Rendering Notes (Keep in Mind)

- **Never remove `register(cN)` bindings** from vertex shader includes. They must match `VSCR_xxx` in `Direct3d9_VertexShaderConstantRegisters.h`. A loose `vertex_program/include` override in the game dir that stripped them caused the black screen.
- `sanitizeHlslSource()` (`Direct3d9_VertexShaderData.cpp`) rewrites every `.vsh` and `#include`:
  - It renames identifiers that are reserved in modern HLSL. If a new `X3000 unexpected token` appears, add the keyword to `isReservedInModernHlsl()`.
  - It strips `: register(vN)` on inputs.
  - It strips `#pragma def(vs, ...)`. **Unverified:** if a material in-world renders black, untextured or unlit, check its shader for `#pragma def` first.

---

## Bug-Hunting Process (Memory & 64-bit Bugs)

So far several original SOE bugs have surfaced, exposed by the checked Debug STL: a use-after-free (`AutoDeltaMap`), off-by-one indexing (`UITextStyle`) and an erased iterator (`CuiCombatManager`). Two real 64-bit bugs have also turned up: `npos` truncation and a hand-ported SSE translation lane. More are likely. SWG's `MemoryManager` takes over all `new`/`delete` (`OsNewDel.cpp`), reuses freed blocks quickly and hides bad frees (`tryFree`), so dangling reads usually return plausible stale data. Do these in order:

1. **AddressSanitizer build (highest value).** Add an x64 configuration with `/fsanitize=address`.
   - Needs a build switch that routes `new`/`delete` to the CRT, bypassing the `OsNewDel.cpp` overrides and `MemoryManager`. Check whether the old `DISABLE_MEMORY_MANAGER` path still builds.
   - ASan is incompatible with `/RTC1`, `/ZI` and incremental linking, so make it a separate configuration.
   - Expect a 2–3× slowdown.
2. **Full page heap (fallback, needs the switch from step 1):** `gflags /p /enable SwgClient_d.exe /full`.
3. **Targeted audits (sanitizers won't find these):**
   - **Serialisation:** `Archive::put`/`get` and network messages that use `size_t`, `long`, pointers or `time_t`. They must match the server byte for byte. Highest priority.
   - **`npos` in 32-bit variables:** search for `(unsigned|uint32|DWORD)\s+\w+\s*=.*\.find` and for `static_cast<unsigned>(…) [!=]= …npos`. A `C4267` warning on a `find()` line is the tell. Not fixed: `CoreWeaponExporterTool.cpp:420,1003` (a tool, not the client).
   - **Container erase in loops:** `erase(it)` followed by a use of `it`. The single-line `erase(it); ++it;` form is fixed everywhere. Variants where the increment is in a `for` header or further down the loop body have not been searched.
   - **Hand-ported asm → intrinsics:** compare any other port from `d09aecb6a` against the original asm, or test it against the C++ fallback.
   - **Pointer↔integer casts:** `C4311`/`C4312`/`C4302` (see Medium below).
   - **x64-only code paths:** search for `_M_IX86`, `_WIN64`, `__asm` and `TRY_FOR_SSE`. Fallbacks that x86 never ran are untested.
4. **Static analysis:** MSVC `/analyze` lifetime checks (`C26815`/`C26816`) per library, starting with `archive`, `sharedFoundation` and `clientGame`.
5. **Playtest checklist:** login → galaxy → character creation (every species, gender, outfit, hair, slider) → create → tutorial (quest journal, combat) → move/run/jump → chat → open the main UI windows → logout/exit.

---

## Medium — Pointer Truncation & Format Warnings (x64 Debug build, 2026-12-26)

Warning totals: C4267 ×679, C4244 ×361, C4456 ×217, LNK4272 ×133, C4005 ×81, C4311 ×53, C4477 ×33, C4840 ×28, C4312 ×13. Most are noise. These are real x64 hazards that break once addresses exceed 4 GB:

- **libxml:** ~50× C4311/C4312 casts between `xmlChar*`/`void*` and `long`, which is 32-bit on Win64. Locations: `valid.c`, `tree.c:3115,3420`, `xmlIO.c:297,312,325,1989,2044`, `SAX.c:1239`, `xmlmemory.c:349`. Use `intptr_t`, or replace the vendored libxml.
- **dpvs:** `dpvsMemory.cpp:148,149,274,275` cast `UINT32*` to `UINT32` in debug guard code.
- **Bink:** `BinkTreeFileIO.cpp:37,43,56,66` store an `AbstractFile*` in an `unsigned int`. (Bink itself is x86-only.)
- **`VoidBindSecond.h:48`:** C4312 `int` → pointer cast.
- **printf formats (C4477/C4840/C4313):** for example, `SetupSharedFoundation.cpp:63` prints a `PVOID` with `%x`. Use `%p`, `%zu` or `%llx`. Passing a non-POD argument through varargs (C4840) is UB.
- **LNK4281:** DLL base address `0x62A00000` is below 4 GB. Move it above 4 GB or remove fixed bases.
- **LNK4217:** `xmlFree` is imported by `sharedXml` but defined in the static `libxml2.lib`. Fix the `LIBXML_STATIC`/dllimport mismatch.

---

## Low Priority — Code Quality / Diagnostic Issues

- **MemoryManager owner truncation** (`sharedMemoryManager/MemoryManager.cpp`):
  - `AllocatedBlock::m_owners` stores caller addresses as `uint32`, so leak reports show wrong symbols.
  - Fix: use `uintptr_t` and drop the `static_cast<uint32>` in `allocate`.
- **MemoryManager "Bad free" root causes:**
  - ZlibCompressor (`prevLinkMismatch`, from `ZlibCompressor::install` → `vector<void*>` regrow).
  - ConfigFile (`nextLinkMismatch`, `ConfigFile.cpp` ~518).
  - `tryFree()` now logs every rejection to `memory_rejected_free.log` in the working directory, with the reason, guard-band state and call stack. If that file appears, classify it:
    - A corrupt neighbouring guard band means a caller overran its buffer.
    - Intact guards with broken links point at an allocator bug.
- **dpvs `MALLOC`:** truncates `size_t` to `int` (`dpvsMemory.cpp:475`). Harmless at game allocation sizes.
- **`DebugHelp::functionTableAccess`:** truncates the 64-bit address to `DWORD`, so call stacks can be wrong above 4 GB.
- **`RegistryKey`:** `getProductMachineKey()`/`getProductUserKey()` have no callers. Check the server repo before removing them.

---

## Dead Entries — Safe to Remove from `AdditionalDependencies`

These libraries raise `LNK4272` on x64, and nothing in the x64 build references them:

- **Alienbrain:** `NxN_alienbrain_XDK_110_D.lib`, `NxN_alienbrain_XDK_122.lib`, `NxN_alienbrain_XDK_123_D.lib`
- **ATI Compress:** `AtiDXTC.lib`, `ATI_Compress.lib`
- **ATL/MFC VS2005:** `atldload.lib`, `atlsd.lib`, `eafxisd.lib`, `atl.lib`, `EAFXISD.lib`, `MFCM80D.lib`, `MFCM80UD.lib`, `MFCS80D.lib`, `MFCS80UD.lib`, `NafxcWD.lib`, `NAFXISD.lib`, `UafxcWD.lib`, `mfc80d.lib`, `mfc80ud.lib`, `mfcdload.lib`, `mfcs80d.lib`, `mfcs80ud.lib`, `nafxcwd.lib`, `nafxisd.lib`, `uafxcwd.lib`
- **Bink:** `binkw32.lib`
- **Deja Insight:** `DejaDLL.Win32.lib`, `DejaLib.Win32.lib`
- **lgLcd (Logitech):** `lgLcd.lib`
- **libMozilla:** `nspr4.lib`, `plc4.lib`, `profdirserviceprovider_s.lib`, `xpcom.lib`, `xul.lib`
- **libxml2:** `libxml2-win32-debug.lib`, `libxml2-win32-release.lib`
- **Maya SDK:** `Foundation.lib`, `Image.lib`, `libMDtAPI.lib`, `libMocap.lib`, `OpenMaya.lib`, `OpenMayaAnim.lib`, `OpenMayaFX.lib`, `OpenMayaRender.lib`, `OpenMayaUI.lib`, `libMDtApi.lib`, `libmocap.lib`, `cg.lib`, `cgGL.lib`, `Cloth.lib`, `IMF.lib`, `libfbxfilesdk.lib`, `libHalf.lib`, `libIex.lib`, `libIlmImf.lib`, `libImath.lib`
- **NvTriStrip:** `NvTriStrip.lib`
- **PCRE:** `libpcre.a`
- **Perforce:** `libclient.lib`, `librpc.lib`, `libsupp.lib`
- **Qt 3.3.4 + 4.1.0:** `qt-mt334.lib`, `qtmain.lib`, `qui.lib`, and all ~90 Qt plugin libs
- **SOE Platform:** `Base.lib`, `Base_vchat.lib`, `ChatAPI.lib`, `ChatMono.lib`, `CommodityAPI.lib`, `dbgutil.lib`, `monapi.lib`, `Network.lib`, `rdp.lib`, `TcpLibrary.lib`, `VChatAPI.lib`
- **StationAPI:** `989crypt.lib`
- **TinyXML:** `tinyxmld.lib`, `tinyxmld_STL.lib`
- **unicows:** `unicows.lib`
- **Video Capture:** already removed from `SwgClient` x64. Check other projects.
- **Vivox:** `vivoxsdk.lib`, `vivoxplatform.lib`, `libsndfile-1.lib` (the SDK is loaded dynamically)
- **zlib (external win32):** `src/external/3rd/library/zlib/lib/win32/zlib.lib` (the x64 build in `src/compile/x64/zlib/` is used instead)
