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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <io.h>
#include "Hangul.h"
#include "DataPack.h"
#include "App.h"

#ifdef __DOS__
#include <dos.h>
#include "DOS/EMS.h"
#include "DOS/XMS.h"
extern EMSManager ems;
extern XMSManager xms;

// BIOS timer ticks (18.2 per second). Summed over many cache misses this gives a fair
// estimate of the time spent loading glyphs even though each load is shorter than a tick
static uint16_t ReadTicks()
{
	return *(volatile uint16_t*)MK_FP(0x40, 0x6c);
}
#else
static uint16_t ReadTicks()
{
	return 0;
}
#endif

#ifndef O_BINARY
#define O_BINARY 0
#endif

#include "HangTab.inc"

#define HANGUL_HEADER_SIZE 32
#define SLOT_NONE 0xffff
#define SLOT_REFERENCED 1
#define SLOT_PINNED 2
#define SLOT_CHUNK_SIZE 16384

// What a cache slot takes in all three sizes together, and what to leave for the image decoder and pages
#define CACHE_SLOT_COST 110
#define CACHE_RESERVE_KB 128

#define CP949_EXTENDED_LOW_ROWS 32
#define CP949_EXTENDED_LOW_ROW_SIZE 178
#define CP949_EXTENDED_HIGH_ROW_SIZE 84
#define NUM_CP949_EXTENDED (Hangul::NumSyllables - Hangul::NumKSSyllables)

// One loaded glyph file
struct HangulFace
{
	bool loaded;
	int file;
	char fileName[13];

	uint8_t bitmapWidth;
	uint8_t stride;
	uint8_t boxHeight;
	uint8_t boxAscent;
	uint8_t advance;
	uint16_t numGlyphs;
	uint16_t recordSize;
	uint16_t slotSize;

	// Glyphs below storeRecords are copied to EMS / XMS, the rest are read from the file
	uint8_t store;
	long storeOffset;
	uint16_t storeRecords;
	uint16_t recordsPerPage;

	// Glyph cache: slots are found through a chained hash and recycled with the clock algorithm
	uint16_t numSlots;
	uint16_t usedSlots;
	uint16_t clockHand;
	uint16_t hashMask;
	uint8_t** slotData;
	uint16_t* slotKey;
	uint16_t* slotNext;
	uint8_t* slotFlags;
	uint16_t* hashHead;

	long hits;
	long misses;
	long missTicks;
	long memoryUsed;
};

// A Latin font and the Hangul glyphs drawn alongside it, lined up with its baseline
struct HangulBinding
{
	Font* font;
	HangulFace* face;
	uint8_t boxTop;
	uint8_t advance;
};

static HangulFace faces[NUM_FONT_SIZES];
static HangulBinding bindings[NUM_FONT_SIZES * 2];
static HangulFace* sizeFaces[NUM_FONT_SIZES];

// Text comes in runs of one font, so the last binding found is tried first
static HangulBinding* lastBinding;

// Problem to report once a page that uses Hangul has loaded
static char warning[64];
static bool hangulSeen;

Hangul::Config Hangul::config = { true, Hangul::BoldSmear, Hangul::StoreAuto, Hangul::DefaultCacheSlots, 0 };

bool Hangul::ParseArgument(const char* arg)
{
	if (!stricmp(arg, "-nohangul"))
	{
		config.enabled = false;
	}
	else if (!strnicmp(arg, "-hgcache=", 9))
	{
		long slots = atol(arg + 9);
		config.cacheSlots = slots < 0 ? 0 : slots > 0xffff ? 0xffff : (uint16_t)slots;
	}
	else if (!strnicmp(arg, "-hgpre=", 7))
	{
		config.preload = (uint16_t)atoi(arg + 7);
	}
	else if (!strnicmp(arg, "-hgstore=", 9))
	{
		const char* mode = arg + 9;
		config.storeMode = !stricmp(mode, "file") ? StoreFile : !stricmp(mode, "xms") ? StoreXMS : !stricmp(mode, "ems") ? StoreEMS : StoreAuto;
	}
	else if (!strnicmp(arg, "-hgbold=", 8))
	{
		const char* mode = arg + 8;
		config.boldMode = !stricmp(mode, "none") ? BoldNone : BoldSmear;
	}
	else
	{
		return false;
	}
	return true;
}

// Returns the number of KS syllables below the given syllable offset
static int FindKSSyllable(uint16_t syllable)
{
	int low = 0;
	int high = Hangul::NumKSSyllables;

	while (low < high)
	{
		int mid = (low + high) >> 1;
		if (ksSyllables[mid] < syllable)
			low = mid + 1;
		else
			high = mid;
	}
	return low;
}

