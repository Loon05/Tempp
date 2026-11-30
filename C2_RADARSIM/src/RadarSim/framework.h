// framework.h - khung MFC + Winsock cho RadarSim.
// THU TU QUAN TRONG (da test voi cl 14.29 + SDK 10.0.19041):
//   1. _WIN32_WINNT   - truoc khi windows.h duoc keo boi MFC (tranh warning mac dinh MAXVER)
//   2. afxwin/afxext/afxdialogex/afxcmn  - MFC include windows.h TRUOC (yeu cau cua afxv_w32.h)
//   3. winsock2/ws2tcpip  - SAU afxwin; winsock2.h se khong keo windows.h lan nua (_INC_WINDOWS)
//   4. undef min/max  - windows.h dinh nghia macro min/max -> hong std::min/std::max
//   5. cac header STL
#pragma once

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601         // Windows 7+
#endif

#ifndef VC_EXTRALEAN
#define VC_EXTRALEAN
#endif

#include <afxwin.h>                 // MFC core
#include <afxext.h>                 // CListCtrl, toolbar
#include <afxdialogex.h>            // CDialogEx
#include <afxcmn.h>                 // common controls

#include <winsock2.h>               // UDP; PHAI sau afxwin (khong truoc - xem pch.h)
#include <ws2tcpip.h>

// windows.h (ke goi boi MFC) dinh nghia macro min/max -> hong std::min/std::max va <algorithm>.
// Khong dung NOMINMAX tu dau vi mot header MFC co the can macro do; undef SAU khi include MFC.
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

#include <string>
#include <vector>
#include <map>
#include <mutex>
#include <thread>
#include <atomic>
#include <memory>
#include <algorithm>
#include <cstdint>
