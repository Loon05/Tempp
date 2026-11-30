// C2Center.cpp - entry point (dialog based).
#include "pch.h"
#include "C2Center.h"
#include "MainDlg.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

CC2CenterApp theApp;

BEGIN_MESSAGE_MAP(CC2CenterApp, CWinApp)
END_MESSAGE_MAP()

BOOL CC2CenterApp::InitInstance()
{
    CWinApp::InitInstance();

    INITCOMMONCONTROLSEX icc = {};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    CMainDlg dlg;
    m_pMainWnd = &dlg;
    dlg.DoModal();
    return FALSE;
}