// The CP949 extended area and the extended glyphs both list the syllables missing from
// KS X 1001 in Unicode order. Converts a position in that list to a syllable offset
static uint16_t ExtendedRankToSyllable(uint16_t rank)
{
	// Find the first KS syllable that comes after it: ksSyllables[n] - n increases with n
	int low = 0;
	int high = Hangul::NumKSSyllables;

	while (low < high)
	{
		int mid = (low + high) >> 1;
		if (ksSyllables[mid] - mid <= rank)
			low = mid + 1;
		else
			high = mid;
	}
	return rank + low;
}

static int SyllableToGlyph(uint16_t syllable)
{
	int index = FindKSSyllable(syllable);
	if (index < Hangul::NumKSSyllables && ksSyllables[index] == syllable)
	{
		return index;
	}
	return Hangul::ExtendedGlyphBase + syllable - index;
}

// Reads the internal sequence after lead, moving text past it. Returns the glyph index or -1
static int DecodeGlyph(uint8_t lead, const char*& text)
{
	uint8_t first = (uint8_t)text[0];
	if (first < 0x80)
	{
		return -1;
	}
	text++;

	if (lead == HANGUL_LEAD_EXTENDED)
	{
		uint8_t second = (uint8_t)text[0];
		if (second < 0x80)
		{
			return -1;
		}
		text++;

		uint16_t syllable = ((first & 0x7f) << 7) | (second & 0x7f);
		if (syllable >= Hangul::NumSyllables)
		{
			return -1;
		}
		return SyllableToGlyph(syllable);
	}

	int index = ((lead - HANGUL_LEAD_FIRST) << 7) | (first & 0x7f);
	if (index >= Hangul::ExtendedGlyphBase)
	{
		return -1;
	}
	return index;
}

int Hangul::EncodeUnicode(long codepoint, char* out)
{
	int index;

	if (codepoint >= 0xac00 && codepoint < 0xac00 + NumSyllables)
	{
		uint16_t syllable = (uint16_t)(codepoint - 0xac00);
		index = FindKSSyllable(syllable);
		if (index >= NumKSSyllables || ksSyllables[index] != syllable)
		{
			out[0] = (char)HANGUL_LEAD_EXTENDED;
			out[1] = (char)(0x80 | (syllable >> 7));
			out[2] = (char)(0x80 | (syllable & 0x7f));
			out[3] = '\0';
			return 3;
		}
	}
	else if (codepoint >= 0x3131 && codepoint < 0x3131 + NumJamo)
	{
		index = JamoGlyphBase + (int)(codepoint - 0x3131);
	}
	else
	{
		return 0;
	}

	out[0] = (char)(HANGUL_LEAD_FIRST + (index >> 7));
	out[1] = (char)(0x80 | (index & 0x7f));
	out[2] = '\0';
	return 2;
}

long Hangul::DecodeToUnicode(const char* text, int& length)
{
	const char* next = text + 1;
	uint8_t lead = (uint8_t)*text;
	int glyph = DecodeGlyph(lead, next);

	length = (int)(next - text);
	if (glyph < 0)
	{
		return -1;
	}
	if (lead == HANGUL_LEAD_EXTENDED)
	{
		return 0xac00 + ((((uint8_t)text[1] & 0x7f) << 7) | ((uint8_t)text[2] & 0x7f));
	}
	if (glyph < NumKSSyllables)
	{
		return 0xac00 + ksSyllables[glyph];
	}
	return 0x3131 + (glyph - JamoGlyphBase);
}

long Hangul::DecodeEUCKR(uint8_t lead, uint8_t trail)
{
	if (trail >= 0xa1 && trail <= 0xfe)
	{
		uint8_t column = trail - 0xa1;

		if (lead >= 0xb0 && lead <= 0xc8)
		{
			return 0xac00 + ksSyllables[(lead - 0xb0) * 94 + column];
		}
		if (lead == 0xa1 || lead == 0xa2)
		{
			uint16_t symbol = ksSymbolsA1A2[(lead - 0xa1) * 94 + column];
			return symbol ? symbol : '?';
		}
		if (lead == 0xa3)
		{
			// Full width ASCII
			return column == 0x3b ? 0xffe6 : 0xff01 + column;
		}
		if (lead == 0xa4 && column < NumJamo)
		{
			return 0x3131 + column;
		}
		if (lead >= 0xa1 && lead <= 0xfe)
		{
			// Hanja and other symbols have no glyphs
			return '?';
		}
	}

	// CP949 extended area
	int column;
	if (trail >= 0x41 && trail <= 0x5a)
		column = trail - 0x41;
	else if (trail >= 0x61 && trail <= 0x7a)
		column = trail - 0x61 + 26;
	else if (trail >= 0x81 && trail <= 0xfe)
		column = trail - 0x81 + 52;
	else
		return -1;

	long rank;
	if (lead >= 0x81 && lead <= 0xa0 && column < CP949_EXTENDED_LOW_ROW_SIZE)
	{
		rank = (lead - 0x81) * (long)CP949_EXTENDED_LOW_ROW_SIZE + column;
	}
	else if (lead >= 0xa1 && lead <= 0xc6 && column < CP949_EXTENDED_HIGH_ROW_SIZE)
	{
		rank = CP949_EXTENDED_LOW_ROWS * (long)CP949_EXTENDED_LOW_ROW_SIZE + (lead - 0xa1) * CP949_EXTENDED_HIGH_ROW_SIZE + column;
	}
	else
	{
		return -1;
	}

	if (rank >= NUM_CP949_EXTENDED)
	{
		return -1;
	}
	return 0xac00 + ExtendedRankToSyllable((uint16_t)rank);
}

