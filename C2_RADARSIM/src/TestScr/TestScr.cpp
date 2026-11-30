#include "TestScr.h"
#include "TestScrDlg.h"

TestScrApp theApp;

TestScrApp::TestScrApp() {}

BOOL TestScrApp::InitInstance() {
    CWinApp::InitInstance();

    if (!AfxSocketInit()) {
        AfxMessageBox(_T("Windows Sockets initialization failed."), MB_ICONERROR);
        return FALSE;
    }

    TestScrDlg dlg;
    m_pMainWnd = &dlg;
    dlg.DoModal();

    return FALSE;
}
