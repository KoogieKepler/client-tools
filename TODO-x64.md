# x64 Migration — Low Priority TODO

Items identified during x64 upgrade work that are non-blocking but worth revisiting.

---

## MemoryManager

### Owner address truncation in `AllocatedBlock`
- **File:** `src/engine/shared/library/sharedMemoryManager/src/shared/MemoryManager.cpp`
- **Issue:** `m_owners` array stores caller addresses as `uint32`. On x64 these are silently truncated to the low 32 bits, so leak reports show wrong/missing symbols.
- **Fix:** Change stored type to `uintptr_t`. Remove the `static_cast<uint32>` truncation casts added to the `owners[]` arrays in `allocate`. `sizeof(AllocatedBlock)` and `cms_allocatedBlockSize` will recompute automatically via `sizeof()`.
- **Risk:** Low — contained to AllocatedBlock layout. Only affects diagnostic output, not allocator correctness.

### Investigate ZlibCompressor "Bad free (2)" root cause
- **File:** `src/engine/shared/library/sharedMemoryManager/src/shared/MemoryManager.cpp`, triggered from `ZlibCompressor::install` → `std::vector<void*>::_Emplace_reallocate` → `std::allocator::deallocate`
- **Issue:** `allocatedBlock->getPrevious()->getNext() != allocatedBlock` — the backward chain of a `std::vector<void*>` backing-buffer block is corrupted before the vector grows and frees the old buffer. `tryFree` previously only checked the forward link (Bad free 1) so it called `MemoryManager::free` which then crashed on the backward check (Bad free 2). Fixed by extending `tryFree` to also range-check `m_previous` and verify the backward link — if either fails, `tryFree` returns false and the delete operator no-ops the block.
- **Fix:** Run with guard bands enabled and reproduce to find which adjacent allocation overwrites the header of the `std::vector<void*>` buffer. Check any `char[]`/`int[]` allocations sized near the vector's initial capacity buffer that might be written past their end.
- **Risk:** Medium — the backward-link corruption may indicate a real buffer overrun that could affect other allocations beyond this one.

### Investigate ConfigFile "Bad free (1)" root cause
- **File:** `src/engine/shared/library/sharedFoundation/src/shared/ConfigFile.cpp` around line 518
- **Issue:** `delete[] value` triggered "Bad free (1)" (block-chain check failure) in `MemoryManager::free`. Masked by routing all delete operators through `tryFree`, but the underlying cause (likely an adjacent-block buffer overrun corrupting the block header) was not found.
- **Fix:** Run with guard bands enabled and/or use a heap checker to find the overrun. Check `int valueLength = endValue - beginValue` casts (`ptrdiff_t` → `int` truncation on x64) as a starting point.
- **Risk:** Medium — silent corruption if the overrun is real and affects non-debug builds.

---

## DebugHelp

### `functionTableAccess` truncates 64-bit address
- **File:** `src/engine/shared/library/sharedDebug/src/win32/DebugHelp.cpp`
- **Issue:** `_functionTableLookup(DWORD(dwAddr))` truncates the 64-bit `dwAddr` to 32 bits before the lookup. Stack unwinding may fail for addresses above 4 GB.
- **Fix:** Pass `dwAddr` directly (as `DWORD64`) if the lookup function accepts it, or find the correct x64 API alternative.
- **Risk:** Low for correctness (game still runs), but call stacks in error logs may be wrong or incomplete for high-address frames.

---

## RegistryKey

### productMachineKey / productUserKey appear to be dead code
- **File:** `src/engine/shared/library/sharedFoundation/src/win32/RegistryKey.cpp`
- **Issue:** `getProductMachineKey()` and `getProductUserKey()` are defined but never called anywhere in the client codebase. The keys are created at startup and immediately forgotten. The only other consumer is `#if USE_REGISTRY_EXECUTION_STATISTICS` which is compiled out.
- **Fix:** Remove the subkey creation from `install()` entirely, or at minimum verify the server/tools repos don't use these accessors before removing.
- **Risk:** Low for client — zero callers found. Check shared repo first.

---

---

## Precompiled Binary Dependencies — x64 Audit (Confirmed via Build Log)

Analysed using `/VERBOSE` linker output from a `Debug|x64` build of `SwgClient`.

### How the build currently "succeeds"

Every Win32-only `.lib` triggers `LNK4272` (machine type 'x86' conflicts with 'x64'). The linker rejects them and cannot resolve any symbols from them. Where those symbols are referenced, `LNK2001` unresolved external errors are produced. `/FORCE` converts all of these errors to warnings and produces the `.exe` anyway. `/SAFESEH:NO` suppresses the resulting exception-table inconsistency. The executable is built but contains dangling function pointers that will crash on first call.

**The only external precompiled lib that links correctly is `dpvs.lib`**, loaded from `src\compile\x64\dpvs\Debug\dpvs.lib` (built from source via `dpvs.vcxproj`).

### Critical — Real LNK2001 Errors Masked by /FORCE

These libs have symbols actively referenced by x64 object code. Calling into them at runtime will crash immediately.

