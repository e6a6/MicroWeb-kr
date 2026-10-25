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

// Commands from the menu and the keyboard, and the exit prompt. None of this runs while a page
// loads or draws, so it sits in an overlay (MicroWeb.lnk) and is read in when needed

#include <stdio.h>
#include "Platform.h"
#include "Interface.h"
#include "App.h"
#include "KeyCodes.h"
#include "DataPack.h"
#include "HanIME.h"
#include "Memory/Memory.h"
#include "Features.h"

void AppInterface::RunCommand(int command)
{
	switch (command)
	{
	case Command_OpenURL:
		FocusNode(addressBarNode);
		break;
	case Command_Reload:
		app.ReloadPage();
		break;
	case Command_Home:
		app.OpenHomePage(true);
		break;
	case Command_Exit:
		// Chosen from the menu on purpose, so no question
		app.Close();
		break;
	case Command_Back:
		app.PreviousPage();
		break;
	case Command_Forward:
		app.NextPage();
		break;
	case Command_PageTop:
		ScrollAbsolute(0);
		break;
	case Command_PageEnd:
		{
			int end = app.pageRenderer.GetVisiblePageHeight() - windowRect.height;
			if (end > 0)
			{
				ScrollAbsolute(end);
			}
		}
		break;
	case Command_Invert:
		Platform::video->InvertVideoOutput();
		break;
	case Command_ToggleBars:
		ToggleStatusAndTitleBar();
		break;
	case Command_HangulToggle:
		HangulInput::ToggleMode();
		statusBarNode->Redraw();
		break;
#if MW_FEATURE_TEXT_SIZE
	case Command_FontSmaller:
		ChangeFontSize(Assets.fontSizeOffset - 1);
		break;
	case Command_FontLarger:
		ChangeFontSize(Assets.fontSizeOffset + 1);
		break;
	case Command_FontNormal:
		ChangeFontSize(0);
		break;
#endif
	case Command_Help:
		app.ToggleHelp();
		break;
	case Command_MemoryInfo:
		{
			char tempMessage[100];
			MemoryManager::GenerateMemoryReport(tempMessage);
			SetStatusMessage(tempMessage, StatusBarNode::GeneralStatus);
		}
		break;
	}
}

bool AppInterface::IsShowingHelp()
{
	return !strcmp(app.page.pageURL.url, "about:help");
}

#if MW_FEATURE_TEXT_SIZE
void AppInterface::ChangeFontSize(int offset)
{
	// Kept until the reloaded page has finished, which shows it in the status bar
	static char message[32];

	if (offset < -MAX_FONT_SIZE_OFFSET)
	{
		offset = -MAX_FONT_SIZE_OFFSET;
	}
	else if (offset > MAX_FONT_SIZE_OFFSET)
	{
		offset = MAX_FONT_SIZE_OFFSET;
	}

	if (offset == 0)
	{
		strcpy(message, "Text size: normal");
	}
	else
	{
		snprintf(message, sizeof(message), "Text size: %s%d", offset > 0 ? "+" : "", offset);
	}

	if (offset != Assets.fontSizeOffset)
	{
		// Keep roughly the same text at the top of the window
		int oldHeight = Assets.GetPageFont(1, FontStyle::Regular)->glyphHeight;
		Assets.fontSizeOffset = offset;
		int newHeight = Assets.GetPageFont(1, FontStyle::Regular)->glyphHeight;
		int scroll = (int)((long)scrollPositionY * newHeight / oldHeight);

		if (app.ReloadPage())
		{
			SetPendingScroll(scroll);
			app.SetLoadDoneMessage(message);
		}
	}

	SetStatusMessage(message, StatusBarNode::GeneralStatus);
}
#endif

const char AppInterface::exitPrompt[] = "Exit MicroWeb?  [Yes]  [No]";

void AppInterface::BeginExitConfirm()
{
	BeginOverlay();
	confirmingExit = true;

	// With the status bar hidden (F3) it is brought up at the bottom just for the question
	exitPromptMovedStatusBar = false;
	if (statusBarNode->anchor.y >= Platform::video->screenHeight)
	{
		statusBarNode->anchor.y -= statusBarNode->size.y;
		exitPromptMovedStatusBar = true;
		MarkOverlayArea(0, statusBarNode->anchor.y, Platform::video->screenWidth, Platform::video->screenHeight);
	}

	SetStatusMessage(exitPrompt, StatusBarNode::HoverStatus);
	statusBarNode->Redraw();
}

// Width in the status bar font of the start of the exit prompt up to position
int AppInterface::ExitPromptWidth(int length)
{
	char part[sizeof(exitPrompt)];
	strncpy(part, exitPrompt, length);
	part[length] = '\0';
	return statusBarNode->GetStyleFont()->CalculateWidth(part);
}

void AppInterface::HandleExitConfirmClick(int x, int y)
{
	// [Yes] and [No] are found by measuring the prompt as the status bar draws it
	if (y >= statusBarNode->anchor.y && y < statusBarNode->anchor.y + statusBarNode->size.y)
	{
		int yesStart = (int)(strstr(exitPrompt, "[Yes]") - exitPrompt);
		int noStart = (int)(strstr(exitPrompt, "[No]") - exitPrompt);
		int left = statusBarNode->anchor.x + 1;
		int yesLeft = left + ExitPromptWidth(yesStart);
		int yesRight = left + ExitPromptWidth(yesStart + 5);
		int noLeft = left + ExitPromptWidth(noStart);
		int noRight = left + ExitPromptWidth(noStart + 4);

		if (x >= yesLeft && x < yesRight)
		{
			app.Close();
			return;
		}
		if (x >= yesRight && x < noLeft)
		{
			// The gap between the two answers does nothing
			return;
		}
		if (x < yesLeft && x >= left)
		{
			// Nor does the question itself
			return;
		}
		if (x >= noRight)
		{
			return;
		}
	}

	HandleExitConfirmKey('n');
}

void AppInterface::HandleExitConfirmKey(InputButtonCode key)
{
	// Pressing an exit key again also answers yes
	if (key == 'y' || key == 'Y' || key == KEYCODE_ENTER || key == KEYCODE_ESCAPE || key == KEYCODE_ALT_X)
	{
		app.Close();
		return;
	}

	confirmingExit = false;
	ClearStatusMessage(StatusBarNode::HoverStatus);
	if (exitPromptMovedStatusBar)
	{
		statusBarNode->anchor.y += statusBarNode->size.y;
		exitPromptMovedStatusBar = false;
	}
	EndOverlay();
}
