# x64 Migration — TODO

Items identified during x64 upgrade work. Grouped by status.

---

## Disabled on x64 — Source Available, Needs Proper Port

These features were crashing on x64 and have been guarded off. Full source is available to do a proper rebuild, but the underlying SDK dependencies also need x64 binaries.

### Vivox Voice Chat

- **Wrapper source:** `src/external/3rd/library/vivoxSharedWrapper/` (Vivox.cpp / Vivox.h / Vivox.inl — ~7 000 lines, SOE-authored, full source)
- **SDK binaries:** `src/external/3rd/library/vivox/lib/` — all x86 (`vivoxsdk.dll`, `vivoxplatform.dll`, `alut.dll`, `ortp.dll`, `libsndfile-1.dll`, `wrap_oal.dll`)
- **Current state:** `sLoadVivoxDLL()` returns false immediately on `_WIN64` (added this session) so voice chat silently does nothing. The crash path was: a system-installed x64 `vivoxsdk.dll` from another game was being found in the DLL search path; its API version was incompatible and crashed on first `vx_get_message` call.
- **Fix required:** Integrate a matching x64 Vivox SDK from Unity/Vivox (API has changed significantly since the ~2008-era version used here). The wrapper already uses `LoadLibrary`/`GetProcAddress` which is the right pattern.

### Logitech G15 LCD

- **Wrapper source:** `src/external/3rd/library/lcdui_src/` (EZ_LCD, LCDOutput, LCDManager — full source; `lcdui.vcxproj` already has x64 configurations)
- **SDK binary:** `src/external/3rd/library/lcdui/lib/lgLcd.lib` + `lgLcd.dll` (runtime, 32-bit only, Logitech 2005-era SDK)
- **Current state:** `USE_LCD` is now guarded `#if !defined(_WIN64)` in `SwgCuiG15Lcd.cpp`; the `#pragma comment(lib, "lgLcd.lib")` is similarly guarded in `LCDOutput.cpp`.
- **Fix required:** Locate a 64-bit `lgLcd.dll` (Logitech never shipped one for this SDK generation) or replace with a modern Logitech SDK / LGHUB API.

---

## Critical — Unresolved Externals Hidden by `/FORCE`

`SwgClient` still links with `/FORCE` (`LNK4088: image being generated due to /FORCE option; image may not run`). Every `LNK2019`/`LNK2001` below becomes a call to an unresolved address that crashes when reached. **Goal: drive this list to zero and drop `/FORCE` + `/SAFESEH:NO`** so new link errors can't silently slip in again.

Current state (x64 Debug build, 2026-12-27): **✅ Done — 0 unresolved.** `/FORCE` (`ForceFileOutput`) removed from `SwgClient` Debug|x64, and the x86-only SAFESEH settings (`/SAFESEH:NO`, `ImageHasSafeExceptionHandlers`) removed from the x64 configs. A new unresolved external now fails the x64 link. (Win32 Debug still uses `/FORCE`.)

| Source | Unresolved Symbols | Impact | Status |
|--------|-------------------|--------|--------|
| **udplibrary** `UdpMisc::PutVariableValue` / `GetVariableValue` | 2 | Every UDP packet encode/decode — would crash on first login/connection | **Fixed**: confirmed by relink on 2026-12-26. Members were declared in `UdpLibrary.hpp` but only free `*32`/`*64` helpers were defined; added forwarding definitions. |
| **VideoCapture / SoeUtil** (`clientGraphics` → `SwgVideoCapture.obj`) | 22 (`VideoCapture::*`, `SoeUtil::ThreadLocalVoid::*`) | In-game video capture crashes on use | **Disabled on x64**: `SwgVideoCapture.h` defines `SWG_VIDEO_CAPTURE_ENABLED` (`PRODUCTION == 0 && !_WIN64`); `SwgVideoCapture.cpp` and the `CuiIoWin.cpp` call site test it. Out of scope per the branch goal. |

Previously listed, now resolved at link level:

- **Miles Sound System** — stubbed for x64 in `baa9be545`; no more `AIL_*` unresolved. Audio is silent rather than crashing. Real fix still needed: x64 Miles from RAD Game Tools, or port to XAudio2/OpenAL.
- **Vivox** — `vivoxSharedWrapper` now builds x64 (`d6c2fb536`) and the SDK is loaded via `LoadLibrary`, so no `vx_*` unresolved. `vivoxsdk.lib`/`vivoxplatform.lib` still raise `LNK4272` and can be dropped from x64 `AdditionalDependencies`.

---

## Rendering — Black Screen (Only Hardware Cursor Visible) — ✅ Resolved 2026-12-26

Confirmed fixed in-game (x64 Debug, `rasterMajor=7`): loose override removed + shader-source sanitizing applied to includes.

### Root cause found: loose `vertex_program/include` override in the game dir

- **Where:** `D:\SWG\SWGSource Client v3.0\vertex_program\include\{vertex_shader_constants.inc,functions.inc}` (hand-edited 2026-04-14). Loose files in the run dir override `.tre` contents.
- **Issue:** The override stripped every `register(cN)` binding, assuming declaration order is preserved. HLSL drops unused constants and packs the rest from `c0`, so the engine's `SetVertexShaderConstantF` writes (fixed slots from `Direct3d9_VertexShaderConstantRegisters.h`, e.g. `VSCR_viewportData = 9`) land in the wrong registers → all geometry/UI off-screen. It also omits `userConstant0-7` (c52–59) and `extendedLightData` (c60), so shaders that use them fail to compile. The cursor is still visible because it's a D3D hardware cursor (`SetCursorProperties`).
- **Action taken:** Folder renamed to `vertex_program.disabled` so the `.tre` versions load. Rendering confirmed working; `vertex_program.disabled` can be deleted from the game dir.
- **Rule:** Never remove `register(cN)` bindings — they must match `VSCR_xxx`. If a specific shader hits X4016, fix that shader.

### Runtime shader-source rewriting in `Direct3d9_VertexShaderData.cpp`

- All rewriting lives in `sanitizeHlslSource()` and is applied to the top-level `.vsh` **and every `#include`** (includes were previously passed to the compiler raw).
- Renames identifiers that modern HLSL reserved (`point`, `line`, `triangle`, `lineadj`, `triangleadj`, `sample`) by appending `_` — fixes `X3000: unexpected token 'point'` in `vertex_shader_constants.inc(81)` (`LightData::point[]`). Applied consistently to declarations and uses; string literals and directive names are skipped. If a new `X3000 unexpected token` appears, add that keyword to `isReservedInModernHlsl()`.
- Strips `: register(vN)` from VS input struct members (X3202 on modern compiler). Safe — D3D9 binds inputs by semantic via the vertex declaration.
- Strips `#pragma def(vs, ...)` lines. **Unverified** — shader sources live in `.tre` so usage couldn't be checked. If any shader relies on `#pragma def` to supply literal constant values, those constants become zero. UI/login renders correctly, so no breakage seen yet — if specific materials/effects in-world look wrong (black, untextured, unlit), extract the `.vsh`/`.inc` files and check for `#pragma def` usage first.

---

## Runtime Issues Found In Testing (2026-12-28)

First end-to-end run of the x64 Debug client against the Docker server: login, galaxy selection and the character creation screen all work. Found while on the character creation screen:

### 1. Character model renders as stretched spikes on the creation screen — ✅ fixed

