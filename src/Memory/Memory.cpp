#include <string.h>
#include <malloc.h>
#include "Memory.h"
#ifdef _DOS
#include <dos.h>
#include "../DOS/EMS.h"
#include "../DOS/XMS.h"
extern EMSManager ems;
extern XMSManager xms;

unsigned int GetMemFreeKB(void);

#pragma aux GetMemFreeKB = \
    "mov ah, 48h"    /* DOS: Allocate Memory Block */ \
    "mov bx, 0FFFFh" /* Request impossible amount */ \
    "int 21h"        /* Call DOS; BX returns max paragraphs */ \
    "mov ax, bx"     /* Move paragraphs to AX */ \
    "mov cl, 6"      /* Prepare to shift by 6 bits */ \
    "shr ax, cl"     /* AX = AX / 64 (converts paragraphs to KB) */ \
    value [ax]       \
    modify [ax bx cl]; 

// The unused part of the stack is filled with this at start-up so that the deepest use can be measured
#define STACK_FILL 0xa5

extern "C" unsigned _STACKLOW;
extern "C" unsigned _STACKTOP;

static uint16_t GetSP(void);
#pragma aux GetSP = "mov ax, sp" value [ax];

static uint16_t GetSS(void);
#pragma aux GetSS = "mov ax, ss" value [ax];

#endif

// Objects made with new start out cleared. Several constructors leave members unset, which
// went unnoticed in emulators that start with zeroed memory but breaks on real machines
void* operator new(size_t size)
{
	void* result = malloc(size);
	if (result)
	{
		memset(result, 0, size);
	}
	return result;
}

void* operator new[](size_t size)
{
	return operator new(size);
}

void operator delete(void* ptr)
{
	free(ptr);
}

void operator delete[](void* ptr)
{
	free(ptr);
}

LinearAllocator MemoryManager::pageAllocator;
MallocWrapper MemoryManager::interfaceAllocator;
MemBlockAllocator MemoryManager::pageBlockAllocator;

void MemoryManager::GenerateMemoryReport(char* outString)
{
#ifdef _DOS
//	int DOSavailable = 0;
//	union REGS inreg, outreg;
//	inreg.x.ax = 0x4800;
//	inreg.x.bx = 0;
//	intdos(&inreg, &outreg);
//	DOSavailable = outreg.x.bx / 64;
	int EMSallocated = ems.TotalAllocated() / 1024;
	int EMSused = ems.TotalUsed() / 1024;
	int XMSallocated = xms.TotalAllocated() / 1024;
	int XMSused = xms.TotalUsed() / 1024;
	int DOSavailable = GetConventionalMemoryAvailableKB();
	int swapUsed = MemoryManager::pageBlockAllocator.SwapAllocated() / 1024;
	snprintf(outString, 100, "Conv:%d/%dK DOS:%dK EMS:%d/%dK XMS:%d/%dK Block:%dK Swap:%dK Err:%d Stack:%u/%u",
			(int)(MemoryManager::pageAllocator.TotalUsed() / 1024), 
			(int)(MemoryManager::pageAllocator.TotalAllocated() / 1024),
			DOSavailable,
			EMSused,
			EMSallocated,
			XMSused,
			XMSallocated,
			(int)(MemoryManager::pageBlockAllocator.TotalAllocated() / 1024),
			swapUsed,
			MemoryManager::pageAllocator.GetError(),
			GetStackHeadroom(),
			GetStackSize());
#else
	snprintf(outString, 100, "Conv: Alloc: %dK Used: %dK Block allocation: %dK\n", 
			(int)(MemoryManager::pageAllocator.TotalAllocated() / 1024), 
			(int)(MemoryManager::pageAllocator.TotalUsed() / 1024),
			(int)(MemoryManager::pageBlockAllocator.TotalAllocated() / 1024));
#endif

}

void MemoryManager::FillUnusedStack()
{
#ifdef _DOS
	uint8_t* stack = (uint8_t*)MK_FP(GetSS(), 0);
	uint16_t end = GetSP() - 64;
	for (uint16_t n = _STACKLOW; n < end; n++)
	{
		stack[n] = STACK_FILL;
	}
#endif
}

unsigned MemoryManager::GetStackHeadroom()
{
#ifdef _DOS
	// Bytes at the bottom of the stack that have never been written since FillUnusedStack
	uint8_t* stack = (uint8_t*)MK_FP(GetSS(), 0);
	uint16_t n = _STACKLOW;
	while (stack[n] == STACK_FILL)
	{
		n++;
	}
	return n - _STACKLOW;
#else
	return 0;
#endif
}

unsigned MemoryManager::GetStackSize()
{
#ifdef _DOS
	return _STACKTOP - _STACKLOW;
#else
	return 0;
#endif
}

long MemoryManager::GetConventionalMemoryAvailableKB()
{
#ifdef _DOS
	return GetMemFreeKB();
#else
	// Placeholder for other platforms - 1MB free
	return 1024;
#endif
}
