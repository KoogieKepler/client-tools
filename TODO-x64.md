# x64 Migration — TODO

Outstanding items from the x64 upgrade work. Fixed items have been removed; `git log` has the details. Per the branch goal, only core game, rendering and networking need to work on x64.

---

## Open Runtime Issues

### Stormtrooper fire animation is sometimes null (tutorial combat) — low priority

- **Log:** `tried to detach non-attached object/weapon/ranged/carbine/shared_carbine_e11.iff`, then `Got null animation for attacker's action from script [playback/fire_projectiles.pst]` and `FireSetupActionTemplate: failed to retrieve fire-related info`.
- **Assessment:** happens while the trooper swaps weapons; most likely a timing glitch in the original game rather than an x64 bug. The combat action then expires after 10 seconds, which no longer crashes (`79690b741`).
- **Check (if it bothers us):** whether the Win32 client shows the same warnings in the same fight.

### Chat room with id 0 — fixed server-side, verify in game

- **Log:** `Inserted a room with zero id: 0, SWG.swg.system`, then `received ChatOnEnteredRoom but room [0] doesn't exist on client`.
- **Fix:** stationapi `6d1833b`, rebuilt in the container. Confirm the warnings are gone on the next login.

### "110 warnings logged" at exit

- **What it is:** the count of every `WARNING` in the session, from `SetupSharedFoundation.cpp:299` (`GetNumberOfWarnings()`, flags `RF_print | RF_log | RF_dialog`), so it can also pop up a dialog.
- **Source:** mostly data warnings that the Win32 client prints too: `ship_components.tab` heron QA rows, commodities alias notes, missing mahjong/knowledgebase tables, duplicate expertise rows, `undead` moods and socials, invalid StringIds, NPE `tutorial` environment/snapshot/nebula files, `c3po.sat` animation resolver entries, sound attach failures (audio is off on x64). Plus Bink and NPClient load failures.
- **Check:** whether the Win32 client prints the `Hairstyles: No PTMP form for 'object/creature/player/shared_<species>_<gender>.iff'` warnings on the character creation screen. If it doesn't, the hairstyle/PTMP template reader is a 64-bit suspect. Optionally drop `RF_dialog` from the summary.
- **Not a problem:** the `X3206 implicit truncation of vector type` lines are compiler warnings from the D3DX shader compiler on SOE's HLSL sources. Rendering is correct.

### Retests

- **Container deltas** after the archive count fix (`d76442a40`): the space jump is confirmed. Still worth a pass over inventory, buffs, skills, waypoints and quests, since every container count path changed.
- **Wire timestamps:** buff builder (Entertainer buffs), image designer and the chat log request now send and read 32-bit start times, as the server does. They read 8 bytes before, which broke those messages.
- **Hardpoint animation events:** footstep and hit effects now get a real hardpoint name. Watch for effects appearing on the right hand, weapon or feet.

---

## Mirror Shared Fixes in the Server Repo (`src` fork)

These files are also built by the server (`swg-main/src`), so the same fixes need to go there:

- `archive/AutoDeltaMap.h`: `onErase` used a dangling key reference (`e32563245`).
- `sharedDebug/PixCounter.cpp`: counters used after static destruction (`996c6604c`).
- `sharedMath/Transform.cpp`: SSE `multiply` translation lane (`7824afc04`).
- `sharedGame/TextManager.cpp` and `sharedDebug/RemoteDebug.cpp`: `npos` held in 32-bit variables (`a26f5d55d`).
- `sharedUtility/DataTableWriter.cpp`: `erase()` iterator invalidation (`79690b741`).
- `archive/AutoDeltaSet.h`: `setOnErase`/`setOnInsert` stored the inherited `owner` member instead of the parameter (`d76442a40`). Check whether the server copy has the same rename.

Optional, log text only: the printf format fixes in the shared files `SetupSharedFoundation.cpp`, `DataLint.cpp`, `MatchMakingId.cpp` and `LocalizedStringTableReaderWriter.cpp` (the last one also logged the wrong id for a duplicate name).

