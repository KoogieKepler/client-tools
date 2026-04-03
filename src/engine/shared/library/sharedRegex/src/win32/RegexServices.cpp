// ======================================================================
//
// RegexServices.cpp
// Copyright 2003 Sony Online Entertainment, Inc.
// All Rights Reserved.
//
// ======================================================================

#include "sharedRegex/FirstSharedRegex.h"
#include "sharedRegex/RegexServices.h"

// ======================================================================

static void * __cdecl localAllocate(size_t size, uintptr_t owner, bool array, bool leakTest)
{
	return MemoryManager::allocate(size, owner, array, leakTest);
}

#if defined(_M_IX86) // 32 bit x86

static __declspec(naked) void* regexAllocate(size_t)
{
    __asm
    {
        // Prolog
        push    ebp
        mov     ebp, esp

        // localAllocate(size, returnAddress, false, true)
        push    1                  // leakTest = true
        push    0                  // array    = false

        mov     eax, dword ptr[ebp + 4]  // return address (32-bit on x86)
        push    eax                // owner

        mov     eax, dword ptr[ebp + 8]  // size
        push    eax

        call    localAllocate
		add     esp, 16            // 4 args * 4 bytes - Was this a bug fix?
		// Previously was add esp, 12 - missing 4 bytes for the last argument cleanup
        // pushing four arguments (1, 0, return address, size) which is 16 bytes.

        // Epilog
        mov     esp, ebp
        pop     ebp
        ret
    }
}

#else // x64 (and other non-x86)

#include <intrin.h>

__declspec(noinline) static void* regexAllocate(size_t size)
{
    uintptr_t owner = reinterpret_cast<uintptr_t>(_ReturnAddress());
    return localAllocate(size, owner, false, true);
}

#endif
// ----------------------------------------------------------------------

void *RegexServices::allocateMemory(size_t byteCount)
{
	return regexAllocate(byteCount);
}

// ----------------------------------------------------------------------

void RegexServices::freeMemory(void *pointer)
{
	MemoryManager::free(pointer, false);
}

// ======================================================================
