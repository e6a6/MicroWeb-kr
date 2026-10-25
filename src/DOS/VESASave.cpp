//
// Copyright (C) 2021 James Howard
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//

// Saving the screen under the menu in VESA modes. Kept apart from SurfVESA.cpp so that it is its
// own overlay: the VESA drawing code stays the size of the other video modes, which sets the
// size of the overlay area every mode has to keep free

#include <stdlib.h>
#include <string.h>
#include <dos.h>
#include <i86.h>
#include "SurfVESA.h"
#include "../Features.h"

#if MW_FEATURE_MENU

// Copies within video memory through copyBuffer, a piece at a time so that neither side
// crosses a bank boundary in one memcpy
void DrawSurface_8BPP_VESA::CopyVideoMemory(uint32_t dest, uint32_t src, unsigned int count)
{
	while (count > 0)
	{
		unsigned int piece = count < (unsigned int)width ? count : (unsigned int)width;
		VESAPtr srcPtr;
		VESAPtr destPtr;
		srcPtr.linearAddress = src;
		destPtr.linearAddress = dest;
		if ((uint32_t)srcPtr.offset + piece > 0x10000ul)
		{
			piece = (unsigned int)(0x10000ul - srcPtr.offset);
		}
		if ((uint32_t)destPtr.offset + piece > 0x10000ul)
		{
			piece = (unsigned int)(0x10000ul - destPtr.offset);
		}

		memcpy(copyBuffer, srcPtr.Get(), piece);
		memcpy(destPtr.Get(), copyBuffer, piece);

		src += piece;
		dest += piece;
		count -= piece;
	}
}

// Saved rectangles go in the video memory after the screen, up to this much of it
#define VESA_SAVE_LIMIT 0x20000ul

// Video memory on the card from the VESA BIOS, or 0 if it doesn't say
static uint32_t GetVESAMemorySize()
{
	static bool hasChecked = false;
	static uint32_t memorySize = 0;

	if (!hasChecked)
	{
		hasChecked = true;

		uint8_t* info = (uint8_t*)malloc(512);
		if (info)
		{
			union REGS regs;
			struct SREGS sregs;
			segread(&sregs);
			memcpy(info, "VBE2", 4);
			regs.w.ax = 0x4f00;
			sregs.es = FP_SEG(info);
			regs.w.di = FP_OFF(info);
			int86x(0x10, &regs, &regs, &sregs);
			if (regs.w.ax == 0x004f && !memcmp(info, "VESA", 4))
			{
				// Total memory in 64K blocks
				memorySize = (uint32_t)(info[0x12] | (info[0x13] << 8)) << 16;
			}
			free(info);
		}
	}
	return memorySize;
}

bool DrawSurface_8BPP_VESA::SaveRect(int slot, int x, int y, int inWidth, int inHeight)
{
	if (slot < 0 || slot >= MAX_SAVED_RECTS || x < 0 || y < 0 || inWidth <= 0 || inHeight <= 0 || x + inWidth > width || y + inHeight > height)
	{
		return false;
	}

	SavedRect& rect = savedRects[slot];
	rect.isSaved = false;

	uint32_t screenSize = (uint32_t)width * height;
	uint32_t memorySize = GetVESAMemorySize();
	if (!memorySize)
	{
		// Any card with a VESA 256 colour mode has at least 512K
		memorySize = 0x80000ul;
	}
	if (screenSize + VESA_SAVE_LIMIT > memorySize)
	{
		return false;
	}

	uint32_t used = 0;
	for (int n = 0; n < slot; n++)
	{
		if (savedRects[n].isSaved)
		{
			used += (uint32_t)savedRects[n].byteWidth * savedRects[n].height;
		}
	}
	if (used + (uint32_t)inWidth * inHeight > VESA_SAVE_LIMIT)
	{
		return false;
	}

	rect.byteX = x;
	rect.y = y;
	rect.byteWidth = inWidth;
	rect.height = inHeight;
	rect.data = nullptr;
	rect.address = screenSize + used;

	uint32_t dest = rect.address;
	for (int j = 0; j < inHeight; j++)
	{
		CopyVideoMemory(dest, (uint32_t)(y + j) * width + x, inWidth);
		dest += inWidth;
	}

	rect.isSaved = true;
	return true;
}

void DrawSurface_8BPP_VESA::RestoreRect(int slot)
{
	if (slot < 0 || slot >= MAX_SAVED_RECTS || !savedRects[slot].isSaved)
	{
		return;
	}
	SavedRect& rect = savedRects[slot];

	uint32_t src = rect.address;
	for (int j = 0; j < rect.height; j++)
	{
		CopyVideoMemory((uint32_t)(rect.y + j) * width + rect.byteX, src, rect.byteWidth);
		src += rect.byteWidth;
	}

	rect.isSaved = false;
}

#endif
