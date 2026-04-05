// ======================================================================
//
// MemoryManagerHook.cpp
// copyright 1998 Bootprint Entertainment
// copyright 1998 Sony Online Entertainment
//
// ======================================================================

#include "FirstDirect3d9.h"
#include <intrin.h>

#pragma intrinsic(_ReturnAddress)

// ======================================================================

static void * __cdecl localAllocate(size_t size, uintptr_t owner, bool array, bool leakTest)
{
	return MemoryManager::allocate(size, owner, array, leakTest);
}

// ======================================================================

__declspec(noinline) void *operator new(size_t size, MemoryManagerNotALeak)
{
	return localAllocate(size, reinterpret_cast<uintptr_t>(_ReturnAddress()), false, false);
}

// ----------------------------------------------------------------------

__declspec(noinline) void *operator new(size_t size)
{
	return localAllocate(size, reinterpret_cast<uintptr_t>(_ReturnAddress()), false, true);
}

// ----------------------------------------------------------------------

__declspec(noinline) void *operator new[](size_t size)
{
	return localAllocate(size, reinterpret_cast<uintptr_t>(_ReturnAddress()), true, true);
}

// ----------------------------------------------------------------------

__declspec(noinline) void *operator new(size_t size, const char *file, int line)
{
	return localAllocate(size, reinterpret_cast<uintptr_t>(_ReturnAddress()), false, true);
}

// ----------------------------------------------------------------------

__declspec(noinline) void *operator new[](size_t size, const char *file, int line)
{
	return localAllocate(size, reinterpret_cast<uintptr_t>(_ReturnAddress()), true, true);
}

// ----------------------------------------------------------------------

void operator delete(void *pointer)
{
	if (pointer)
		MemoryManager::free(pointer, false);
}

// ----------------------------------------------------------------------

void operator delete[](void *pointer)
{
	if (pointer)
		MemoryManager::free(pointer, true);
}

// ----------------------------------------------------------------------

void operator delete(void *pointer, const char *file, int line)
{
	if (pointer)
		MemoryManager::free(pointer, true);
}

// ----------------------------------------------------------------------

void operator delete[](void *pointer, const char *file, int line)
{
	if (pointer)
		MemoryManager::free(pointer, true);
}

// ======================================================================
