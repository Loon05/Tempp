// pch.h - precompiled header.
// THU TU BAT BUOC voi SDK 10.0.19041 + MFC:
//   afxwin (framework.h) TRUOC winsock2.
// Neu dao: winsock2.h tu keo windows.h -> afxv_w32.h:16 #error
//   "WINDOWS.H already included. MFC apps must not #include <Windows.h>" (C1189).
#pragma once

#include "framework.h"              // _WIN32_WINNT -> afxwin -> winsock2 -> undef min/max -> STL
#include "CDefine.h"                // hang so, WM_C2_* + CC_Events dung chung (Common)