// Writes the EUC-KR / CP949 bytes for a Hangul codepoint. Returns the number of bytes
static int EncodeEUCKR(long codepoint, uint8_t* out)
{
	if (codepoint >= 0x3131 && codepoint < 0x3131 + Hangul::NumJamo)
	{
		out[0] = 0xa4;
		out[1] = (uint8_t)(0xa1 + codepoint - 0x3131);
		return 2;
	}

	uint16_t syllable = (uint16_t)(codepoint - 0xac00);
	int index = FindKSSyllable(syllable);

	if (index < Hangul::NumKSSyllables && ksSyllables[index] == syllable)
	{
		out[0] = (uint8_t)(0xb0 + index / 94);
		out[1] = (uint8_t)(0xa1 + index % 94);
		return 2;
	}

	uint16_t rank = syllable - index;
	int column;
	if (rank < CP949_EXTENDED_LOW_ROWS * CP949_EXTENDED_LOW_ROW_SIZE)
	{
		out[0] = (uint8_t)(0x81 + rank / CP949_EXTENDED_LOW_ROW_SIZE);
		column = rank % CP949_EXTENDED_LOW_ROW_SIZE;
	}
	else
	{
		rank -= CP949_EXTENDED_LOW_ROWS * CP949_EXTENDED_LOW_ROW_SIZE;
		out[0] = (uint8_t)(0xa1 + rank / CP949_EXTENDED_HIGH_ROW_SIZE);
		column = rank % CP949_EXTENDED_HIGH_ROW_SIZE;
	}
	out[1] = (uint8_t)(column < 26 ? 0x41 + column : column < 52 ? 0x61 + column - 26 : 0x81 + column - 52);
	return 2;
}

const char* Hangul::UnicodeFallback(long codepoint)
{
	static char single[2];

	if (codepoint >= 0xff01 && codepoint <= 0xff5e)
	{
		// Full width ASCII
		single[0] = (char)(codepoint - 0xfee0);
		single[1] = '\0';
		return single;
	}

	switch (codepoint)
	{
	case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015: case 0x2212:
		return "-";
	case 0x2018: case 0x2019: case 0x201a: case 0x201b: case 0x2032:
		return "'";
	case 0x201c: case 0x201d: case 0x201e: case 0x201f: case 0x2033:
	case 0x300c: case 0x300d: case 0x300e: case 0x300f:
		return "\"";
	case 0x2022: case 0x2219: case 0x30fb:
		return "\x95";
	case 0x2024: case 0x3002:
		return ".";
	case 0x2025:
		return "..";
	case 0x2026:
		return "...";
	case 0x2030:
		return "%";
	case 0x2039: case 0x3008:
		return "<";
	case 0x203a: case 0x3009:
		return ">";
	case 0x300a:
		return "<<";
	case 0x300b:
		return ">>";
	case 0x3010: case 0x3014:
		return "[";
	case 0x3011: case 0x3015:
		return "]";
	case 0x203b: case 0x2605: case 0x2606: case 0x25cf: case 0x25c6: case 0x25c7:
		return "*";
	case 0x25cb: case 0x25ce: case 0x25e6:
		return "o";
	case 0x25a0: case 0x25a1: case 0x25aa: case 0x25ab:
		return "#";
	case 0x25b2: case 0x25b3: case 0x2191:
		return "^";
	case 0x25bc: case 0x25bd: case 0x2193:
		return "v";
	case 0x25b6: case 0x25b7: case 0x25b8: case 0x25b9:
		return ">";
	case 0x25c0: case 0x25c1:
		return "<";
	case 0x2190:
		return "<-";
	case 0x2192:
		return "->";
	case 0x2194:
		return "<->";
	case 0x21d2:
		return "=>";
	case 0x223c: case 0x301c:
		return "~";
	case 0x2264:
		return "<=";
	case 0x2265:
		return ">=";
	case 0x2260:
		return "!=";
	case 0x2122:
		return "TM";
	case 0x2116:
		return "No.";
	case 0x20a9: case 0xffe6:
		return "W";
	case 0x20ac:
		return "EUR";
	case 0x3000:
		return " ";
	case 0x3001:
		return ",";
	case 0x200b: case 0x200c: case 0x200d: case 0xfeff:
		return "";
	}

	return NULL;
}

