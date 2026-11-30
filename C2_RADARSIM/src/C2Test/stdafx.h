#pragma once

#include "ast/ToolsetGuard.h"

#ifndef VC_EXTRALEAN
#define VC_EXTRALEAN            // Exclude rarely-used stuff from Windows headers
#endif

#define _WIN32_WINNT 0x0601     // Windows 7 or higher

#include <afxwin.h>             // MFC core and standard components
#include <afxext.h>             // MFC extensions
#include <afxdialogex.h>        // MFC CDialogEx
#include <afxcmn.h>             // MFC support for Windows Common Controls
#include <afxsock.h>            // MFC socket extensions
