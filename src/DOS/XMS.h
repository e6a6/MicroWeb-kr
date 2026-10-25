#ifndef _XMS_H_
#define _XMS_H_

#include <stdint.h>
#include "../Memory/MemBlock.h"

#define XMS_BUFFER_SIZE 4096
#define MAX_XMS_ALLOCATION_KB (16 * 1024)		// Max out at 16MB because we are storing 24-bit pointers

class XMSManager
{
public:
	XMSManager() : isAvailable(false) {}

	void Init();
	void Reset();

	bool IsAvailable() { return isAvailable; }

	MemBlockHandle Allocate(size_t size);
	void* MapBlock(MemBlockHandle& handle);
	void Commit(MemBlockHandle& handle);

	// Space reserved here is kept across Reset() and accessed with Read/Write only
	long Reserve(long size);
	bool Read(long offset, void* dest, uint16_t length);
	bool Write(long offset, const void* src, uint16_t length);

	void Shutdown();

	long TotalAllocated() { return totalAllocated; }
	long TotalUsed() { return totalUsed; }

private:
	bool isAvailable;

	long totalAllocated;
	long totalUsed;
	long reservedSize;

	void* buffer;
	uint16_t allocationHandle;
};

#endif