int Hangul::CharLength(const char* text)
{
	uint8_t lead = (uint8_t)*text;

	if (!IS_HANGUL_LEAD(lead))
	{
		return 1;
	}
	if ((uint8_t)text[1] < 0x80)
	{
		return 1;
	}
	if (lead != HANGUL_LEAD_EXTENDED)
	{
		return 2;
	}
	return (uint8_t)text[2] < 0x80 ? 2 : 3;
}

int Hangul::PreviousCharPosition(const char* text, int position)
{
	// Trail bytes can't be told apart from Latin-1 characters, so walk forwards
	int pos = 0;
	int last = 0;

	while (pos < position && text[pos])
	{
		last = pos;
		pos += CharLength(text + pos);
	}
	return last;
}

bool Hangul::ContainsHangul(const char* text)
{
	while (*text)
	{
		if (IS_HANGUL_LEAD(*text))
			return true;
		text++;
	}
	return false;
}

void Hangul::TrimPartialChar(char* text)
{
	while (*text)
	{
		int length = CharLength(text);
		if (IS_HANGUL_LEAD(*text) && !text[length] && length < (HANGUL_LEAD_EXTENDED == (uint8_t)*text ? 3 : 2))
		{
			*text = '\0';
			return;
		}
		text += length;
	}
}

void Hangul::PercentEncode(const char* src, char* dest, int destSize, bool eucKR, bool eucKRQuery)
{
	static const char hexDigits[] = "0123456789ABCDEF";
	int outPos = 0;

	while (*src && outPos < destSize - 1)
	{
		if (!IS_HANGUL_LEAD(*src))
		{
			if (*src == '?' && eucKRQuery)
			{
				eucKR = true;
			}
			dest[outPos++] = *src++;
			continue;
		}

		int length;
		long codepoint = DecodeToUnicode(src, length);
		src += length;
		if (codepoint < 0)
		{
			continue;
		}

		uint8_t bytes[3];
		int numBytes;

		if (eucKR)
		{
			numBytes = EncodeEUCKR(codepoint, bytes);
		}
		else
		{
			bytes[0] = (uint8_t)(0xe0 | (codepoint >> 12));
			bytes[1] = (uint8_t)(0x80 | ((codepoint >> 6) & 0x3f));
			bytes[2] = (uint8_t)(0x80 | (codepoint & 0x3f));
			numBytes = 3;
		}

		if (outPos + numBytes * 3 >= destSize)
		{
			break;
		}

		for (int n = 0; n < numBytes; n++)
		{
			dest[outPos++] = '%';
			dest[outPos++] = hexDigits[bytes[n] >> 4];
			dest[outPos++] = hexDigits[bytes[n] & 0xf];
		}
	}

	dest[outPos] = '\0';
}

static bool ReadRecord(HangulFace& face, uint16_t glyph, uint8_t* dest)
{
#ifdef __DOS__
	if (glyph < face.storeRecords)
	{
		if (face.store == Hangul::StoreXMS)
		{
			return xms.Read(face.storeOffset + (long)glyph * face.recordSize, dest, face.recordSize);
		}
		if (face.store == Hangul::StoreEMS)
		{
			long offset = face.storeOffset + (long)(glyph / face.recordsPerPage) * EMS_PAGE_SIZE + (glyph % face.recordsPerPage) * face.slotSize;
			return ems.Read(offset, dest, face.recordSize);
		}
	}
#endif

	long position = HANGUL_HEADER_SIZE + (long)glyph * face.recordSize;
	if (lseek(face.file, position, SEEK_SET) != position)
	{
		return false;
	}
	return read(face.file, dest, face.recordSize) == face.recordSize;
}

static void RemoveFromHash(HangulFace& face, uint16_t slot)
{
	uint16_t key = face.slotKey[slot];
	if (key == SLOT_NONE)
	{
		return;
	}

	uint16_t* link = &face.hashHead[key & face.hashMask];
	while (*link != SLOT_NONE)
	{
		if (*link == slot)
		{
			*link = face.slotNext[slot];
			break;
		}
		link = &face.slotNext[*link];
	}
	face.slotKey[slot] = SLOT_NONE;
}

