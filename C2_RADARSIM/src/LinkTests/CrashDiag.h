#pragma once
// CrashDiag.h - chan doan thoat bat thuong cua LinkTests (khong anh huong ket qua test): neu tien trinh chet vi
// purecall / std::terminate / abort / SEH (access violation...), in ra stderr: loai su co, ma exception, ten test dang chay,
// thread (main hay thread khac) va stack co ten ham (dbghelp, doc PDB canh exe). Tien trinh van thoat voi ma goc.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dbghelp.h>
#include <crtdbg.h>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#pragma comment(lib, "dbghelp.lib")

namespace crashdiag {

inline const char*& CurTest() { static const char* t = "(chua chay test)"; return t; }
inline DWORD& MainTid() { static DWORD t = 0; return t; }
inline volatile LONG& Entered() { static volatile LONG e = 0; return e; }

inline void Backtrace(CONTEXT ctx) {
#ifdef _M_IX86
    HANDLE proc = GetCurrentProcess(), thr = GetCurrentThread();
    char dir[MAX_PATH] = { 0 }; GetModuleFileNameA(NULL, dir, MAX_PATH);
    char* sl = std::strrchr(dir, '\\'); if (sl) *sl = 0;
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(proc, dir, TRUE);
    STACKFRAME64 sf; std::memset(&sf, 0, sizeof(sf));
    sf.AddrPC.Offset = ctx.Eip; sf.AddrPC.Mode = AddrModeFlat;
    sf.AddrFrame.Offset = ctx.Ebp; sf.AddrFrame.Mode = AddrModeFlat;
    sf.AddrStack.Offset = ctx.Esp; sf.AddrStack.Mode = AddrModeFlat;
    for (int i = 0; i < 48; ++i) {
        if (!StackWalk64(IMAGE_FILE_MACHINE_I386, proc, thr, &sf, &ctx, NULL, SymFunctionTableAccess64, SymGetModuleBase64, NULL)) break;
        if (!sf.AddrPC.Offset) break;
        alignas(8) char buf[sizeof(SYMBOL_INFO) + 300]; SYMBOL_INFO* si = (SYMBOL_INFO*)buf;
        std::memset(buf, 0, sizeof(buf)); si->SizeOfStruct = sizeof(SYMBOL_INFO); si->MaxNameLen = 299;
        DWORD64 disp = 0; const char* nm = "?";
        if (SymFromAddr(proc, sf.AddrPC.Offset, &disp, si)) nm = si->Name;
        IMAGEHLP_LINE64 ln; std::memset(&ln, 0, sizeof(ln)); ln.SizeOfStruct = sizeof(ln); DWORD ld = 0;
        if (SymGetLineFromAddr64(proc, sf.AddrPC.Offset, &ld, &ln)) {
            const char* f = std::strrchr(ln.FileName, '\\'); f = f ? f + 1 : ln.FileName;
            std::fprintf(stderr, "    #%02d 0x%08llX %s+0x%llX  (%s:%lu)\n", i, (unsigned long long)sf.AddrPC.Offset, nm, (unsigned long long)disp, f, (unsigned long)ln.LineNumber);
        } else std::fprintf(stderr, "    #%02d 0x%08llX %s+0x%llX\n", i, (unsigned long long)sf.AddrPC.Offset, nm, (unsigned long long)disp);
    }
#else
    (void)ctx;
#endif
}

inline void Report(const char* what, unsigned long code, CONTEXT* ctx) {
    if (InterlockedExchange(&Entered(), 1)) return;                  // chi bao 1 lan
    DWORD tid = GetCurrentThreadId();
    std::fprintf(stderr, "\n[CRASHDIAG] %s code=0x%08lX test=%s thread=%lu (%s)\n", what, code, CurTest(), (unsigned long)tid,
                 tid == MainTid() ? "MAIN" : "thread phu");
    CONTEXT c; if (ctx) c = *ctx; else { std::memset(&c, 0, sizeof(c)); c.ContextFlags = CONTEXT_FULL; RtlCaptureContext(&c); }
    Backtrace(c);
    std::fflush(stderr);
}

inline LONG WINAPI SehFilter(EXCEPTION_POINTERS* ep) {
    Report("SEH exception chua xu ly", ep->ExceptionRecord->ExceptionCode, ep->ContextRecord);
    if (ep->ExceptionRecord->NumberParameters >= 2 && ep->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION)
        std::fprintf(stderr, "    access violation: %s dia chi 0x%p tai 0x%p\n", ep->ExceptionRecord->ExceptionInformation[0] ? "GHI" : "DOC",
                     (void*)ep->ExceptionRecord->ExceptionInformation[1], ep->ExceptionRecord->ExceptionAddress);
    return EXCEPTION_EXECUTE_HANDLER;
}
inline void __cdecl PureCall() { Report("PURE VIRTUAL CALL (R6025)", 0, NULL); _exit(3); }
inline void __cdecl Terminate() { Report("std::terminate", 0, NULL); _exit(3); }
inline void __cdecl OnAbort(int) { Report("abort()/SIGABRT", 0, NULL); _exit(3); }
inline void __cdecl InvalidParam(const wchar_t*, const wchar_t*, const wchar_t*, unsigned, uintptr_t) { Report("invalid parameter (CRT)", 0, NULL); _exit(3); }

inline void Install() {
    MainTid() = GetCurrentThreadId();
    SetUnhandledExceptionFilter(SehFilter);
    _set_purecall_handler(PureCall);
    std::set_terminate(Terminate);
    std::signal(SIGABRT, OnAbort);
    _set_invalid_parameter_handler(InvalidParam);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#ifdef _DEBUG
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE); _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE); _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
#endif
}

} // namespace crashdiag
