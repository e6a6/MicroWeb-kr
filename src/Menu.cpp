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

#include "Features.h"

#if MW_FEATURE_MENU

#include <ctype.h>
#include "Menu.h"
#include "Interface.h"
#include "KeyCodes.h"
#include "DataPack.h"
#include "Draw/Surface.h"

// Space either side of a title in the bar, and inside the drop down border
#define MENU_TITLE_PADDING 6
#define MENU_ITEM_PADDING 4
#define MENU_SHORTCUT_GAP 16

#define BAR_SAVE_SLOT 0
#define DROP_SAVE_SLOT 1

// The first letter of each label is its hot key, so labels in one menu start with different letters
struct MenuItem
{
	const char* label;
	const char* shortcut;
	uint8_t command;
};

struct MenuInfo
{
	const char* title;
	const MenuItem* items;
	uint8_t numItems;
};

static const MenuItem fileItems[] =
{
	{ "Open URL", "F6", Command_OpenURL },
	{ "Reload", "F5", Command_Reload },
	{ "Home page", "", Command_Home },
	{ "Exit", "Alt+X", Command_Exit },
};

static const MenuItem goItems[] =
{
	{ "Back", "BkSp", Command_Back },
	{ "Forward", "", Command_Forward },
	{ "Home page", "", Command_Home },
	{ "Top of page", "Home", Command_PageTop },
	{ "End of page", "End", Command_PageEnd },
};

static const MenuItem viewItems[] =
{
#if MW_FEATURE_TEXT_SIZE
	{ "Smaller text", "F7", Command_FontSmaller },
	{ "Larger text", "F8", Command_FontLarger },
	{ "Normal text", "", Command_FontNormal },
#endif
	{ "Invert screen", "F2", Command_Invert },
	{ "Title/status bar", "F3", Command_ToggleBars },
	{ "Hangul/English", "Sh+Spc", Command_HangulToggle },
};

static const MenuItem helpItems[] =
{
	{ "Keys and options", "F1", Command_Help },
	{ "Memory info", "m", Command_MemoryInfo },
};

#define NUM_ITEMS(array) ((uint8_t)(sizeof(array) / sizeof(array[0])))

static const MenuInfo menus[] =
{
	{ "File", fileItems, NUM_ITEMS(fileItems) },
	{ "Go", goItems, NUM_ITEMS(goItems) },
	{ "View", viewItems, NUM_ITEMS(viewItems) },
	{ "Help", helpItems, NUM_ITEMS(helpItems) },
};

#define NUM_MENUS ((int)(sizeof(menus) / sizeof(menus[0])))

static Font* GetMenuFont()
{
	return Assets.GetFont(1, FontStyle::Regular);
}

static int FirstLetterWidth(Font* font, const char* text)
{
	char letter[2];
	letter[0] = text[0];
	letter[1] = '\0';
	return font->CalculateWidth(letter);
}

MenuBar::MenuBar(AppInterface& inUI) : ui(inUI)
{
	openMenu = -1;
	selectedItem = 0;
	dropX = 0;
	dropY = 0;
	dropWidth = 0;
	dropHeight = 0;
	barSaved = false;
	dropSaved = false;
}

int MenuBar::MenuForAltKey(InputButtonCode key)
{
	switch (key)
	{
	case KEYCODE_ALT_F:
		return 0;
	case KEYCODE_ALT_G:
		return 1;
	case KEYCODE_ALT_V:
		return 2;
	case KEYCODE_ALT_H:
		return 3;
	}
	return -1;
}

int MenuBar::GetBarHeight()
{
	return GetMenuFont()->glyphHeight;
}

int MenuBar::GetItemHeight()
{
	return GetMenuFont()->glyphHeight + 1;
}

int MenuBar::GetTitleX(int menuIndex)
{
	Font* font = GetMenuFont();
	int x = 2;
	for (int n = 0; n < menuIndex; n++)
	{
		x += font->CalculateWidth(menus[n].title) + MENU_TITLE_PADDING * 2;
	}
	return x;
}

void MenuBar::Open(int menuIndex)
{
	if (menuIndex < 0 || menuIndex >= NUM_MENUS)
	{
		return;
	}

	bool wasOpen = IsOpen();
	if (!wasOpen)
	{
		ui.BeginOverlay();

		Platform::input->HideMouse();
		barSaved = Platform::video->drawSurface->SaveRect(BAR_SAVE_SLOT, 0, 0, Platform::video->screenWidth, GetBarHeight());
		Platform::input->ShowMouse();
		if (!barSaved)
		{
			ui.MarkOverlayArea(0, 0, Platform::video->screenWidth, GetBarHeight());
		}

		DrawBar();
	}
	else
	{
		EraseDropDown();
		InvertTitle(openMenu);
	}

	openMenu = menuIndex;
	selectedItem = 0;
	InvertTitle(openMenu);
	DrawDropDown();
}

