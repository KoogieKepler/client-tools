// ======================================================================
//
// MemoryManager.h
// Portions copyright 1998 Bootprint Entertainment
// Portions copyright 2002 Sony Online Entertainment
// All Rights Reserved
//
// ======================================================================

#ifndef INCLUDED_MemoryManager_H
#define INCLUDED_MemoryManager_H

// ======================================================================

#include "../../../../../../engine/shared/library/sharedDebug/include/public/sharedDebug/DebugHelp.h"

// ======================================================================

#include <new>
#include "../../../../../../engine/shared/library/sharedMemoryManager/include/public/sharedMemoryManager/OsNewDel.h"

// ======================================================================
// Memory manager class.
//
// This class API is multi-thread safe.
//
// This class provides extensive debugging features for applications, including
// overwrite guard bands, initialize pattern fills, free pattern fills, and 
// memory tracking.

class MemoryManager
{
public:

	MemoryManager();
	~MemoryManager();

	static void            setLimit(int megabytes, bool hardLimit, bool preallocate);
	static size_t          getLimit();
	static bool            isHardLimit();

	static void            registerDebugFlags();
	static void            debugReport();
	static void            debugReportMap();
	static bool            reportToFile(const char * fileName, bool leak);

	static int             getCurrentNumberOfAllocations();
	static size_t   getCurrentNumberOfBytesAllocated(const int processId = 0);
	static size_t          getCurrentNumberOfBytesAllocatedNoLeakTest();
	static int             getMaximumNumberOfAllocations();
	static size_t		   getMaximumNumberOfBytesAllocated();
	static size_t          getSystemMemoryAllocatedMegabytes();

#ifndef _WIN32
	static int             getProcessVmSizeKBytes(const int processId = 0);
#endif

	static DLLEXPORT void *allocate(size_t size, uintptr_t owner, bool array, bool leakTest);
	static DLLEXPORT void  free(void *pointer, bool array);
	static DLLEXPORT void  own(void *pointer);
	static void *          reallocate(void *userPointer, size_t newSize);

	// Attempts to free ptr via MemoryManager if it is a currently-live
	// MemoryManager allocation.  Returns true if the free was performed.
	// Returns false if ptr is not in our heap, not a valid allocation start,
	// or if MemoryManager is not installed — in all those cases the caller
	// should route ptr to ::free().
	//
	// Safe to call on ANY pointer: all address validation is done before any
	// pointer dereference, so non-MemoryManager pointers never crash.
	static bool            tryFree(void * ptr, bool array) noexcept;
	static bool            isPointerFromOurHeap(void const * ptr) noexcept;

	static void            verify(bool guardPatterns, bool freePatterns);
	static void            setReportAllocations(bool reportAllocations);
	static void            report();

private:

	// disabled
	MemoryManager(MemoryManager const &);
	MemoryManager &operator =(MemoryManager const &);
};

// ======================================================================

#ifdef _DEBUG
	#define MEM_OWN(a) MemoryManager::own(a)
#else
	#define MEM_OWN(a) UNREF(a)
#endif

// ======================================================================

#endif
