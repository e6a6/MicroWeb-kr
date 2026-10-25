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

#ifndef _MENU_H_
#define _MENU_H_

#include "Platform.h"
#include "Features.h"

class AppInterface;

// Commands shared by the menu bar and the keyboard shortcuts
enum AppCommand
{
	Command_None,
	Command_OpenURL,
	Command_Reload,
	Command_Home,
	Command_Exit,
	Command_Back,
	Command_Forward,
	Command_PageTop,
	Command_PageEnd,
	Command_Invert,
	Command_ToggleBars,
	Command_HangulToggle,
	Command_FontSmaller,
	Command_FontLarger,
	Command_FontNormal,
	Command_Help,
	Command_MemoryInfo
};

#if MW_FEATURE_MENU

// Pull-down menu bar drawn over the title row (F10). While it is open the page
// renderer is paused and page loading waits, so nothing else draws under it
class MenuBar
{
public:
	MenuBar(AppInterface& inUI);

	bool IsOpen() { return openMenu >= 0; }
	void Open(int menuIndex);
	// Opens the menu whose title is at this x position in the bar, or the first one
	void OpenAt(int x);
	void Close();

	// Index of the menu opened by an Alt+letter key, or -1
	static int MenuForAltKey(InputButtonCode key);

	void HandleKey(InputButtonCode key);
	void HandleClick(int x, int y);

	int GetBarHeight();

private:
	void Select(int itemIndex);
	void InvertTitle(int menuIndex);
	void DrawBar();
	void DrawDropDown();
	void EraseDropDown();
	void InvertItem(int itemIndex);
	int GetTitleX(int menuIndex);
	int MenuAtX(int x);
	int GetItemHeight();
	void Choose(int itemIndex);

	AppInterface& ui;

	int openMenu;
	int selectedItem;

	// Screen area of the open drop down
	int dropX, dropY, dropWidth, dropHeight;

	// Whether the screen under the bar and the drop down was saved (DrawSurface::SaveRect).
	// What could not be saved is cleared instead and drawn again on Close
	bool barSaved;
	bool dropSaved;
};

#else

// Without the menu (Features.h) the calls to it do nothing and compile away
class MenuBar
{
public:
	MenuBar(AppInterface& inUI) {}

	bool IsOpen() { return false; }
	void Open(int menuIndex) {}
	void OpenAt(int x) {}
	void Close() {}
	static int MenuForAltKey(InputButtonCode key) { return -1; }
	void HandleKey(InputButtonCode key) {}
	void HandleClick(int x, int y) {}
	int GetBarHeight() { return 0; }
};

#endif

#endif