static uint16_t AllocateSlot(HangulFace& face)
{
	if (face.usedSlots < face.numSlots)
	{
		return face.usedSlots++;
	}

	for (uint16_t tries = 0; tries < face.numSlots * 2; tries++)
	{
		uint16_t slot = face.clockHand++;
		if (face.clockHand >= face.numSlots)
		{
			face.clockHand = 0;
		}

		uint8_t flags = face.slotFlags[slot];
		if (flags & SLOT_PINNED)
		{
			continue;
		}
		if (flags & SLOT_REFERENCED)
		{
			face.slotFlags[slot] = flags & ~SLOT_REFERENCED;
			continue;
		}

		RemoveFromHash(face, slot);
		return slot;
	}

	return SLOT_NONE;
}

static uint16_t LookupSlot(HangulFace& face, uint16_t glyph)
{
	uint16_t bucket = glyph & face.hashMask;

	for (uint16_t slot = face.hashHead[bucket]; slot != SLOT_NONE; slot = face.slotNext[slot])
	{
		if (face.slotKey[slot] == glyph)
		{
			face.slotFlags[slot] |= SLOT_REFERENCED;
			face.hits++;
			return slot;
		}
	}

	face.misses++;

	uint16_t slot = AllocateSlot(face);
	if (slot == SLOT_NONE)
	{
		return SLOT_NONE;
	}

	uint16_t startTicks = ReadTicks();
	bool loaded = ReadRecord(face, glyph, face.slotData[slot]);
	face.missTicks += (uint16_t)(ReadTicks() - startTicks);

	uint8_t* record = face.slotData[slot];
	if (!loaded || record[0] >= face.boxHeight || record[1] >= face.boxHeight)
	{
		face.slotFlags[slot] = 0;
		return SLOT_NONE;
	}

	face.slotKey[slot] = glyph;
	face.slotFlags[slot] = SLOT_REFERENCED;
	face.slotNext[slot] = face.hashHead[bucket];
	face.hashHead[bucket] = slot;
	return slot;
}

static void* AllocateFaceMemory(HangulFace& face, unsigned int size)
{
	void* result = malloc(size);
	if (result)
	{
		memset(result, 0, size);
		face.memoryUsed += size;
	}
	return result;
}

static void FreeCache(HangulFace& face)
{
	if (face.slotData)
	{
		// Slots point into chunks, and the first slot of each chunk is what was allocated
		uint16_t slotsPerChunk = SLOT_CHUNK_SIZE / face.slotSize;
		for (uint16_t n = 0; n < face.numSlots; n += slotsPerChunk)
		{
			free(face.slotData[n]);
		}
	}
	free(face.slotData);
	free(face.slotKey);
	free(face.slotNext);
	free(face.slotFlags);
	free(face.hashHead);
}

static bool AllocateCache(HangulFace& face)
{
	uint16_t numSlots = Hangul::config.cacheSlots;
	uint16_t hashSize = 16;
	while (hashSize < numSlots)
	{
		hashSize <<= 1;
	}

	face.numSlots = numSlots;
	face.hashMask = hashSize - 1;
	face.slotData = (uint8_t**)AllocateFaceMemory(face, numSlots * sizeof(uint8_t*));
	face.slotKey = (uint16_t*)AllocateFaceMemory(face, numSlots * sizeof(uint16_t));
	face.slotNext = (uint16_t*)AllocateFaceMemory(face, numSlots * sizeof(uint16_t));
	face.slotFlags = (uint8_t*)AllocateFaceMemory(face, numSlots);
	face.hashHead = (uint16_t*)AllocateFaceMemory(face, hashSize * sizeof(uint16_t));

	if (!face.slotData || !face.slotKey || !face.slotNext || !face.slotFlags || !face.hashHead)
	{
		return false;
	}

	memset(face.slotKey, 0xff, numSlots * sizeof(uint16_t));
	memset(face.hashHead, 0xff, hashSize * sizeof(uint16_t));

	uint16_t slotsPerChunk = SLOT_CHUNK_SIZE / face.slotSize;
	uint8_t* chunk = NULL;
	for (uint16_t n = 0; n < numSlots; n++)
	{
		uint16_t chunkIndex = n % slotsPerChunk;
		if (chunkIndex == 0)
		{
			uint16_t chunkSlots = numSlots - n < slotsPerChunk ? numSlots - n : slotsPerChunk;
			chunk = (uint8_t*)AllocateFaceMemory(face, chunkSlots * face.slotSize);
			if (!chunk)
			{
				return false;
			}
		}
		face.slotData[n] = chunk + chunkIndex * face.slotSize;
	}

	return true;
}

