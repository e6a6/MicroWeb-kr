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

#ifndef _FONT_H_
#define _FONT_H_

#include <stdint.h>

#define FIRST_FONT_GLYPH 32
#define LAST_FONT_GLYPH 255
#define NUM_GLYPH_ENTRIES (LAST_FONT_GLYPH + 1 - FIRST_FONT_GLYPH)

// Hangul is stored in page text as multi-byte sequences with lead bytes that no
// other internal character uses (0x95 is the bullet glyph):
//   0x80-0x94 + 1 trail byte  : KS X 1001 syllable or compatibility jamo
//   0x96 + 2 trail bytes      : any other Hangul syllable
// Trail bytes are always >= 0x80 so ASCII scanning of the text is unaffected
#define HANGUL_LEAD_FIRST 0x80
#define HANGUL_LEAD_LAST_SHORT 0x94
#define HANGUL_LEAD_EXTENDED 0x96
#define IS_HANGUL_LEAD(c) ((uint8_t)(c) >= HANGUL_LEAD_FIRST && (uint8_t)(c) <= HANGUL_LEAD_EXTENDED && (uint8_t)(c) != 0x95)

struct FontStyle
{
	enum Type
	{
		Regular = 0,
		Bold = 1,
		Italic = 2,
		Underline = 4,
		Monospace = 8
	};
};

struct Font 
{
#pragma pack(push, 1)
	struct Glyph
	{
		uint8_t width;
		uint8_t top;
		uint8_t bottom;
		uint16_t offset;
	};
#pragma pack(pop)

	Glyph glyphs[NUM_GLYPH_ENTRIES];
	uint8_t glyphHeight;
	uint8_t glyphData[1];

	int CalculateWidth(const char* text, FontStyle::Type style = FontStyle::Regular);
	int GetGlyphWidth(char c, FontStyle::Type style = FontStyle::Regular);

	// Width of the character at text, which may be a multi-byte Hangul sequence
	int GetCharWidth(const char* text, int& length, FontStyle::Type style = FontStyle::Regular);

	// How far italic text leans: 0 = upright, 1 = one pixel, 2 = two pixels
	static uint8_t italicLean;

	// Rows above twoPixels shift right two pixels and rows above onePixel shift one pixel
	static void GetItalicRows(uint8_t height, uint8_t& twoPixels, uint8_t& onePixel)
	{
		twoPixels = italicLean >= 2 ? height / 3 : 0;
		onePixel = italicLean >= 2 ? (height * 2) / 3 : italicLean ? height >> 1 : 0;
	}

	// Pixels that a row of an italic glyph shifts right, given the limits from GetItalicRows
	static inline uint8_t GetItalicShift(uint8_t row, uint8_t twoPixels, uint8_t onePixel)
	{
		return row < twoPixels ? 2 : row < onePixel ? 1 : 0;
	}

	// Used by the draw surfaces: looks up the glyph for c, consuming any trail bytes from text.
	// style may have bold/italic removed for glyphs that should not be synthesised
	inline Glyph* FetchGlyph(unsigned char c, const char*& text, uint8_t*& data, FontStyle::Type& style, uint8_t& advance);
};

Font::Glyph* HangulFetchGlyph(Font* font, unsigned char lead, const char*& text, uint8_t*& data, FontStyle::Type& style, uint8_t& advance);
int HangulGetCharWidth(Font* font, const char* text, int& length, FontStyle::Type style);

inline Font::Glyph* Font::FetchGlyph(unsigned char c, const char*& text, uint8_t*& data, FontStyle::Type& style, uint8_t& advance)
{
	if (IS_HANGUL_LEAD(c))
	{
		return HangulFetchGlyph(this, c, text, data, style, advance);
	}

	Glyph* glyph = &glyphs[c - FIRST_FONT_GLYPH];
	data = glyphData + glyph->offset;
	advance = glyph->width + ((style & FontStyle::Bold) ? 1 : 0);
	return glyph;
}

#endif
