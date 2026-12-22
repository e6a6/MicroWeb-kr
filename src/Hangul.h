//
// Hangul support for MicroWeb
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

#ifndef _HANGUL_H_
#define _HANGUL_H_

#include <stdint.h>
#include "Font.h"

// Hangul text support. Page text holds Hangul as short internal sequences (see Font.h)
// and glyphs are loaded on demand from HAN1-3.FNT into a small cache per size.
class Hangul
{
public:
	enum
	{
		NumKSSyllables = 2350,
		NumJamo = 51,
		JamoGlyphBase = 2350,
		ExtendedGlyphBase = 2401,
		NumSyllables = 11172
	};

	enum BoldMode
	{
		BoldSmear,		// Embolden like the Latin fonts do
		BoldNone		// Draw Hangul without bold
	};

	enum StoreMode
	{
		StoreAuto,
		StoreFile,
		StoreXMS,
		StoreEMS
	};

	enum
	{
		MinCacheSlots = 16,
		DefaultCacheSlots = 128,
		MaxCacheSlots = 1024		// About 110K for the three sizes
	};

	struct Config
	{
		bool enabled;
		uint8_t boldMode;
		uint8_t storeMode;
		uint16_t cacheSlots;
		uint16_t preload;
	};

	static Config config;

	// Handles the -hg... command line options. Returns false if arg is not one of them
	static bool ParseArgument(const char* arg);

	// Loads HAN1-3.FNT (or HANCGA / HANLOW for the CGA and low resolution data packs).
	// Needs Assets and the memory manager set up
	static void Init();

	// A message about missing font files, returned once and only after Hangul has been shown
	static const char* TakeWarning();

	// Converts a Unicode codepoint to an internal sequence. Returns the length or 0 if not Hangul.
	// out needs room for 4 bytes
	static int EncodeUnicode(long codepoint, char* out);

	// Returns the codepoint of the internal sequence at text, or -1 if it is not valid
	static long DecodeToUnicode(const char* text, int& length);

	// Returns the Unicode codepoint for an EUC-KR / CP949 byte pair, or -1 if the pair is not valid
	static long DecodeEUCKR(uint8_t lead, uint8_t trail);

	// ASCII approximation of punctuation and symbols with no glyph, or NULL
	static const char* UnicodeFallback(long codepoint);

	static int CharLength(const char* text);
	static int PreviousCharPosition(const char* text, int position);
	static bool ContainsHangul(const char* text);

	// Drops a sequence at the end of text that was cut short when text was copied into a buffer
	static void TrimPartialChar(char* text);

	// Copies src to dest, percent-encoding Hangul as UTF-8, or as EUC-KR when eucKR is set.
	// With eucKRQuery the switch to EUC-KR happens at the ? of a URL
	static void PercentEncode(const char* src, char* dest, int destSize, bool eucKR, bool eucKRQuery = false);

	static void GenerateStatusReport(char* outString, int size);
};

#endif