#ifdef __DOS__
// Copies the KS X 1001 syllables and jamo into EMS or XMS so cache misses don't touch the disk
static void SetupStore(HangulFace& face)
{
	uint8_t mode = Hangul::config.storeMode;
	if (mode == Hangul::StoreFile)
	{
		return;
	}

	uint16_t numRecords = Hangul::ExtendedGlyphBase;
	bool useXMS = (mode == Hangul::StoreAuto || mode == Hangul::StoreXMS) && App::config.useXMS && xms.IsAvailable();
	bool useEMS = !useXMS && (mode == Hangul::StoreAuto || mode == Hangul::StoreEMS) && App::config.useEMS && ems.IsAvailable();

	if (useXMS)
	{
		face.storeOffset = xms.Reserve((long)numRecords * face.recordSize + 2);
		if (face.storeOffset < 0)
			return;
	}
	else if (useEMS)
	{
		face.recordsPerPage = (uint16_t)(EMS_PAGE_SIZE / face.slotSize);
		uint16_t numPages = (numRecords + face.recordsPerPage - 1) / face.recordsPerPage;
		face.storeOffset = ems.Reserve(numPages * EMS_PAGE_SIZE);
		if (face.storeOffset < 0)
			return;
	}
	else
	{
		return;
	}

	// Copy across in batches using the cache's first chunk as a buffer
	uint16_t batchRecords = (SLOT_CHUNK_SIZE / face.slotSize) < face.numSlots ? (SLOT_CHUNK_SIZE / face.slotSize) : face.numSlots;
	batchRecords = ((uint16_t)((batchRecords * face.slotSize - 2) / face.recordSize));
	uint8_t* buffer = face.slotData[0];

	if (lseek(face.file, HANGUL_HEADER_SIZE, SEEK_SET) != HANGUL_HEADER_SIZE)
	{
		return;
	}

	for (uint16_t first = 0; first < numRecords; first += batchRecords)
	{
		uint16_t count = numRecords - first < batchRecords ? numRecords - first : batchRecords;
		uint16_t bytes = count * face.recordSize;

		if (read(face.file, buffer, bytes) != bytes)
		{
			return;
		}

		if (useXMS)
		{
			if (!xms.Write(face.storeOffset + (long)first * face.recordSize, buffer, bytes))
				return;
		}
		else
		{
			for (uint16_t n = 0; n < count; n++)
			{
				uint16_t glyph = first + n;
				long offset = face.storeOffset + (long)(glyph / face.recordsPerPage) * EMS_PAGE_SIZE + (glyph % face.recordsPerPage) * face.slotSize;
				if (!ems.Write(offset, buffer + n * face.recordSize, face.recordSize))
					return;
			}
		}
	}

	face.store = useXMS ? Hangul::StoreXMS : Hangul::StoreEMS;
	face.storeRecords = numRecords;
}
#endif

static bool LoadFace(HangulFace& face, const char* fileName)
{
	uint8_t header[HANGUL_HEADER_SIZE];

	memset(&face, 0, sizeof(HangulFace));
	face.store = Hangul::StoreFile;

	face.file = open(fileName, O_RDONLY | O_BINARY);
	if (face.file == -1)
	{
		return false;
	}

	if (read(face.file, header, HANGUL_HEADER_SIZE) != HANGUL_HEADER_SIZE || memcmp(header, "HGF2", 4))
	{
		close(face.file);
		return false;
	}

	face.bitmapWidth = header[4];
	face.stride = header[5];
	face.boxHeight = header[6];
	face.boxAscent = header[7];
	face.advance = header[8];
	face.numGlyphs = header[10] | (header[11] << 8);
	face.recordSize = header[12] | (header[13] << 8);
	face.slotSize = (face.recordSize + 1) & ~1;

	// Drawing trusts these, so turn down a damaged file here
	if (!face.bitmapWidth || face.stride != (face.bitmapWidth + 7) >> 3 || !face.boxHeight || !face.advance
		|| face.recordSize != 2 + face.stride * face.boxHeight || face.slotSize > SLOT_CHUNK_SIZE / Hangul::MinCacheSlots
		|| face.numGlyphs < Hangul::ExtendedGlyphBase + (Hangul::NumSyllables - Hangul::NumKSSyllables)
		|| filelength(face.file) < HANGUL_HEADER_SIZE + (long)face.numGlyphs * face.recordSize)
	{
		close(face.file);
		return false;
	}

	if (!AllocateCache(face))
	{
		FreeCache(face);
		close(face.file);
		return false;
	}

#ifdef __DOS__
	SetupStore(face);
#endif

	strncpy(face.fileName, fileName, sizeof(face.fileName) - 1);
	face.loaded = true;
	return true;
}