- **Symptom:** the preview avatar is a cluster of long stretched polygons (spikes) around the pedestal instead of a body. Changing species doesn't fix it. Static meshes (pedestal, backdrop) render correctly, so only skinned (animated) meshes seem affected.
- **Cause:** the 64-bit commit `d09aecb6a` ported `sse_xf_matrix_3x4` (`sharedMath/src/shared/Transform.cpp`, the SSE implementation of `Transform::multiply`) from naked x86 asm to SSE intrinsics. The port broadcast the translation `left[i][3]` to **all four lanes** with `_mm_set1_ps`. The original asm (`movss` + `shufps 0x15`) added it to lane 3 only (`[0 0 0 L3]`). Every multiplied transform therefore had its row translation added into the rotation/scale columns. The skeleton builds each bone's `jointToRoot` and `bindPoseModelToRoot` by chained multiplies, so the error compounds down the bone hierarchy and skinned vertices are flung into spikes. `TRY_FOR_SSE` is `WIN32` here and `canDoSseMath()` is true, so the Win32 build has had this bug since `d09aecb6a` too.
- **Ruled out:** the software skinning C++ fallback (`SoftwareBlendSkeletalShaderPrimitive.cpp`, used on x64 because its SSE asm is `_M_IX86`-only). The struct layouts (`SourceVertex` 36 bytes, `TransformData`, `Dot3Vector`) are pointer-free and identical on x86/x64, and the blend maths is correct. `SseMath`'s skinning/rotate functions (also ported to intrinsics) have no callers; only `canDoSseMath()` is used.
- **Fix:** ✅ `7824afc04`: `t = _mm_set_ps(L[3], 0, 0, 0)`. Confirmed in-game: the avatar renders correctly. **Still to do:** mirror in the server repo (`sharedMath` is shared).

### 2. Crash: changing outfit on the character creation screen — ✅ cause found

- **Symptom:** unhandled `std::length_error` from `std::string` copy-construction in `CreatureObject::commandsOnErase` (`CreatureObject.cpp:6333`). Call stack: `SwgCuiAvatarSimple::selectClothes` → `PlayerCreationManagerClient::setupPlayer` → `CreatureObject::clientRevokeSkill` → `clientRevokeCommand("private_artisan_novice")` → `AutoDeltaMap::erase`.
- **Cause (use-after-free, not 64-bit specific):** `clientRevokeCommand` calls `m_commands.erase(found)`. The iterator overload in `src/external/ours/library/archive/src/shared/AutoDeltaMap.h` forwards `erase((*i).first)`, a **reference to the key stored in the map node**. `erase(const KeyType & key)` then calls `container.erase(f++)`, which frees the node, and only afterwards calls `onErase(key, c.value)` with the dangling reference. The callback copies a freed string and reads a garbage length. The x86 build was probably saved by the freed bytes happening to still hold the old string.
- **Fix:** ✅ `e32563245`: `AutoDeltaMap::erase(const KeyType &)` now passes the copied key, `onErase(c.key, c.value)`. This also fixes `clear()`. **Still to do:** mirror in the server repo (`archive` is shared). Retest the outfit change in-game.

### 3. Crash on exit: access violation in `MemoryManager::~MemoryManager`

- **Symptom:** after the normal shutdown output, `0xC0000005` writing `0x24` in `ntdll` from `_Mtxlock` ← `std::_Lockit` ← `_Iterator_base12::_Adopt` ← `vector<PixCounter::Counter*>::end()` ← `PixCounter::Counter::disable()` (`PixCounter.cpp:223`) ← `MemoryManager::~MemoryManager()` (`MemoryManager.cpp:646`) ← atexit destructor for `ms_memoryManagerInstance`.
- **Cause (static destruction order):** `ms_memoryManagerInstance` uses `#pragma init_seg(compiler)` (`OsNewDel.cpp`), so it's constructed first and **destroyed last**. Its destructor calls `disable()` on its four `PixCounter::ResetInteger` counters (`PRODUCTION == 0` only). `disable()` searches the global `PixCounterNamespace::ms_counters` vector, which the C++ runtime has already destroyed, along with the debug STL's iterator lock (`_Lockit`). (`PixCounterNamespace::remove()` is only put on the `ExitChain` when the PIX plugin DLL loads, which in practice never happens, so nothing empties the vector first.)
- **Fix:** ✅ (uncommitted, 2026-12-28) `PixCounter.cpp`: the counter vector now lives in a `CounterRegistry` whose destructor sets a trivially destructible `ms_countersDestroyed` flag. `Counter::enable/disable`, `resetAllCounters`, `poll` and `remove` return early once it's set, so any counter that outlives the registry is safe, not just the MemoryManager's. `~MemoryManager` is unchanged. Builds clean; **needs an in-game exit test.** `sharedDebug` is shared, so mirror in the server repo.

### 4. "110 warnings logged" at exit

