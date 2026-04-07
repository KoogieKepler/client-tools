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
// ----------------------------------------------------------------------

void __cdecl operator delete(void* pointer) noexcept
{
    if (pointer)
        MemoryManager::free(pointer, false);
}

void __cdecl operator delete[](void* pointer) noexcept
{
    if (pointer)
        MemoryManager::free(pointer, true);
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
// We use MemoryManager::isPointerFromOurHeap() rather than _CrtIsValidHeapPointer()
// because HeapValidate (called internally by _CrtIsValidHeapPointer) triggers an
// RtlValidateHeap breakpoint when passed a pointer from our VirtualAlloc-backed heap.
// isPointerFromOurHeap() is a pure address-range check — safe on any pointer.

void __cdecl operator delete(void* pointer, size_t) noexcept
{
    if (!pointer)
        return;
    if (MemoryManager::isPointerFromOurHeap(pointer))
        MemoryManager::free(pointer, false);
    else
        ::free(pointer);
}

void __cdecl operator delete[](void* pointer, size_t) noexcept
{
    if (!pointer)
        return;
    if (MemoryManager::isPointerFromOurHeap(pointer))
        MemoryManager::free(pointer, true);
    else
        ::free(pointer);
}

// Debug variants (file/line versions)
void __cdecl operator delete(void* pointer, const char* file, int line) noexcept
{
    UNREF(file);
    UNREF(line);

    if (pointer)
        MemoryManager::free(pointer, false);
}

void __cdecl operator delete[](void* pointer, const char* file, int line) noexcept
{
    UNREF(file);
    UNREF(line);

    if (pointer)
        MemoryManager::free(pointer, true);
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