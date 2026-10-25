#ifndef _SURFACE_H_
#define _SURFACE_H_

#include "../Font.h"
#include "../Features.h"
struct Font;
struct Image;
class DrawSurface;

// Screen rectangles that SaveRect can hold at once (the menu bar and its drop down)
#define MAX_SAVED_RECTS 2

struct DrawContext
{
	DrawContext() {}
	DrawContext(DrawSurface* inSurface, int inClipLeft, int inClipTop, int inClipRight, int inClipBottom)
		: surface(inSurface), clipLeft(inClipLeft), clipTop(inClipTop), clipRight(inClipRight), clipBottom(inClipBottom), drawOffsetX(0), drawOffsetY(0)
	{

	}

	void Restrict(int left, int top, int right, int bottom)
	{
		left += drawOffsetX;
		right += drawOffsetX;
		top += drawOffsetY;
		bottom += drawOffsetY;
		if (left > clipLeft)
			clipLeft = left;
		if (right < clipRight)
			clipRight = right;
		if (top > clipTop)
			clipTop = top;
		if (bottom < clipBottom)
			clipBottom = bottom;
	}

	DrawSurface* surface;
	int clipLeft, clipTop, clipRight, clipBottom;
	int drawOffsetX, drawOffsetY;
};

class DrawSurface
{
public:
	enum Format
	{
		Format_1BPP,
		Format_2BPP,
		Format_8BPP,
		Format_4BPP_EGA,
		Format_4BPP_PC1512,
		Format_8BPP_VESA
	};

	DrawSurface(int inWidth, int inHeight);
	virtual void Clear() = 0;
	virtual void HLine(DrawContext& context, int x, int y, int count, uint8_t colour) = 0;
	virtual void VLine(DrawContext& context, int x, int y, int count, uint8_t colour) = 0;
	virtual void FillRect(DrawContext& context, int x, int y, int width, int height, uint8_t colour) = 0;
	virtual void InvertRect(DrawContext& context, int x, int y, int width, int height) = 0;
	virtual void DrawString(DrawContext& context, Font* font, const char* text, int x, int y, uint8_t colour, FontStyle::Type style = FontStyle::Regular) = 0;
	virtual void BlitImage(DrawContext& context, Image* image, int x, int y) = 0;
	virtual void VerticalScrollBar(DrawContext& context, int x, int y, int height, int position, int size) = 0;
	virtual void ScrollScreen(int top, int bottom, int width, int amount) {}

	virtual void DrawCursor(struct MouseCursorData* cursor, int x, int y) {}
	virtual void HideCursor() {}

	// Save-under for pop ups such as the menu bar: copies a screen rectangle away so it can be
	// put back without redrawing what was under it. Returns false when this format can't or
	// there is no room, in which case the caller has to redraw the area itself. The mouse
	// cursor must be hidden around these
	virtual bool SaveRect(int slot, int x, int y, int width, int height);
	virtual void RestoreRect(int slot);
	virtual void FreeSavedRects();

protected:
#if MW_FEATURE_MENU
	// Byte span of a pixel span in a line of a packed format, or false for other formats
	bool GetByteSpan(int x, int width, int& byteX, int& byteWidth);
#endif

	struct SavedRect
	{
		int byteX, y, byteWidth, height;
		// Main memory copy, or null when the surface keeps it elsewhere (spare video memory)
		uint8_t* data;
		// Where the surface keeps it when data is null
		uint32_t address;
		bool isSaved;
	};
	SavedRect savedRects[MAX_SAVED_RECTS];

public:

	uint8_t** lines;
	int width, height;
	Format format;
};

#endif