int MenuBar::MenuAtX(int x)
{
	if (x < GetTitleX(NUM_MENUS))
	{
		for (int n = NUM_MENUS - 1; n >= 0; n--)
		{
			if (x >= GetTitleX(n))
			{
				return n;
			}
		}
	}
	return -1;
}

void MenuBar::OpenAt(int x)
{
	int menuIndex = MenuAtX(x);
	Open(menuIndex >= 0 ? menuIndex : 0);
}

void MenuBar::Close()
{
	if (IsOpen())
	{
		openMenu = -1;

		DrawSurface* surface = Platform::video->drawSurface;
		Platform::input->HideMouse();
		if (!ui.IsRedrawHeldPending())
		{
			// Otherwise the whole screen is drawn again anyway
			surface->RestoreRect(DROP_SAVE_SLOT);
			surface->RestoreRect(BAR_SAVE_SLOT);
		}
		surface->FreeSavedRects();
		Platform::input->ShowMouse();
		barSaved = false;
		dropSaved = false;

		ui.EndOverlay();
	}
}

void MenuBar::InvertTitle(int menuIndex)
{
	Font* font = GetMenuFont();
	DrawContext context(Platform::video->drawSurface, 0, 0, Platform::video->screenWidth, Platform::video->screenHeight);
	int width = font->CalculateWidth(menus[menuIndex].title) + MENU_TITLE_PADDING * 2;

	Platform::input->HideMouse();
	context.surface->InvertRect(context, GetTitleX(menuIndex), 0, width, GetBarHeight());
	Platform::input->ShowMouse();
}

void MenuBar::DrawBar()
{
	Font* font = GetMenuFont();
	DrawContext context(Platform::video->drawSurface, 0, 0, Platform::video->screenWidth, Platform::video->screenHeight);
	uint8_t textColour = Platform::video->colourScheme.textColour;
	uint8_t fillColour = Platform::video->colourScheme.pageColour;
	int barHeight = GetBarHeight();

	Platform::input->HideMouse();
	context.surface->FillRect(context, 0, 0, Platform::video->screenWidth, barHeight, fillColour);

	for (int n = 0; n < NUM_MENUS; n++)
	{
		int x = GetTitleX(n) + MENU_TITLE_PADDING;
		context.surface->DrawString(context, font, menus[n].title, x, 0, textColour);
		context.surface->HLine(context, x, barHeight - 1, FirstLetterWidth(font, menus[n].title), textColour);
	}
	Platform::input->ShowMouse();
}

void MenuBar::DrawDropDown()
{
	Font* font = GetMenuFont();
	const MenuInfo& menu = menus[openMenu];
	DrawContext context(Platform::video->drawSurface, 0, 0, Platform::video->screenWidth, Platform::video->screenHeight);
	uint8_t textColour = Platform::video->colourScheme.textColour;
	uint8_t fillColour = Platform::video->colourScheme.pageColour;
	int itemHeight = GetItemHeight();

	int labelWidth = 0;
	int shortcutWidth = 0;
	for (int n = 0; n < menu.numItems; n++)
	{
		int width = font->CalculateWidth(menu.items[n].label);
		if (width > labelWidth)
			labelWidth = width;
		width = font->CalculateWidth(menu.items[n].shortcut);
		if (width > shortcutWidth)
			shortcutWidth = width;
	}

	dropWidth = labelWidth + MENU_SHORTCUT_GAP + shortcutWidth + MENU_ITEM_PADDING * 2 + 2;
	dropHeight = menu.numItems * itemHeight + 4;
	dropX = GetTitleX(openMenu);
	dropY = GetBarHeight();
	if (dropX + dropWidth > Platform::video->screenWidth)
	{
		dropX = Platform::video->screenWidth - dropWidth;
		if (dropX < 0)
			dropX = 0;
	}

	Platform::input->HideMouse();
	dropSaved = context.surface->SaveRect(DROP_SAVE_SLOT, dropX, dropY, dropWidth, dropHeight);
	if (!dropSaved)
	{
		ui.MarkOverlayArea(dropX, dropY, dropX + dropWidth, dropY + dropHeight);
	}
	context.surface->FillRect(context, dropX, dropY, dropWidth, dropHeight, fillColour);
	context.surface->HLine(context, dropX, dropY, dropWidth, textColour);
	context.surface->HLine(context, dropX, dropY + dropHeight - 1, dropWidth, textColour);
	context.surface->VLine(context, dropX, dropY, dropHeight, textColour);
	context.surface->VLine(context, dropX + dropWidth - 1, dropY, dropHeight, textColour);

	for (int n = 0; n < menu.numItems; n++)
	{
		int x = dropX + 1 + MENU_ITEM_PADDING;
		int y = dropY + 2 + n * itemHeight;
		const MenuItem& item = menu.items[n];
		context.surface->DrawString(context, font, item.label, x, y, textColour);
		context.surface->HLine(context, x, y + itemHeight - 2, FirstLetterWidth(font, item.label), textColour);

		int shortcutX = dropX + dropWidth - 1 - MENU_ITEM_PADDING - font->CalculateWidth(item.shortcut);
		context.surface->DrawString(context, font, item.shortcut, shortcutX, y, textColour);
	}
	Platform::input->ShowMouse();

	InvertItem(selectedItem);
}

