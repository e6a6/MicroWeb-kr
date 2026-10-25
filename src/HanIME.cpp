//
// Hangul input for MicroWeb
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

#include "HanIME.h"
#include "Hangul.h"

// Jamo are numbered as Unicode compatibility jamo (U+3131 + n): consonants 0-29, vowels 30-50.
// The vowels are in the same order as the jungseong used to build syllables
#define FIRST_VOWEL 30
#define NO_JAMO 0xff

bool HangulInput::hangulMode = false;

// Dubeolsik layout for 'a' to 'z', unshifted and shifted
static const uint8_t lowerKeys[26] =
{
	16, 47, 25, 22, 6, 8, 29, 38, 32, 34, 30, 50, 48,		// ㅁ ㅠ ㅊ ㅇ ㄷ ㄹ ㅎ ㅗ ㅑ ㅓ ㅏ ㅣ ㅡ
	43, 31, 35, 17, 0, 3, 20, 36, 28, 23, 27, 42, 26		// ㅜ ㅐ ㅔ ㅂ ㄱ ㄴ ㅅ ㅕ ㅍ ㅈ ㅌ ㅛ ㅋ
};

static const uint8_t upperKeys[26] =
{
	16, 47, 25, 22, 7, 8, 29, 38, 32, 34, 30, 50, 48,		// E = ㄸ
	43, 33, 37, 18, 1, 3, 21, 36, 28, 24, 27, 42, 26		// O P Q R T W = ㅒ ㅖ ㅃ ㄲ ㅆ ㅉ
};

// Consonant to choseong index
static const uint8_t choIndex[FIRST_VOWEL] =
{
	0, 1, NO_JAMO, 2, NO_JAMO, NO_JAMO, 3, 4, 5,
	NO_JAMO, NO_JAMO, NO_JAMO, NO_JAMO, NO_JAMO, NO_JAMO, NO_JAMO,
	6, 7, 8, NO_JAMO, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18
};

// Consonant to jongseong index, 0 if it can't end a syllable (ㄸ ㅃ ㅉ)
static const uint8_t jongIndex[FIRST_VOWEL] =
{
	1, 2, 3, 4, 5, 6, 7, 0, 8, 9, 10, 11, 12, 13, 14, 15,
	16, 17, 0, 18, 19, 20, 21, 22, 0, 23, 24, 25, 26, 27
};

// Pairs that make double final consonants and compound vowels: first, second, result
static const uint8_t combinations[][3] =
{
	{ 0, 20, 2 }, { 3, 23, 4 }, { 3, 29, 5 }, { 8, 0, 9 }, { 8, 16, 10 }, { 8, 17, 11 },
	{ 8, 20, 12 }, { 8, 27, 13 }, { 8, 28, 14 }, { 8, 29, 15 }, { 17, 20, 19 },
	{ 38, 30, 39 }, { 38, 31, 40 }, { 38, 50, 41 }, { 43, 34, 44 }, { 43, 35, 45 },
	{ 43, 50, 46 }, { 48, 50, 49 }
};

static int Combine(int first, int second)
{
	for (int n = 0; n < (int)(sizeof(combinations) / sizeof(combinations[0])); n++)
	{
		if (combinations[n][0] == first && combinations[n][1] == second)
		{
			return combinations[n][2];
		}
	}
	return -1;
}

static int KeyToJamo(int key)
{
	if (key >= 'a' && key <= 'z')
	{
		return lowerKeys[key - 'a'];
	}
	if (key >= 'A' && key <= 'Z')
	{
		return upperKeys[key - 'A'];
	}
	return -1;
}

void HangulInput::ToggleMode()
{
	if (Hangul::config.enabled)
	{
		hangulMode = !hangulMode;
	}
}

void HangulInput::Reset()
{
	cho = 0;
	jung1 = jung2 = 0;
	jong1 = jong2 = 0;
}

bool HangulInput::AddKey(int key, char* commit, int& commitLength)
{
	commitLength = 0;

	int jamo = KeyToJamo(key);
	if (jamo < 0)
	{
		return false;
	}

	if (jamo < FIRST_VOWEL)
	{
		if (cho && jung1 && !jong1 && jongIndex[jamo])
		{
			jong1 = (uint8_t)(jamo + 1);
			return true;
		}
		if (jong1 && !jong2 && Combine(jong1 - 1, jamo) >= 0)
		{
			jong2 = (uint8_t)(jamo + 1);
			return true;
		}
		if (IsComposing())
		{
			commitLength = Encode(commit);
			Reset();
		}
		cho = (uint8_t)(jamo + 1);
		return true;
	}

	if (jong1)
	{
		// The last final consonant moves to start the next syllable: 닭 + ㅏ = 달가
		uint8_t moved;
		if (jong2)
		{
			moved = jong2;
			jong2 = 0;
		}
		else
		{
			moved = jong1;
			jong1 = 0;
		}
		commitLength = Encode(commit);
		Reset();
		cho = moved;
	}
	else if (jung1)
	{
		if (!jung2 && Combine(jung1 - 1, jamo) >= 0)
		{
			jung2 = (uint8_t)(jamo + 1);
			return true;
		}
		commitLength = Encode(commit);
		Reset();
	}

	jung1 = (uint8_t)(jamo + 1);
	return true;
}

bool HangulInput::Backspace()
{
	if (jong2)
		jong2 = 0;
	else if (jong1)
		jong1 = 0;
	else if (jung2)
		jung2 = 0;
	else if (jung1)
		jung1 = 0;
	else if (cho)
		cho = 0;
	else
		return false;

	return true;
}

int HangulInput::Encode(char* out) const
{
	long codepoint;
	int jung = jung2 ? Combine(jung1 - 1, jung2 - 1) : jung1 - 1;

	if (cho && jung1)
	{
		int jong = 0;
		if (jong1)
		{
			jong = jongIndex[jong2 ? Combine(jong1 - 1, jong2 - 1) : jong1 - 1];
		}
		codepoint = 0xac00L + ((long)choIndex[cho - 1] * 21 + (jung - FIRST_VOWEL)) * 28 + jong;
	}
	else if (cho)
	{
		codepoint = 0x3131L + cho - 1;
	}
	else if (jung1)
	{
		codepoint = 0x3131L + jung;
	}
	else
	{
		out[0] = '\0';
		return 0;
	}

	return Hangul::EncodeUnicode(codepoint, out);
}
