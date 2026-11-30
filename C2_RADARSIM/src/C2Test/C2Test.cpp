#include "C2Test.h"
#include "C2TestDlg.h"

C2TestApp theApp;

C2TestApp::C2TestApp() {}

BOOL C2TestApp::InitInstance() {
    CWinApp::InitInstance();

    if (!AfxSocketInit()) {
        AfxMessageBox(_T("Windows Sockets initialization failed."), MB_ICONERROR);
        return FALSE;
    }

    C2TestDlg dlg;
    m_pMainWnd = &dlg;
    dlg.DoModal();

    return FALSE;
}
