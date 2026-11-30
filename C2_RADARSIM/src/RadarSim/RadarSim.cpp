// RadarSim.cpp - entry point ung dung MFC (dialog-based)
#include "pch.h"
#include "RadarSim.h"
#include "MainDlg.h"
#include "CSocket.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

CRadarSimApp theApp;

BEGIN_MESSAGE_MAP(CRadarSimApp, CWinApp)
END_MESSAGE_MAP()

BOOL CRadarSimApp::InitInstance()
{
    CWinApp::InitInstance();

    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    if (!C2_Socket::Startup()) {
        AfxMessageBox(_T("Khởi tạo Winsock thất bại!"), MB_ICONERROR);
        return FALSE;
    }

    CMainDlg dlg;
    m_pMainWnd = &dlg;
    dlg.DoModal();              // dong bo: dong dialog = ket thuc ung dung

    return FALSE;               // FALSE: khong truyen ToT cho CWinApp, thoat ngay
}

int CRadarSimApp::ExitInstance()
{
    C2_Socket::Cleanup();
    return CWinApp::ExitInstance();
}
