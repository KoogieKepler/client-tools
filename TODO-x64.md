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

## Precompiled Binary Dependencies — x64 Availability

The following static libs are consumed as precompiled binaries (no source built in `swg.sln`). All are Win32-only unless noted. They are grouped by urgency for the x64 upgrade.

### Critical — Game Client Runtime, No x64 Binary

These are required at link time for `SwgClient.exe` and have no x64 version on disk.

| Library | File(s) | Location | Notes |
|---------|---------|----------|-------|
| **Bink Video** | `binkw32.lib` | `src/external/3rd/library/bink/lib/win32/` | RAD Game Tools commercial. Need x64 DLL+import lib from RAD or swap codec. |
| **Miles Sound System** | `Mss32.lib` | `src/external/3rd/library/miles*/lib/win/` | RAD Game Tools commercial. Need x64 MSS from RAD or replace with OpenAL/XAudio2. |
| **Vivox VoIP SDK** | `vivoxplatform.lib`, `vivoxsdk.lib`, `libsndfile-1.lib` | `src/external/3rd/library/vivox/lib/` | Platform/SDK binaries only. `vivoxSharedWrapper` has source and a vcxproj. |
| **SOE Platform / ChatAPI** | `Base.lib`, `Base_vchat.lib`, `ChatAPI.lib`, `ChatMono.lib`, `CommodityAPI.lib`, `Network.lib`, `NetworkSupport.lib`, `TcpLibrary.lib`, `VChatAPI.lib`, `monapi.lib`, `rdp.lib`, `dbgutil.lib` | `src/external/3rd/library/soePlatform/libs/Win32-{Debug,Release}/` | SOE internal SDK — no source. Win32-Debug / Win32-Release variants only. Likely replaceable with open SWGSource platform libs. |
| **StationAPI** | `989crypt.lib` | `src/external/3rd/library/stationapi/` | Binary only. Has C source stubs alongside it but the crypto lib itself has no source. |
| **ATI Texture Compression** | `AtiDXTC.lib`, `ATI_Compress.lib` | `src/external/3rd/library/atiDxtc/`, `ati_compress/` | Used by clientGraphics for DXT compression. AMD released open-source Compressonator as a replacement. |

### Rebuild from Source — Open Source, Win32 Build Included

These are precompiled but open-source; they can be rebuilt for x64.

| Library | File(s) | Location | Notes |
|---------|---------|----------|-------|
| **NvTriStrip** | `NvTriStrip.lib` | `src/external/3rd/library/nvtristrip/` | NVIDIA open source. Header + lib only. Rebuild or inline the source. |
| **libxml2** | `libxml2-win32-debug.lib`, `libxml2-win32-release.lib` | `src/external/3rd/library/libxml2-2.6.7.win32/lib/` | Open source. Upgrade to current libxml2 and build x64. |
| **PCRE** | `libpcre.a` | `src/external/3rd/library/pcre/4.1/win32/lib/` | Open source. PCRE2 is current; rebuild for x64 or switch to `std::regex`. |
| **DPVS** | `dpvs.lib` | Built to `src/compile/win32/dpvs/` | Has `dpvs.vcxproj` at `src/external/3rd/library/dpvs/implementation/msvc8/`. x64 output dir exists — build the vcxproj for x64. |

### Already Has x64

| Library | x64 Path |
|---------|---------|
| `jpeg.lib` | `src/external/3rd/library/libjpeg/lib/x64/jpeg.lib` |
| DirectX 9 (`d3d9`, `d3dx9`, `ddraw`, `dxguid`, `DxErr`) | `src/external/3rd/library/directx9/lib/x64/` |
| Windows SDK (`ws2_32`, `winmm`, `mswsock`, `dinput8`, `dsound`, `dsetup`, `legacy_stdio_definitions`) | Provided by Windows SDK — always x64 |

### Tool-Only — Lower Priority

These are referenced by `SwgClient.vcxproj` but are only exercised by editor/tool projects, not by the game client at runtime. Address after the client links cleanly.

| Group | Libs | Notes |
|-------|------|-------|
| Maya SDK | `Foundation.lib`, `Image.lib`, `OpenMaya*.lib`, `libMDtAPI.lib`, `libMocap.lib`, `cg.lib`, `cgGL.lib`, `Cloth.lib`, `libfbxfilesdk.lib`, OpenEXR (`libHalf`, `libIex`, `libIlmImf`, `libImath`) | Asset pipeline tools only. Multiple Maya versions (4/5/7/8). |
| Qt 3.3.4 + 4.1.0 | `qt-mt334.lib`, `QtCored4.lib`, and ~90 others | Tool UI framework only. Qt 4 still ships x86 libs. Qt 6 would be the x64 path. |
| ATL/MFC VS2005 | `mfc80d.lib`, `mfc80ud.lib`, `atl.lib`, and ~20 others | Tool UI. Supplied from `src/external/3rd/library/atlmfc/`. Modern VS provides x64 ATL/MFC. |
| Video Capture | `VideoCapture*.lib`, `ImageCapture*.lib`, `AudioCapture.lib`, `CaptureCommon*.lib`, `Smart*.lib`, `SoeUtil*.lib`, `ZlibUtil*.lib`, `picn20m*.lib` | Internal SOE capture tooling. No source. |
| TinyXML | `tinyxmld.lib`, `tinyxmld_STL.lib` | Has source at `src/external/3rd/library/tinyxml/`. Rebuild for x64. |
| Deja Insight | `DejaDLL.Win32.lib`, `DejaLib.Win32.lib` | Debug/profiling tool. Win32-specific name; check if x64 build is available from vendor. |
| Logitech LCD | `lgLcd.lib` | G-series keyboard LCD display integration. Likely unused. |
| Alienbrain | `NxN_alienbrain_XDK_110_D.lib`, `NxN_alienbrain_XDK_122.lib`, `NxN_alienbrain_XDK_123_D.lib` | Deprecated asset VCS. Can be removed. |

### Deprecated — Remove, Do Not Port

| Library | File(s) | Reason |
|---------|---------|--------|
| libMozilla | `nspr4.lib`, `plc4.lib`, `profdirserviceprovider_s.lib`, `xpcom.lib`, `xul.lib` | In-game browser removed per project policy. |
| Perforce | `libclient.lib`, `librpc.lib`, `libsupp.lib` | Deprecated per project policy. |
| `unicows.lib` | `ms_unicode/unicows.lib` | Win9x Unicode shim — irrelevant on x64 Windows. |

---

## Notes
- All items here are diagnostic/tooling quality issues, not runtime correctness blockers.
- The allocator's block chain, size constants, and free/allocate logic are already self-consistent on x64 (use `sizeof()` and typed pointers).
