#ifndef _MEMORY_H_
#define _MEMORY_H_

#include <stdint.h>
#include "Alloc.h"
#include "LinAlloc.h"
#include "MemBlock.h"

class MemoryManager
{
public:
	static LinearAllocator pageAllocator;
	static MallocWrapper interfaceAllocator;

	static MemBlockAllocator pageBlockAllocator;

	static void GenerateMemoryReport(char* outString);

	// Stack use measurement: fill once at start-up, then report the bytes never touched
	static void FillUnusedStack();
	static unsigned GetStackHeadroom();
	static unsigned GetStackSize();
	static long GetConventionalMemoryAvailableKB();
};


#endif
