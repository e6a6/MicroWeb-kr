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

#ifndef _APP_H_
#define _APP_H_

#include <stdio.h>
#include "Parser.h"
#include "Page.h"
#include "URL.h"
#include "Interface.h"
#include "Render.h"
#include "HTTP.h"

#ifdef _WIN32
#include <windows.h>
#define PATH_MAX MAX_PATH
#endif

#define MAX_PAGE_HISTORY_BUFFER_SIZE MAX_URL_LENGTH
#define APP_LOAD_BUFFER_SIZE 256
#define UPDATE_TIME_SLICE (CLOCKS_PER_SEC / 5)		// 200ms time slices for rendering / parsing content buffers

class HTTPRequest;
struct HTTPOptions;

struct LoadTask
{
	LoadTask() : type(LocalFile), fs(NULL), debugDumpFile(NULL), downloadFile(NULL) {}

	void Load(HTTPRequest::RequestType requestType, const char* url, HTTPOptions* options = NULL);
	void Stop();
	bool HasContent();
	bool IsBusy();
	size_t GetContent(char* buffer, size_t count);
	const char* GetURL();
	const char* GetContentType();

	enum Type
	{
		LocalFile,
		RemoteFile,
	};

	URL url;
	Type type;

	union
	{
		FILE* fs;
		HTTPRequest* request;
	};

	FILE* debugDumpFile;
	FILE* downloadFile;
};

struct Widget;

struct AppConfig
{
	bool loadImages : 1;
	bool dumpPage : 1;
	bool invertScreen : 1;
	bool useSwap : 1;
	bool useEMS : 1;
	bool useXMS : 1;
	bool noHome : 1;
};

class App
{
public:
	App();
	~App();

	void Run(int argc, char* argv[]);
	void Close() { running = false; }
	void OpenURL(HTTPRequest::RequestType requestType, const char* url, HTTPOptions* options = NULL);

	void PreviousPage();
	void NextPage();

	void StopLoad();
	// False if there is no page to reload
	bool ReloadPage();

	// Opens HOME.HTM from the current directory or next to MICROWEB.EXE
	bool OpenHomePage(bool reportMissing);
	// Opens about:help, or goes back to the page it was opened from
	void ToggleHelp();
	bool IsLoadingNewPage() { return requestedNewPage; }
	// Shown in the status bar once the page being loaded has finished
	void SetLoadDoneMessage(const char* message) { loadDoneMessage = message; }

	void BeginFileDownload(const char* savePath);
	void CancelFileDownload();
	void ShowErrorPage(const char* message);

	static App& Get() { return *app; }

	Page page;
	PageRenderer pageRenderer;
	HTMLParser parser;
	AppInterface ui;
	static AppConfig config;

	LoadTask pageLoadTask;
	LoadTask pageContentLoadTask;

	void LoadImageNodeContent(Node* node);

private:
	void ResetPage();
	void RequestNewPage(HTTPRequest::RequestType requestType, const char* url, HTTPOptions* options = NULL);

	void ShowNoHTTPSPage();
	void ShowInternalPage(const char* url);
	void ShowLoadDoneMessage();
	void ShowDownloadDialogPage();
	void ShowDownloadProgressPage(const char* savePath);
	void ShowDownloadEndedPage(const char* message);

	bool requestedNewPage;
	Node* loadTaskTargetNode;
	bool running;

	char pageHistoryBuffer[MAX_PAGE_HISTORY_BUFFER_SIZE];
	char* pageHistoryPtr;

	const char* exePath;
	const char* loadDoneMessage;
	// Scroll position of the page help was opened from, restored on the way back
	int helpReturnScrollY;

	static App* app;

	char loadBuffer[APP_LOAD_BUFFER_SIZE];
};


#endif