- **What it is:** not new warnings at exit. `SetupSharedFoundation.cpp:299` reports the total number of `WARNING` calls for the whole session (`GetNumberOfWarnings()`) with `RF_print | RF_log | RF_dialog`, so it may also pop up a dialog.
- **Where they come from (this run):** startup data warnings, about 70 lines that the Win32 client also shows (`ship_components.tab` heron QA rows, commodities alias notes, missing mahjong/knowledgebase tables, duplicate expertise rows, invalid `undead` mood/socials, invalid StringIds), plus about 25 `Hairstyles: No PTMP form for 'object/creature/player/shared_<species>_<gender>.iff'` on the character creation screen, plus Bink/NPClient load failures.
- **Action:** mostly data noise, not x64 bugs. Worth checking: the `Hairstyles: No PTMP form` warnings line up with the broken character-creation avatar (issue 1). Confirm whether the Win32 client prints them too. If it doesn't, the hairstyle/PTMP template reader is a 64-bit suspect. Optionally drop `RF_dialog` from the summary so exit doesn't block on a dialog.

### 5. Crash: `std::out_of_range` ("invalid string position") on loading into the world — ✅ fixed (uncommitted)

- **Symptom:** unhandled `std::out_of_range` from `u16string::substr` in `TextManagerNamespace::checkText` (`TextManager.cpp:221`) ← `TextManager::filterText` ← `CuiSpatialChatManager::processMessage` ← `PlayerCreatureController::handleMessage`. This was the first spatial chat message received in-world.
- **Cause (64-bit `npos`):** `filterText` held its "no word started" sentinel as `int startIndex = npos` and tested `static_cast<unsigned>(startIndex) == npos`. On x64 `npos` is `0xFFFFFFFFFFFFFFFF`, but `unsigned(-1)` zero-extends to `0x00000000FFFFFFFF`, so the test was never true. At the first non-letter, `checkText(result, -1, …)` called `substr(-1)`. Any chat containing a space or punctuation crashed. The same file's profanity search stored `find()` in an `unsigned int`, so "not found" counted as found and `text[index + i]` would have written out of range.
- **Fix:** `TextManager.cpp` (sharedGame) uses `Unicode::String::size_type` for `startIndex`, `findStartPosition` and `index`. The same pattern (`uint32 x = s.find(...); x != npos`) is fixed in `RemoteDebug.cpp` (sharedDebug, three `while` loops plus `baseIndex`/`oldRestIndex`), `CuiVoiceChatEventHandler.cpp` and `CuiVoiceChatManager.h`. Both shared libraries need mirroring in the server repo. **Not fixed:** `CoreWeaponExporterTool.cpp:420,1003` (a tool, not the client).

### 6. Crash: `vector subscript out of range` opening the quest journal in the tutorial — ✅ fixed (uncommitted)

