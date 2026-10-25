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

#ifndef _HANIME_H_
#define _HANIME_H_

#include <stdint.h>

// Dubeolsik (2-set) Hangul composition. Letters typed in Hangul mode build up one
// syllable at a time; finished and composing syllables come out in the internal
// encoding used by page text (see Font.h)
class HangulInput
{
public:
	HangulInput() { Reset(); }

	static bool IsHangulMode() { return hangulMode; }
	static void ToggleMode();

	void Reset();
	bool IsComposing() const { return cho != 0 || jung1 != 0; }

	// Feeds an ASCII key. Returns false if the key is not a jamo key, which leaves the
	// composition untouched. A syllable finished by this key is written to commit
	// (room for 4 bytes) with its length in commitLength
	bool AddKey(int key, char* commit, int& commitLength);

	// Removes the last jamo typed. Returns false if nothing was being composed
	bool Backspace();

	// Writes the syllable being composed (room for 4 bytes). Returns the length, 0 if none
	int Encode(char* out) const;

private:
	static bool hangulMode;

	// Compatibility jamo index + 1 (0 = empty) of each part
	uint8_t cho;
	uint8_t jung1, jung2;
	uint8_t jong1, jong2;
};

#endif