The server's `archive` library has diverged from this one: it already writes counts with its own `ArchiveCount::fromSize`. So the `size_t` count fix in `d76442a40` doesn't need copying, and the other archive fixes above have to be merged by hand rather than copied file for file.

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

So far several original SOE bugs have surfaced, exposed by the checked Debug STL: a use-after-free (`AutoDeltaMap`), off-by-one indexing (`UITextStyle`), an erased iterator (`CuiCombatManager`) and a `CrcLowerString` built from itself (`GameAnimationMessageCallback`, found by the format audit). Three real 64-bit bugs have also turned up: `npos` truncation, a hand-ported SSE translation lane, and a `size_t` archive overload that also matched `uint64` on Win64 and read 64-bit network fields as 4 bytes (the space crash). More are likely. SWG's `MemoryManager` takes over all `new`/`delete` (`OsNewDel.cpp`), reuses freed blocks quickly and hides bad frees (`tryFree`), so dangling reads usually return plausible stale data. Do these in order:

1. **AddressSanitizer build (highest value).** Add an x64 configuration with `/fsanitize=address`.
   - Needs a build switch that routes `new`/`delete` to the CRT, bypassing the `OsNewDel.cpp` overrides and `MemoryManager`. Check whether the old `DISABLE_MEMORY_MANAGER` path still builds.
   - ASan is incompatible with `/RTC1`, `/ZI` and incremental linking, so make it a separate configuration.
   - Expect a 2–3× slowdown.
2. **Full page heap (fallback, needs the switch from step 1):** `gflags /p /enable SwgClient_d.exe /full`.
3. **Targeted audits (sanitizers won't find these):**
   - **Serialisation (done 2026-12-29):** compared every shared message and archive library with the server.
     - `long` is 4 bytes on Win64 and matches the server's `int32_t`/`uint32_t`. Nothing archives a pointer.
     - `time_t` was the one mismatch (buff builder, image designer, chat log). It now goes through `NetworkMessageTimestamp`, as on the server.
     - The `size_t` overloads are gone; use `putSize`/`getSize` for 32-bit counts. New message fields must use fixed-width types.
     - A `GameNetworkConnection` parse failure logs the message name and a hex dump.
   - **`npos` in 32-bit variables:** search for `(unsigned|uint32|DWORD)\s+\w+\s*=.*\.find` and for `static_cast<unsigned>(…) [!=]= …npos`. A `C4267` warning on a `find()` line is the tell. Not fixed: `CoreWeaponExporterTool.cpp:420,1003` (a tool, not the client).
   - **Container erase in loops:** `erase(it)` followed by a use of `it`. The single-line `erase(it); ++it;` form is fixed everywhere. Variants where the increment is in a `for` header or further down the loop body have not been searched.
   - **Hand-ported asm → intrinsics:** compare any other port from `d09aecb6a` against the original asm, or test it against the C++ fallback.
   - **Pointer↔integer casts:** none left in the client build. Watch for new `C4311`/`C4312`/`C4302` warnings.
   - **x64-only code paths:** search for `_M_IX86`, `_WIN64`, `__asm` and `TRY_FOR_SSE`. Fallbacks that x86 never ran are untested.
4. **Static analysis:** MSVC `/analyze` lifetime checks (`C26815`/`C26816`) per library, starting with `archive`, `sharedFoundation` and `clientGame`.
5. **Playtest checklist:** login → galaxy → character creation (every species, gender, outfit, hair, slider) → create → tutorial (quest journal, combat) → move/run/jump → chat → open the main UI windows → logout/exit.

---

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

## Dead Library Entries in Tool Projects

The x86-only and unused libraries (Alienbrain, ATI, ATL/MFC 8, Bink, Deja, lgLcd, libMozilla, Maya, NvTriStrip, Perforce, Qt 3/4, SOE Platform, StationAPI, TinyXML, unicows, Vivox SDK) and their library folders are gone from the `SwgClient` x64 configurations. The tool projects (editors, exporters, `SwgGodClient` and so on) still carry the same copied list in every configuration. Clean them up only if a tool is ever ported to x64; some, such as `MayaExporter` and the Qt editors, really do use part of it.