- **Symptom:** debug assertion in `vector::operator[]` from `UITextStyle::FindLocationFromCharacter` (`UITextStyle.cpp:1137`) ← `UIText::FindCaratPos` ← `SetCursorPoint` ← `UIText::CopyPropertiesFrom` ← `UIPage::DuplicateInto` while `CuiMediatorFactory` created `SwgCuiQuestJournal`. A server message opened the journal during the NPE tutorial.
- **Cause (original SOE off-by-one, not 64-bit specific):** `LinePointers` has one entry per line plus a tail `s.end()` entry. `FindLocationFromCharacter` looped to `i < size()` and read `LinePointers[i + 1]`, one past the end, whenever the cursor index was beyond the text (`CopyPropertiesFrom` copies the template's cursor point). The sibling `FindCharacterFromLocation` correctly uses `size() - 1`. The old release STL didn't check indexes; the x64 Debug STL does.
- **Fix:** loop over `size() - 1` lines (`src/external/3rd/library/ui/src/win32/UITextStyle.cpp`). Client-only.

**Tutorial (NPE) note:** with the server's `newbieTutorialEnabled=1` and `startPlanet=tutorial` (set in the Docker container only), new characters load into `terrain/tutorial.trn` (the station hangar) on the x64 client.

---

## Bug-Hunting Process (Memory & 64-bit Bugs)

The `AutoDeltaMap` crash was a use-after-free that the x86 build survived by luck. More are likely. SWG's own `MemoryManager` takes over all `new`/`delete` (`OsNewDel.cpp`), reuses freed blocks quickly and hides bad frees (`tryFree`), so dangling reads usually return plausible stale data. Standard Windows tools can't see inside its heap either. Do these in order:

1. **AddressSanitizer build (highest value).** Add an x64 configuration with `/fsanitize=address`. It stops at the faulting access with full stacks for use-after-free, overflows and double frees.
   - Needs a build switch that routes `new`/`delete` to the CRT (bypass the `OsNewDel.cpp` overrides and `MemoryManager`). Check whether the old `DISABLE_MEMORY_MANAGER` path still builds.
   - ASan is incompatible with `/RTC1`, `/ZI` (edit-and-continue) and incremental linking, so make it a separate configuration, not a change to Debug.
   - Expect a 2–3× slowdown, which is fine for login, character creation and in-world testing.
2. **Full page heap (cheap fallback, needs the switch from step 1).** `gflags /p /enable SwgClient_d.exe /full` puts each allocation on its own page, so overruns and use-after-free fault immediately. No compiler changes; slower and memory-hungry.
3. **Targeted 64-bit audits (sanitizers won't find these):**
   - **Serialization:** `Archive::put`/`get` and network messages using `size_t`, `long`, pointers or `time_t`. These changed size or meaning on x64 and must match the server byte-for-byte. Highest priority, because messages are shared with the server.
   - **`npos` in 32-bit variables:** a `find()` result or `npos` sentinel stored in `unsigned`/`uint32`/`DWORD` (or cast to `unsigned`) never equals the 64-bit `npos` (issue 5). Plain `int` is fine, because `-1` sign-extends. Grep: `(unsigned|uint32|DWORD)\s+\w+\s*=.*\.find`, `static_cast<unsigned>(…) [!=]= …npos`. The obvious cases are fixed; MSVC `C4267` on a `find()` line is the tell for the rest.
   - **Hand-ported asm → intrinsics:** `d09aecb6a` converted `sse_xf_matrix_3x4` and `SseMath` from x86 asm and got the translation lane wrong (issue 1). Review any other such port against the original asm line by line, or test it against the C++ fallback on random inputs.
   - **Pointer↔integer casts:** the `C4311`/`C4312`/`C4302` warnings (see Medium section below).
   - **x64-only code paths:** grep `_M_IX86`, `_WIN64`, `__asm`, `TRY_FOR_SSE`. Fallback branches that x86 never ran (e.g. software skinning, issue 1) are untested code.
4. **Static analysis (lower priority, noisy):** MSVC `/analyze` with lifetime checks (`C26815`/`C26816` dangling pointers) per library, starting with `archive`, `sharedFoundation` and `clientGame`.
5. **Playtest checklist:** dynamic tools only find bugs in code that runs. Keep a short repeatable script and run it under the ASan build after major changes: login → galaxy → character creation (every species, gender, outfit, hair, slider) → create → zone in → move/run/jump → chat → open the main UI windows → logout/exit.

---

## Medium — Pointer Truncation & Format Warnings (x64 Debug build, 2026-12-26)

Warning totals: C4267 ×679, C4244 ×361, C4456 ×217, LNK4272 ×133, C4005 ×81, C4311 ×53, C4477 ×33, C4840 ×28, C4312 ×13. Most are noise; these are real x64 hazards (break once addresses exceed 4 GB — more likely under ASLR / high-entropy VA):

- **libxml** — ~50× C4311/C4312 casting `xmlChar*`/`void*` ↔ `long` (`valid.c`, `tree.c:3115,3420`, `xmlIO.c:297,312,325,1989,2044`, `SAX.c:1239`, `xmlmemory.c:349`). `long` is 32-bit on Win64. Change to `intptr_t`/`ptrdiff_t`, or replace the vendored 2.x libxml with a modern release.
- **dpvs** — `dpvsMemory.cpp:148,149,274,275` cast `UINT32*` → `UINT32` (C4311/C4302) in debug guard code.
- **Bink** — `BinkTreeFileIO.cpp:37,43,56,66` cast `unsigned int` → `AbstractFile*` (C4312). Bink file handle is stored in a 32-bit field; must become pointer-sized. (Bink itself is also x86-only — see Dead Entries.)
- **VoidBindSecond.h:48** — C4312 `int` → pointer-sized `SecondArgumentType` cast.
- **printf format mismatches** (C4477/C4840/C4313) — e.g. `SetupSharedFoundation.cpp:63` prints a `PVOID` with `%x`. Use `%p` / `%zu` / `%llx`; passing non-POD (C4840) to varargs is UB.
- **LNK4281** — base address `0x62A00000` is below 4 GB; set x64 DLL base addresses above 4 GB (or remove fixed bases) for ASLR.
- **LNK4217** — `xmlFree` imported by `sharedXml` but defined in static `libxml2.lib`; fix `LIBXML_STATIC`/dllimport define mismatch.

---

## Low Priority — Code Quality / Diagnostic Issues

### MemoryManager: Owner address truncation in `AllocatedBlock`

- **File:** `src/engine/shared/library/sharedMemoryManager/src/shared/MemoryManager.cpp`
- **Issue:** `m_owners` array stores caller addresses as `uint32`. On x64 these are silently truncated to the low 32 bits, so leak reports show wrong/missing symbols.
- **Fix:** Change stored type to `uintptr_t`. Remove the `static_cast<uint32>` truncation casts in the `owners[]` arrays in `allocate`. `sizeof(AllocatedBlock)` and `cms_allocatedBlockSize` will recompute automatically via `sizeof()`.
- **Risk:** Low — contained to `AllocatedBlock` layout. Only affects diagnostic output, not allocator correctness.

### MemoryManager: ZlibCompressor "Bad free (2)" root cause

- **File:** `src/engine/shared/library/sharedMemoryManager/src/shared/MemoryManager.cpp`, triggered from `ZlibCompressor::install` → `std::vector<void*>::_Emplace_reallocate` → `std::allocator::deallocate`
- **Issue:** `allocatedBlock->getPrevious()->getNext() != allocatedBlock` — the backward chain of a `std::vector<void*>` backing-buffer block is corrupted before the vector grows and frees the old buffer. The `tryFree` guard now catches this, but the root overrun is unfound.
- **Fix:** Guard bands are already on (`DO_GUARDS 1`). Every delete goes through `tryFree()` (`OsNewDel.cpp`), which used to drop in-heap pointers that failed the chain check **silently**, leaking them and hiding whether this still happens. As of 2026-12-27, `tryFree()` reports each rejection (Win32/x64 only) to the debugger output and to `memory_rejected_free.log` in the working directory. Each report gives the reason (`nextLinkMismatch` = old Bad free 1, `prevLinkMismatch` = Bad free 2, `alreadyFree`, interior pointer), whether the pointer is a real block start or interior to another block, the guard-band state of the owning and previous blocks, and a module+offset call stack. Next: run to login, read the log, and classify. A corrupt neighbour guard band means a caller overrun; intact guards with broken links point at an allocator split/merge bug. Two unrelated sites failing the same check makes an allocator bug plausible.
- **Risk:** Medium — the backward-link corruption may indicate a real buffer overrun affecting other allocations.

### MemoryManager: ConfigFile "Bad free (1)" root cause

- **File:** `src/engine/shared/library/sharedFoundation/src/shared/ConfigFile.cpp` around line 518
- **Issue:** `delete[] value` triggered "Bad free (1)" (block-chain check failure). Masked by `tryFree`, root cause not found.
- **Fix:** Use the `memory_rejected_free.log` diagnostics described above. The earlier lead (`int valueLength = endValue - beginValue` truncation) is unlikely: it is the length of a single config value, and the buffer is sized and terminated correctly. "Bad free (1)" means the *following* block's header doesn't link back, so look at the next block or at the allocator rather than at this buffer.
- **Risk:** Medium — silent corruption if overrun is real and affects non-debug builds.

### dpvsMemory: `MALLOC` truncates `size_t` to `int`

- **File:** `src/external/3rd/library/vivoxSharedWrapper/../dpvs/implementation/sources/dpvsMemory.cpp` line 475
- **Issue:** `MALLOC(size_t s)` calls `Memory::allocate((int)s)` — truncates 64-bit size to 32-bit. `Memory::allocate` and `Memory::allocateInternal` both take `int sz`. For game-scale allocations (all << 2 GB) this is harmless but is technically broken for x64.
- **Fix:** Change `Memory::allocate` / `Memory::allocateInternal` signatures to `size_t`, propagate through debug guard code. Note the debug path stores `sz` in a `UINT32` field — that cast would remain.
- **Risk:** Low — no real allocation in dpvs approaches 2 GB.

### DebugHelp: `functionTableAccess` truncates 64-bit address

- **File:** `src/engine/shared/library/sharedDebug/src/win32/DebugHelp.cpp`
- **Issue:** `_functionTableLookup(DWORD(dwAddr))` truncates 64-bit `dwAddr` to 32 bits. Stack unwinding may fail for addresses above 4 GB.
- **Fix:** Pass `dwAddr` as `DWORD64` using the correct x64 API alternative.
- **Risk:** Low for correctness (game still runs), but call stacks in error logs may be wrong or incomplete.

### RegistryKey: Dead code

- **File:** `src/engine/shared/library/sharedFoundation/src/win32/RegistryKey.cpp`
- **Issue:** `getProductMachineKey()` and `getProductUserKey()` are defined but never called in the client codebase. Keys created at startup and immediately forgotten.
- **Fix:** Remove subkey creation from `install()`. Verify shared/server repo has no callers first.
- **Risk:** Low for client — zero callers found.

---

## Dead Entries — Safe to Remove from `AdditionalDependencies`

These libs trigger `LNK4272` but have **no corresponding `LNK2001` errors** — nothing in the x64 build references them. Removing them eliminates warnings and brings `/FORCE`/`/SAFESEH:NO` closer to being droppable.

- **Alienbrain:** `NxN_alienbrain_XDK_110_D.lib`, `NxN_alienbrain_XDK_122.lib`, `NxN_alienbrain_XDK_123_D.lib`
- **ATI Compress:** `AtiDXTC.lib`, `ATI_Compress.lib`
- **ATL/MFC VS2005:** `atldload.lib`, `atlsd.lib`, `eafxisd.lib`, `atl.lib`, `EAFXISD.lib`, `MFCM80D.lib`, `MFCM80UD.lib`, `MFCS80D.lib`, `MFCS80UD.lib`, `NafxcWD.lib`, `NAFXISD.lib`, `UafxcWD.lib`, `mfc80d.lib`, `mfc80ud.lib`, `mfcdload.lib`, `mfcs80d.lib`, `mfcs80ud.lib`, `nafxcwd.lib`, `nafxisd.lib`, `uafxcwd.lib`
- **Bink:** `binkw32.lib`
- **Deja Insight:** `DejaDLL.Win32.lib`, `DejaLib.Win32.lib`
- **lgLcd (Logitech):** `lgLcd.lib` *(guarded out of the build on x64 this session — confirm it can be dropped from `AdditionalDependencies` for x64 configs entirely)*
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
- **Video Capture:** `AudioCapture.lib`, `CaptureCommon_debug/release.lib`, `ImageCapture_debug/release.lib`, `picn20md.lib`, `picn20m.lib`, `Smart_debug/release.lib`, `SoeUtil_debug/release.lib`, `VideoCapture_debug/release.lib`, `ZlibUtil_debug/release.lib` *(removed from `SwgClient` x64 `AdditionalDependencies` on 2026-12-27; `SwgVideoCapture.cpp` is compiled out on x64)*
- **Vivox:** `vivoxsdk.lib`, `vivoxplatform.lib` *(loaded dynamically now)*
- **zlib (external win32):** `src/external/3rd/library/zlib/lib/win32/zlib.lib` *(compiled x64 version in `src/compile/x64/zlib/` is used instead)*
- **libsndfile-1.lib** *(Vivox dependency — revisit once Vivox is properly ported)*
