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

// Built in pages (about:help, about:blank) and finding the start page. Only used now and then,
// so it sits in an overlay (MicroWeb.lnk) and is read in when needed

#include <stdio.h>
#include <string.h>
#include <i86.h>
#include "App.h"
#include "Features.h"

// Code in an overlay runs from the overlay area, but the linker gives references into it the
// segment of the overlay's entry vectors, so text kept with the code is found through CS
static unsigned int CodeSegment();
#pragma aux CodeSegment = "mov ax, cs" value [ax];

#if MW_FEATURE_HELP
// In this module's code segment rather than the data segment, so the text is only in memory
// while the overlay holding this module is. parser.Write copies it as it goes and calls nothing
// in the same overlay group, so it stays loaded while it is read
static const char __based(__segname("_CODE")) helpPage[] =
	"<html><head><title>MicroWeb help</title></head><body>"
	"<h2>Keys</h2>"
	"<b>F1</b> Help, again or Esc to go back<br>"
	"<b>F10</b> or <b>Alt</b>+F/G/V/H  Menu, or click the title bar or the menu button<br>"
	"<b>F6</b> or Ctrl+L  Address bar<br>"
	"<b>F5</b> Reload  <b>Backspace</b> Back<br>"
	"<b>F7</b> / <b>F8</b> or - / +  Smaller / larger text<br>"
	"<b>F2</b> Invert screen  <b>F3</b> Hide title and status bar<br>"
	"<b>Tab</b> / Shift+Tab  Next / previous link or field<br>"
	"<b>Enter</b> Follow link or press button<br>"
	"<b>Arrows</b>, PgUp / PgDn, Home / End  Scroll<br>"
	"<b>Shift+Space</b> or right Alt  Hangul / English input<br>"
	"<b>m</b> Memory info  <b>k</b> Hangul font info<br>"
	"<b>Esc</b> or Alt+X  Exit, press again or Y to confirm<br>"
	"<h2>Start page</h2>"
	"HOME.HTM in the current directory or next to MICROWEB.EXE opens at start-up "
	"and from Go / Home page. Edit it to make your own start page.<br>"
	"<h2>Command line</h2>"
	"MICROWEB [options] [URL or file]<br>"
	"<b>-nohome</b> Start with an empty page<br>"
	"<b>-video=X</b> Video mode letter from the start-up menu<br>"
	"<b>-invert</b> Inverted monochrome screen<br>"
	"<b>-noimages</b> No image decoders, saves memory<br>"
	"<b>-noems</b> / <b>-noxms</b> Do not use EMS / XMS<br>"
	"<b>-useswap</b> Swap to disk (experimental)<br>"
	"<b>-italic=N</b> Italic lean 0-2<br>"
	"<b>-nohangul</b> Do not load Hangul fonts<br>"
	"<b>-hgbold=none</b> Hangul without bold<br>"
	"<b>-hgcache=N</b> Hangul glyphs cached per size (16-1024, default 128)<br>"
	"<b>-hgpre=N</b> Preload common syllables (0-281)<br>"
	"<b>-hgstore=auto|file|xms|ems</b> Where Hangul glyphs are kept<br>"
	"</body></html>";
#else
static const char __based(__segname("_CODE")) helpPage[] =
	"<html><head><title>MicroWeb help</title></head><body>"
	"Help is not included in this build of MicroWeb, see the README.</body></html>";
#endif

void App::ShowInternalPage(const char* url)
{
	StopLoad();
	requestedNewPage = false;
	loadTaskTargetNode = nullptr;
	ResetPage();

	page.pageURL = url;
	ui.UpdateAddressBar(page.pageURL);

	if (!stricmp(url, "about:help"))
	{
		parser.Write((const char*)MK_FP(CodeSegment(), (unsigned int)helpPage));
	}
	else
	{
		page.SetTitle("MicroWeb");
		parser.Write("<html></html>");
	}
	parser.Finish();
}

bool App::OpenHomePage(bool reportMissing)
{
	// Big enough for a DOS path to MICROWEB.EXE with its name swapped for HOME.HTM
	char path[160];
	strcpy(path, "HOME.HTM");

	FILE* fs = fopen(path, "rb");
	if (!fs && exePath)
	{
		const char* name = exePath;
		for (const char* ptr = exePath; *ptr; ptr++)
		{
			if (*ptr == '\\' ||*ptr == '/' || *ptr == ':')
			{
				name = ptr + 1;
			}
		}

		int dirLength = (int)(name - exePath);
		if (dirLength > 0 && dirLength + 9 < (int)sizeof(path))
		{
			memcpy(path, exePath, dirLength);
			strcpy(path + dirLength, "HOME.HTM");
			fs = fopen(path, "rb");
		}
	}

	if (!fs)
	{
		if (reportMissing)
		{
			ui.SetStatusMessage("HOME.HTM not found", StatusBarNode::GeneralStatus);
		}
		return false;
	}

	fclose(fs);
	OpenURL(HTTPRequest::Get, path);
	return true;
}

void App::ToggleHelp()
{
	if (strcmp(page.pageURL.url, "about:help"))
	{
		helpReturnScrollY = ui.GetScrollPositionY();
		OpenURL(HTTPRequest::Get, "about:help");
	}
	else if (pageHistoryPtr > pageHistoryBuffer)
	{
		PreviousPage();
	}
	else
	{
		// Help was the first page, so there is nothing to go back to
		RequestNewPage(HTTPRequest::Get, "about:blank");
		ui.FocusNode(ui.addressBarNode);
	}
}
