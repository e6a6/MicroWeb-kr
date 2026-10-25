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

#ifndef _FEATURES_H_
#define _FEATURES_H_

// Optional features, all on by default. A smaller build can turn any of them off at compile
// time, for example from project/DOS:  wmake FEATURES="-dMW_FEATURE_MENU=0 -dMW_FEATURE_HELP=0"
// (the Makefile doesn't track headers, so delete the .obj files first)

// F10 menu bar, the menu button and title bar click, and saving the screen under the menu
#ifndef MW_FEATURE_MENU
#define MW_FEATURE_MENU 1
#endif

// F1 help page (about:help) with the keys and command line options
#ifndef MW_FEATURE_HELP
#define MW_FEATURE_HELP 1
#endif

// F7 / F8 smaller and larger page text
#ifndef MW_FEATURE_TEXT_SIZE
#define MW_FEATURE_TEXT_SIZE 1
#endif

#endif