void MenuBar::EraseDropDown()
{
	DrawContext context(Platform::video->drawSurface, 0, 0, Platform::video->screenWidth, Platform::video->screenHeight);
	Platform::input->HideMouse();
	if (dropSaved && !ui.IsRedrawHeldPending())
	{
		context.surface->RestoreRect(DROP_SAVE_SLOT);
	}
	else
	{
		// Put back on Close, as the area was marked when the drop down was drawn
		context.surface->FillRect(context, dropX, dropY, dropWidth, dropHeight, Platform::video->colourScheme.pageColour);
		ui.MarkOverlayArea(dropX, dropY, dropX + dropWidth, dropY + dropHeight);
	}
	dropSaved = false;
	Platform::input->ShowMouse();
}

void MenuBar::InvertItem(int itemIndex)
{
	DrawContext context(Platform::video->drawSurface, 0, 0, Platform::video->screenWidth, Platform::video->screenHeight);
	int itemHeight = GetItemHeight();

	Platform::input->HideMouse();
	context.surface->InvertRect(context, dropX + 2, dropY + 2 + itemIndex * itemHeight, dropWidth - 4, itemHeight);
	Platform::input->ShowMouse();
}

void MenuBar::Select(int itemIndex)
{
	int numItems = menus[openMenu].numItems;
	if (itemIndex < 0)
	{
		itemIndex = numItems - 1;
	}
	else if (itemIndex >= numItems)
	{
		itemIndex = 0;
	}

	if (itemIndex != selectedItem)
	{
		InvertItem(selectedItem);
		selectedItem = itemIndex;
		InvertItem(selectedItem);
	}
}

void MenuBar::Choose(int itemIndex)
{
	int command = menus[openMenu].items[itemIndex].command;
	Close();
	ui.RunCommand(command);
}

void MenuBar::HandleKey(InputButtonCode key)
{
	int altMenu = MenuForAltKey(key);
	if (altMenu >= 0)
	{
		if (altMenu == openMenu)
			Close();
		else
			Open(altMenu);
		return;
	}

	switch (key)
	{
	case KEYCODE_ESCAPE:
	case KEYCODE_F10:
		Close();
		return;
	case KEYCODE_ARROW_LEFT:
		Open(openMenu > 0 ? openMenu - 1 : NUM_MENUS - 1);
		return;
	case KEYCODE_ARROW_RIGHT:
		Open(openMenu < NUM_MENUS - 1 ? openMenu + 1 : 0);
		return;
	case KEYCODE_ARROW_UP:
		Select(selectedItem - 1);
		return;
	case KEYCODE_ARROW_DOWN:
		Select(selectedItem + 1);
		return;
	case KEYCODE_HOME:
	case KEYCODE_PAGE_UP:
		Select(0);
		return;
	case KEYCODE_END:
	case KEYCODE_PAGE_DOWN:
		Select(menus[openMenu].numItems - 1);
		return;
	case KEYCODE_ENTER:
		Choose(selectedItem);
		return;
	}

	if (key > ' ' && key < 128)
	{
		const MenuInfo& menu = menus[openMenu];
		for (int n = 0; n < menu.numItems; n++)
		{
			if (toupper(menu.items[n].label[0]) == toupper(key))
			{
				Choose(n);
				return;
			}
		}
	}
}

void MenuBar::HandleClick(int x, int y)
{
	int clickedMenu = MenuAtX(x);
	if (y < GetBarHeight() && clickedMenu >= 0)
	{
		if (clickedMenu == openMenu)
			Close();
		else
			Open(clickedMenu);
		return;
	}
	else if (x >= dropX && x < dropX + dropWidth && y >= dropY + 2 && y < dropY + dropHeight - 2)
	{
		Choose((y - dropY - 2) / GetItemHeight());
		return;
	}

	Close();
}

#endif