// Lines the Hangul glyphs up with the baseline of a Latin font and makes room for them in its line height
static void BindFont(HangulBinding& binding, Font* font, HangulFace* face, bool mono)
{
	binding.font = font;
	binding.face = face;

	int baseline = font->glyphs['x' - FIRST_FONT_GLYPH].bottom + 1;
	int boxTop = baseline - face->boxAscent;
	if (boxTop < 0)
	{
		boxTop = 0;
	}
	binding.boxTop = (uint8_t)boxTop;

	// Keep a blank row under the Hangul so that lines don't touch
	int cellHeight = boxTop + face->boxHeight + 1;
	if (font->glyphHeight < cellHeight)
	{
		font->glyphHeight = (uint8_t)cellHeight;
	}

	binding.advance = face->advance;
	if (mono)
	{
		// A Hangul syllable takes two columns of monospaced text
		uint8_t twoColumns = font->glyphs['M' - FIRST_FONT_GLYPH].width * 2;
		if (binding.advance < twoColumns)
		{
			binding.advance = twoColumns;
		}
	}
}

// Fills the cache with common syllables and keeps them there
static void PreloadFace(HangulFace& face)
{
	uint16_t count = Hangul::config.preload;
	if (count > NUM_HANGUL_FREQUENT)
	{
		count = NUM_HANGUL_FREQUENT;
	}
	if (count > face.numSlots / 2)
	{
		count = face.numSlots / 2;
	}
	if (!count)
	{
		return;
	}

	// Load in file order so that the reads are sequential
	const unsigned int wantedSize = (Hangul::NumKSSyllables + 7) / 8;
	uint8_t* wanted = (uint8_t*)malloc(wantedSize);
	if (!wanted)
	{
		return;
	}
	memset(wanted, 0, wantedSize);
	for (uint16_t n = 0; n < count; n++)
	{
		uint16_t glyph = hangulFrequent[n];
		wanted[glyph >> 3] |= (1 << (glyph & 7));
	}

	for (uint16_t glyph = 0; glyph < Hangul::NumKSSyllables; glyph++)
	{
		if (wanted[glyph >> 3] & (1 << (glyph & 7)))
		{
			uint16_t slot = LookupSlot(face, glyph);
			if (slot != SLOT_NONE)
			{
				face.slotFlags[slot] |= SLOT_PINNED;
			}
		}
	}
	free(wanted);

	face.hits = face.misses = face.missTicks = 0;
}

// Brings -hgcache into range, and lowers it further when memory is short. Returns true if it changed
static bool LimitCacheSlots()
{
	uint16_t requested = Hangul::config.cacheSlots;
	uint16_t slots = requested;

	if (slots < Hangul::MinCacheSlots)
	{
		slots = Hangul::MinCacheSlots;
	}
	if (slots > Hangul::MaxCacheSlots)
	{
		slots = Hangul::MaxCacheSlots;
	}

#ifdef __DOS__
	if (slots > Hangul::DefaultCacheSlots)
	{
		long spare = (MemoryManager::GetConventionalMemoryAvailableKB() - CACHE_RESERVE_KB) * 1024L;
		if (spare < (long)slots * CACHE_SLOT_COST)
		{
			slots = spare > 0 ? (uint16_t)(spare / CACHE_SLOT_COST) : 0;
			if (slots < Hangul::DefaultCacheSlots)
			{
				slots = Hangul::DefaultCacheSlots;
			}
		}
	}
#endif

	Hangul::config.cacheSlots = slots;
	return slots != requested;
}

void Hangul::Init()
{
	if (!config.enabled)
	{
		return;
	}

	// Modes with their own small Latin fonts look for their own Hangul files first
	const char* packPrefix = Assets.packLetter == 'C' ? "HANCGA" : Assets.packLetter == 'L' ? "HANLOW" : NULL;
	int numLoaded = 0;
	bool cacheLimited = LimitCacheSlots();

	for (int size = 0; size < NUM_FONT_SIZES; size++)
	{
		char fileName[13];
		sizeFaces[size] = NULL;

		if (packPrefix)
		{
			snprintf(fileName, sizeof(fileName), "%s%d.FNT", packPrefix, size + 1);
			if (LoadFace(faces[size], fileName))
			{
				sizeFaces[size] = &faces[size];
			}
		}
		if (!sizeFaces[size])
		{
			snprintf(fileName, sizeof(fileName), "HAN%d.FNT", size + 1);
			if (LoadFace(faces[size], fileName))
			{
				sizeFaces[size] = &faces[size];
			}
		}
		if (sizeFaces[size])
		{
			numLoaded++;
		}
	}

	if (!numLoaded)
	{
		snprintf(warning, sizeof(warning), "Hangul fonts not found (HAN1-3.FNT)");
		return;
	}

	// A missing size borrows the nearest size that did load, the smaller one first
	static const int nearest[NUM_FONT_SIZES][2] = { { 1, 2 }, { 0, 2 }, { 1, 0 } };
	for (int size = 0; size < NUM_FONT_SIZES; size++)
	{
		if (sizeFaces[size])
		{
			continue;
		}
		for (int n = 0; n < 2; n++)
		{
			HangulFace& other = faces[nearest[size][n]];
			if (other.loaded)
			{
				sizeFaces[size] = &other;
				if (!warning[0])
				{
					snprintf(warning, sizeof(warning), "Hangul: HAN%d.FNT not found, using %s", size + 1, other.fileName);
				}
				break;
			}
		}
	}

	if (cacheLimited && !warning[0])
	{
		snprintf(warning, sizeof(warning), "Hangul: using -hgcache=%u (%d-%d, less if memory is low)", config.cacheSlots, MinCacheSlots, MaxCacheSlots);
	}

	for (int size = 0; size < NUM_FONT_SIZES; size++)
	{
		BindFont(bindings[size * 2], Assets.fonts[size], sizeFaces[size], false);
		BindFont(bindings[size * 2 + 1], Assets.monoFonts[size], sizeFaces[size], true);
	}

	for (int size = 0; size < NUM_FONT_SIZES; size++)
	{
		if (faces[size].loaded)
		{
			PreloadFace(faces[size]);
		}
	}
}

