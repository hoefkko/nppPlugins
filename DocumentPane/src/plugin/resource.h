// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#define DP_VERSION_MAJOR 1
#define DP_VERSION_MINOR 0
#define DP_VERSION_PATCH 0
#define DP_VERSION_STRING "1.0.0"

// Dialogs
#define IDD_DOCUMENTPANE        2000
#define IDD_SETTINGS            2100
#define IDD_CLOSEUNTITLED       2200
#define IDD_ABOUT               2300

// Panel controls (created at run time)
#define IDC_TOOLBAR             2001
#define IDC_FILTER              2002
#define IDC_FILTERCLEAR         2003
#define IDC_LIST                2004

// Panel toolbar buttons
#define IDC_TB_NEW              2010
#define IDC_TB_OPEN             2011
#define IDC_TB_SAVE             2012
#define IDC_TB_SAVEAS           2013
#define IDC_TB_PREV             2014
#define IDC_TB_NEXT             2015
#define IDC_TB_SHOWACTIVE       2016

// Settings dialog
#define IDC_SHADING_GROUP       2101
#define IDC_SHADING_ENABLE      2102
#define IDC_VIEWSHADE_LABEL     2103
#define IDC_VIEWSHADE           2104
#define IDC_EDITSHADE_LABEL     2105
#define IDC_EDITSHADE           2106
#define IDC_RESETCOLORS         2107
#define IDC_LIST_GROUP          2108
#define IDC_SORTBY_LABEL        2109
#define IDC_SORTBY              2110
#define IDC_UNTITLEDFIRST       2111
#define IDC_SHOWTOOLBAR         2112
#define IDC_CLOSEBUTTON         2113
#define IDC_MIDDLECLICK         2114
#define IDC_APPLY               2115

// Close Untitled dialog
#define IDC_CU_TEXT             2201
#define IDC_CU_LIST             2202
#define IDC_CU_SAVE             2203
#define IDC_CU_DISCARD          2204

// About dialog
#define IDC_ABOUT_TITLE         2301
#define IDC_ABOUT_TEXT          2302
#define IDC_ABOUT_LINK          2303
#define IDC_ABOUT_ICON          2304

// Icons. Each toolbar icon has a light (L) and dark (D) variant.
#define IDI_PANE_L              3000
#define IDI_PANE_D              3001
#define IDI_NEW_L               3002
#define IDI_NEW_D               3003
#define IDI_OPEN_L              3004
#define IDI_OPEN_D              3005
#define IDI_SAVE_L              3006
#define IDI_SAVE_D              3007
#define IDI_SAVEAS_L            3008
#define IDI_SAVEAS_D            3009
#define IDI_PREV_L              3010
#define IDI_PREV_D              3011
#define IDI_NEXT_L              3012
#define IDI_NEXT_D              3013
#define IDI_SHOWACTIVE_L        3014
#define IDI_SHOWACTIVE_D        3015
#define IDI_MODIFIED            3016
#define IDI_READONLY            3017
#define IDI_UNTITLED            3018

// Bitmap for Notepad++'s "standard icons" toolbar mode.
#define IDB_PANE_TOOLBAR        3100
