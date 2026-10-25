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

#ifndef _INTERFACE_H_
#define _INTERFACE_H_
#include "Platform.h"
#include "URL.h"
#include "Node.h"
#include "Nodes/Status.h"
#include "Nodes/Button.h"
#include "Nodes/Scroll.h"
#include "Menu.h"
#include "Features.h"

#define MAX_TITLE_LENGTH 80

class App;
class Node;
struct DrawContext;

class AppInterface
{
public:
	AppInterface(App& inApp);

	void Init();
	void Reset();
	void Update();

	void DrawInterfaceNodes(DrawContext& context);
	void UpdateAddressBar(const URL& url);

	void SetStatusMessage(const char* message, StatusBarNode::StatusType type);
	void ClearStatusMessage(StatusBarNode::StatusType type);

	void UpdatePageScrollBar();

	void SetTitle(const char* title);

	bool FocusNode(Node* node);
	Node* GetFocusedNode() { return focusedNode; }
	Node* GetHoverNode() { return hoverNode; }
	Node* GetRootInterfaceNode() { return rootInterfaceNode; }
	bool IsMenuButton(Node* node) { return node == menuButtonNode; }
	bool IsInterfaceNode(Node* node);
	bool IsOverNode(Node* node, int x, int y);

	int GetScrollPositionX() { return scrollPositionX; }
	int GetScrollPositionY() { return scrollPositionY; }
	void ScrollRelative(int delta);
	void ScrollAbsolute(int position);
	int GetPageHeightForDimensionScaling() { return pageHeightForDimensionScaling; }

	// Scroll to this position once the next page has been laid out that far (0 for none)
	void SetPendingScroll(int position) { pendingScrollY = position; }

	void RunCommand(int command);

	// The menu bar and the exit prompt draw over the screen. Page loading and rendering wait
	// while one is up, and the area they covered is drawn again when it goes
	bool IsModal() { return menuBar.IsOpen() || confirmingExit; }
	void BeginOverlay();
	void MarkOverlayArea(int left, int top, int right, int bottom);
	void EndOverlay();
	// True while a node must not draw itself because the menu covers the screen
	bool IsRedrawHeld(Node* node);
	bool IsRedrawHeldPending() { return redrawHeld; }

	Node* addressBarNode;
	URL addressBarURL;

	Rect windowRect;

	// For jumping to #name in the page
	const char* jumpTagName;
	Node* jumpNode;

private:
	void GenerateInterfaceNodes();

	Node* PickNode(int x, int y);

	void HandleClick(int mouseX, int mouseY);
	void HandleRelease(int mouseX, int mouseY);
	void HandleDrag(int mouseX, int mouseY);

	void CycleNodes(int direction);

	void ToggleStatusAndTitleBar();
	void DrawTitle();

	void BeginExitConfirm();
	void HandleExitConfirmKey(InputButtonCode key);
	void HandleExitConfirmClick(int x, int y);
	int ExitPromptWidth(int length);
	static const char exitPrompt[];
#if MW_FEATURE_TEXT_SIZE
	void ChangeFontSize(int offset);
#endif
	bool IsShowingHelp();

	static void OnMenuButtonPressed(Node* node);
	static void OnBackButtonPressed(Node* node);
	static void OnForwardButtonPressed(Node* node);
	static void OnAddressBarSubmit(Node* node);
	static void OnScrollBarMoved(Node* node);

	void TransformScreenToPage(int& x, int& y);

	App& app;

	Node* focusedNode;
	Node* hoverNode;
	int oldButtons;
	int oldMouseX, oldMouseY;
	int oldPageHeight;

	Node* rootInterfaceNode;
	Node* titleNode;
	ButtonNode::Data* menuButtonNode;
	ButtonNode::Data* backButtonNode;
	ButtonNode::Data* forwardButtonNode;
	StatusBarNode::Data* statusBarNode;
	ScrollBarNode::Data* scrollBarNode;

	int scrollPositionX;
	int scrollPositionY;
	int pageHeightForDimensionScaling;
	int pendingScrollY;

	MenuBar menuBar;
	bool confirmingExit;
	// Status bar was hidden (F3) and is shown at the bottom just for the exit prompt
	bool exitPromptMovedStatusBar;
	// A node wanted to draw while the menu was open, so everything is drawn again on close
	bool redrawHeld;
	bool overlayPausedRenderer;
	int overlayLeft, overlayTop, overlayRight, overlayBottom;

	char titleBuffer[MAX_TITLE_LENGTH];
};

#endif
