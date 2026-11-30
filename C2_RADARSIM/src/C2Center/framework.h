// framework.h - khung MFC cho C2Center.
// THU TU QUAN TRONG (da test voi cl 14.29 + SDK 10.0.19041 trong RadarSim):
//   1. _WIN32_WINNT truoc khi windows.h duoc keo boi MFC
//   2. afxwin/afxext/afxdialogex/afxcmn truoc winsock2
//   3. undef min/max (windows.h dinh nghia macro -> hong std::min/std::max)
//   4. STL
#pragma once

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#ifndef VC_EXTRALEAN
#define VC_EXTRALEAN
#endif

#include <afxwin.h>
#include <afxext.h>
#include <afxdialogex.h>
#include <afxcmn.h>
#include <atlconv.h>              // CA2W / CW2A (UTF-8 <-> CString)

#include <winsock2.h>
#include <ws2tcpip.h>

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

#include <string>
#include <vector>
#include <map>
#include <memory>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
