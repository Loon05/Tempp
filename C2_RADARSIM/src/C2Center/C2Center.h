// C2Center.h - lop ung dung MFC.
#pragma once
#include "framework.h"

class CC2CenterApp : public CWinApp
{
public:
    CC2CenterApp() = default;

    virtual BOOL InitInstance();

    DECLARE_MESSAGE_MAP()
};

extern CC2CenterApp theApp;