| Library | Unresolved Symbols (source) | Impact |
|---------|----------------------------|--------|
| **Miles Sound System** `Mss32.lib` | Hundreds of `AIL_*` functions in `clientAudio.lib(Audio.obj)`, `clientAudio.lib(SoundObject3d.obj)` | All game audio dead — `Audio::install()`, playback, 3D positioning, streaming all crash |
| **Vivox VoIP SDK** `vivoxplatform.lib`, `vivoxsdk.lib` | Dozens of `vx_*` functions in `clientUserInterface.lib(CuiVoiceChatManager.obj)` | Voice chat crashes on any VoIP call |
| **vivoxSharedWrapper** `vivoxSharedWrapper_Debug.lib` | `shVivoxDll`, `sGetKeyState`, `sReleaseVivoxSystemMutex` in `CuiVoiceChatManager.obj` | Same — wrapper glue missing; has source, can be rebuilt for x64 |

**Fix required:** Miles needs an x64 `Mss32.lib` from RAD Game Tools, or replace with XAudio2/OpenAL. Vivox needs x64 SDK binaries (or the Vivox integration can be disabled if voice chat is not required).

### Dead Entries — Safe to Remove from AdditionalDependencies

These libs trigger `LNK4272` but have **no corresponding LNK2001 errors** — nothing in the x64 build references them. Removing them from `AdditionalDependencies` has no effect on the binary; it just eliminates the warnings and allows `/FORCE` and `/SAFESEH:NO` to eventually be dropped.

- Alienbrain: `NxN_alienbrain_XDK_110_D.lib`, `NxN_alienbrain_XDK_122.lib`, `NxN_alienbrain_XDK_123_D.lib`
- ATI compress: `AtiDXTC.lib`, `ATI_Compress.lib`
- ATL/MFC VS2005: `atldload.lib`, `atlsd.lib`, `eafxisd.lib`, `atl.lib`, `EAFXISD.lib`, `MFCM80D.lib`, `MFCM80UD.lib`, `MFCS80D.lib`, `MFCS80UD.lib`, `NafxcWD.lib`, `NAFXISD.lib`, `UafxcWD.lib`, `mfc80d.lib`, `mfc80ud.lib`, `mfcdload.lib`, `mfcs80d.lib`, `mfcs80ud.lib`, `nafxcwd.lib`, `nafxisd.lib`, `uafxcwd.lib`
- Bink: `binkw32.lib`
- Deja Insight: `DejaDLL.Win32.lib`, `DejaLib.Win32.lib`
- libMozilla: `nspr4.lib`, `plc4.lib`, `profdirserviceprovider_s.lib`, `xpcom.lib`, `xul.lib`
- libxml2: `libxml2-win32-debug.lib`, `libxml2-win32-release.lib`
- Logitech LCD: `lgLcd.lib`
- Maya SDK: `Foundation.lib`, `Image.lib`, `libMDtAPI.lib`, `libMocap.lib`, `OpenMaya.lib`, `OpenMayaAnim.lib`, `OpenMayaFX.lib`, `OpenMayaRender.lib`, `OpenMayaUI.lib`, `libMDtApi.lib`, `libmocap.lib`, `cg.lib`, `cgGL.lib`, `Cloth.lib`, `IMF.lib`, `libfbxfilesdk.lib`, `libHalf.lib`, `libIex.lib`, `libIlmImf.lib`, `libImath.lib`
- NvTriStrip: `NvTriStrip.lib`
- PCRE: `libpcre.a`
- Perforce: `libclient.lib`, `librpc.lib`, `libsupp.lib`
- Qt 3.3.4 + 4.1.0: `qt-mt334.lib`, `qtmain.lib`, `qui.lib`, and all ~90 Qt plugin libs
- SOE Platform: `Base.lib`, `Base_vchat.lib`, `ChatAPI.lib`, `ChatMono.lib`, `CommodityAPI.lib`, `dbgutil.lib`, `monapi.lib`, `Network.lib`, `rdp.lib`, `TcpLibrary.lib`, `VChatAPI.lib`
- StationAPI: `989crypt.lib`
- TinyXML: `tinyxmld.lib`, `tinyxmld_STL.lib`
- unicows: `unicows.lib`
- Video Capture: `AudioCapture.lib`, `CaptureCommon_debug/release.lib`, `ImageCapture_debug/release.lib`, `picn20md.lib`, `picn20m.lib`, `Smart_debug/release.lib`, `SoeUtil_debug/release.lib`, `VideoCapture_debug/release.lib`, `ZlibUtil_debug/release.lib`
- zlib (external win32): `src/external/3rd/library/zlib/lib/win32/zlib.lib` *(compiled x64 version in `src/compile/x64/zlib/` is used instead)*
- `libsndfile-1.lib` *(Vivox dependency — only needed once Vivox is fixed)*

---

## Notes
- All items here are diagnostic/tooling quality issues, not runtime correctness blockers.
- The allocator's block chain, size constants, and free/allocate logic are already self-consistent on x64 (use `sizeof()` and typed pointers).