const char* Hangul::TakeWarning()
{
	static char shown[sizeof(warning)];

	if (!hangulSeen || !warning[0])
	{
		return NULL;
	}

	strcpy(shown, warning);
	warning[0] = '\0';
	return shown;
}

static HangulBinding* FindBinding(Font* font)
{
	if (lastBinding && lastBinding->font == font)
	{
		return lastBinding;
	}

	for (int n = 0; n < NUM_FONT_SIZES * 2; n++)
	{
		if (bindings[n].font == font && bindings[n].face)
		{
			lastBinding = &bindings[n];
			return lastBinding;
		}
	}
	return NULL;
}

Font::Glyph* HangulFetchGlyph(Font* font, unsigned char lead, const char*& text, uint8_t*& data, FontStyle::Type& style, uint8_t& advance)
{
	static Font::Glyph glyph;
	uint8_t bold = (style & FontStyle::Bold) ? 1 : 0;
	int glyphIndex = DecodeGlyph(lead, text);
	HangulBinding* binding = glyphIndex >= 0 ? FindBinding(font) : NULL;

	if (binding)
	{
		HangulFace* face = binding->face;

		// The advance keeps the bold pixel so that layout widths don't change
		if (bold && Hangul::config.boldMode == Hangul::BoldNone)
		{
			style = (FontStyle::Type)(style & ~FontStyle::Bold);
		}

		uint16_t slot = LookupSlot(*face, (uint16_t)glyphIndex);
		if (slot != SLOT_NONE)
		{
			uint8_t* record = face->slotData[slot];
			glyph.width = face->bitmapWidth;
			glyph.top = binding->boxTop + record[0];
			glyph.bottom = binding->boxTop + record[1];
			glyph.offset = 0;
			data = record + 2 + record[0] * face->stride;
			advance = binding->advance + bold;
			return &glyph;
		}
	}

	Font::Glyph* fallback = &font->glyphs['?' - FIRST_FONT_GLYPH];
	data = font->glyphData + fallback->offset;
	advance = fallback->width + bold;
	return fallback;
}

int HangulGetCharWidth(Font* font, const char* text, int& length, FontStyle::Type style)
{
	const char* next = text + 1;
	int glyphIndex = DecodeGlyph((uint8_t)*text, next);
	length = (int)(next - text);
	hangulSeen = true;

	HangulBinding* binding = glyphIndex >= 0 ? FindBinding(font) : NULL;
	if (!binding)
	{
		return font->GetGlyphWidth('?', style);
	}

	return binding->advance + ((style & FontStyle::Bold) ? 1 : 0);
}

void Hangul::GenerateStatusReport(char* outString, int size)
{
	static const char storeNames[] = "-FXE";
	int length = snprintf(outString, size, "HG");
	long memory = 0;
	long ticks = 0;

	for (int n = 0; n < NUM_FONT_SIZES && length < size; n++)
	{
		HangulFace* face = sizeFaces[n];
		if (face)
		{
			// File name without the extension, then where its glyphs live and cache hits/misses
			int nameLength = (int)(strchr(face->fileName, '.') ? strchr(face->fileName, '.') - face->fileName : strlen(face->fileName));
			length += snprintf(outString + length, size - length, " %.*s%c:%ld/%ld", nameLength, face->fileName, storeNames[face->store], face->hits, face->misses);
		}
		else
		{
			length += snprintf(outString + length, size - length, " -");
		}
	}

	for (int n = 0; n < NUM_FONT_SIZES; n++)
	{
		if (faces[n].loaded)
		{
			memory += faces[n].memoryUsed;
			ticks += faces[n].missTicks;
		}
	}

	if (length < size)
	{
		snprintf(outString + length, size - length, " %ldK c%u p%u %ldms", (memory + 512) / 1024, config.cacheSlots, config.preload, ticks * 55);
	}
}
