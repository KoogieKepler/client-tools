// ======================================================================
//
// OsNewDel.cpp
//
// Copyright 2002 Sony Online Entertainment
//
// ======================================================================

#include "sharedMemoryManager/FirstSharedMemoryManager.h"
#include "sharedMemoryManager/OsNewDel.h"

// Disable "unreferenced parameter" warning for debug overloads
#pragma warning(disable: 4100)

// ----------------------------------------------------------------------
// Local wrapper for MemoryManager::allocate()
// (historically used by the old asm versions)
static inline void* localAllocate(size_t size, uint32 owner, bool array, bool leakTest)
{
    return MemoryManager::allocate(size, owner, array, leakTest);
}

// ----------------------------------------------------------------------
// operator new overloads
// ----------------------------------------------------------------------

void* __cdecl operator new(size_t size, MemoryManagerNotALeak)
{
    return MemoryManager::allocate(size, 0, false, false);
}

void* __cdecl operator new(size_t size)
{
    return MemoryManager::allocate(size, 0, false, true);
}

void* __cdecl operator new[](size_t size)
{
    return MemoryManager::allocate(size, 0, true, true);
}

void* __cdecl operator new(size_t size, const char* file, int line)
{
    UNREF(file);
    UNREF(line);
    return MemoryManager::allocate(size, 0, false, true);
}

void* __cdecl operator new[](size_t size, const char* file, int line)
{
    UNREF(file);
    UNREF(line);
    return MemoryManager::allocate(size, 0, true, true);
}

// ----------------------------------------------------------------------
// operator delete overloads (C++14-compliant, noexcept)
//
// All four delete overloads use tryFree() + isPointerFromOurHeap() for the
// same reason: MemoryManager::free() crashes with DEBUG_FATAL("Bad free")
// if the block-chain check fails, which can happen for:
//   - Interior/embedded pointers (e.g. MSVC STL sentinels stored inside a
//     larger MemoryManager allocation that was never independently new'd).
//   - Pointers whose block headers were corrupted by adjacent overruns.
//
// tryFree() validates the block chain before committing to free.  If it
// returns false, isPointerFromOurHeap() decides the fallback:
//   - In our heap  → embedded/corrupt storage; silently drop (no-op).
//   - Not in heap  → CRT-allocated pointer; route to ::free().
// ----------------------------------------------------------------------

void __cdecl operator delete(void* pointer) noexcept
{
    if (!pointer) return;
    if (!MemoryManager::tryFree(pointer, false))
        if (!MemoryManager::isPointerFromOurHeap(pointer))
            ::free(pointer);
}

void __cdecl operator delete[](void* pointer) noexcept
{
    if (!pointer) return;
    if (!MemoryManager::tryFree(pointer, true))
        if (!MemoryManager::isPointerFromOurHeap(pointer))
            ::free(pointer);
}

// C++14 sized-delete overloads.
//
// In x64 debug builds, MSVC's STL may call sized delete for objects that were
// allocated by the CRT's own internal heap (not via global operator new / MemoryManager).
// The most common case is the debug iterator-tracking infrastructure (_Container_proxy
// singletons or similar). Before this override existed, MSVC's built-in sized-delete
// implementation handled CRT-heap pointers correctly. Now that we intercept sized delete
// we must detect and route non-MemoryManager pointers back to the CRT's own free().
//
// Sized-delete routing:
//   1. tryFree() validates that ptr is a proper MemoryManager allocation boundary
//      (range check + block-chain integrity) and frees it if so.
//   2. If tryFree() returns false the pointer is NOT a valid MM allocation start.
//      Two sub-cases:
//      a) ptr IS within our VirtualAlloc heap (isPointerFromOurHeap) — it is
//         embedded/interior storage (e.g. MSVC STL _Hash_vec sentinel, SSO buffer)
//         that was never independently allocated.  No-op: the memory belongs to a
//         larger MM block and will be freed when that block is freed.
//      b) ptr is NOT in our heap — it came from the CRT allocator.  Route to ::free().
//
// We cannot use _CrtIsValidHeapPointer() for the CRT check because HeapValidate
// (called internally) triggers an RtlValidateHeap breakpoint on VirtualAlloc memory.
// isPointerFromOurHeap() is a pure address-range walk — safe on any pointer.

void __cdecl operator delete(void* pointer, size_t) noexcept
{
    if (!pointer)
        return;
    if (!MemoryManager::tryFree(pointer, false))
        if (!MemoryManager::isPointerFromOurHeap(pointer))
            ::free(pointer);
}

void __cdecl operator delete[](void* pointer, size_t) noexcept
{
    if (!pointer)
        return;
    if (!MemoryManager::tryFree(pointer, true))
        if (!MemoryManager::isPointerFromOurHeap(pointer))
            ::free(pointer);
}

// Debug variants (file/line versions) — same tryFree routing as all other overloads.
void __cdecl operator delete(void* pointer, const char* file, int line) noexcept
{
    UNREF(file);
    UNREF(line);

    if (!pointer) return;
    if (!MemoryManager::tryFree(pointer, false))
        if (!MemoryManager::isPointerFromOurHeap(pointer))
            ::free(pointer);
}

void __cdecl operator delete[](void* pointer, const char* file, int line) noexcept
{
    UNREF(file);
    UNREF(line);

    if (!pointer) return;
    if (!MemoryManager::tryFree(pointer, true))
        if (!MemoryManager::isPointerFromOurHeap(pointer))
            ::free(pointer);
}

// ----------------------------------------------------------------------
// Re-enable warnings
// ----------------------------------------------------------------------
#pragma warning(default: 4100)

// ======================================================================
// WARNING: init_seg(compiler) runs this static BEFORE all other statics
// (including MSVC lib-phase globals). It also ensures MemoryManager is
// the LAST object destroyed at shutdown, so leak detection sees all frees.
// NO other static in the codebase should use init_seg(compiler).
// ======================================================================
#pragma warning(disable: 4074)
#pragma init_seg(compiler)
static MemoryManager ms_memoryManagerInstance;