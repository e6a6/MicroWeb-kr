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

#include <stdlib.h>
#include <string.h>
#include "Surface.h"
#include "../Features.h"

DrawSurface::DrawSurface(int inWidth, int inHeight) : width(inWidth), height(inHeight)
{
	for (int n = 0; n < MAX_SAVED_RECTS; n++)
	{
		savedRects[n].byteX = 0;
		savedRects[n].y = 0;
		savedRects[n].byteWidth = 0;
		savedRects[n].height = 0;
		savedRects[n].data = nullptr;
		savedRects[n].address = 0;
		savedRects[n].isSaved = false;
	}
}

#if MW_FEATURE_MENU

bool DrawSurface::GetByteSpan(int x, int width, int& byteX, int& byteWidth)
{
	// Pixels per byte as a shift
	int shift;
	switch (format)
	{
	case Format_1BPP:
		shift = 3;
		break;
	case Format_2BPP:
		shift = 2;
		break;
	case Format_8BPP:
		shift = 0;
		break;
	default:
		return false;
	}

	int pixelsPerByte = 1 << shift;
	byteX = x >> shift;
	byteWidth = ((x + width + pixelsPerByte - 1) >> shift) - byteX;
	return true;
}

// Packed formats copy each line through the lines table into main memory, which also
// covers the interlaced CGA and Hercules layouts
bool DrawSurface::SaveRect(int slot, int x, int y, int inWidth, int inHeight)
{
	if (slot < 0 || slot >= MAX_SAVED_RECTS || !lines || x < 0 || y < 0 || inWidth <= 0 || inHeight <= 0 || x + inWidth > width || y + inHeight > height)
	{
		return false;
	}

	SavedRect& rect = savedRects[slot];
	rect.isSaved = false;

	int byteX, byteWidth;
	if (!GetByteSpan(x, inWidth, byteX, byteWidth))
	{
		return false;
	}

	unsigned long size = (unsigned long)byteWidth * inHeight;
	if (size > 0xfff0ul)
	{
		return false;
	}

	if (rect.data)
	{
		free(rect.data);
	}
	rect.data = (uint8_t*)malloc((size_t)size);
	if (!rect.data)
	{
		return false;
	}

	rect.byteX = byteX;
	rect.y = y;
	rect.byteWidth = byteWidth;
	rect.height = inHeight;

	uint8_t* dest = rect.data;
	for (int j = 0; j < inHeight; j++)
	{
		memcpy(dest, lines[y + j] + byteX, byteWidth);
		dest += byteWidth;
	}

	rect.isSaved = true;
	return true;
}

void DrawSurface::RestoreRect(int slot)
{
	if (slot < 0 || slot >= MAX_SAVED_RECTS || !savedRects[slot].isSaved)
	{
		return;
	}
	SavedRect& rect = savedRects[slot];

	if (rect.data)
	{
		uint8_t* src = rect.data;
		for (int j = 0; j < rect.height; j++)
		{
			memcpy(lines[rect.y + j] + rect.byteX, src, rect.byteWidth);
			src += rect.byteWidth;
		}
		free(rect.data);
		rect.data = nullptr;
	}

	rect.isSaved = false;
}

#else

// Only the menu saves the screen, so without it nothing is ever saved
bool DrawSurface::SaveRect(int slot, int x, int y, int inWidth, int inHeight)
{
	return false;
}

void DrawSurface::RestoreRect(int slot)
{
}

#endif

void DrawSurface::FreeSavedRects()
{
	for (int n = 0; n < MAX_SAVED_RECTS; n++)
	{
		if (savedRects[n].data)
		{
			free(savedRects[n].data);
			savedRects[n].data = nullptr;
		}
		savedRects[n].isSaved = false;
	}
}
