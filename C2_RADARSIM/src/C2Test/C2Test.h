#pragma once
#include "stdafx.h"

class C2TestApp : public CWinApp {
public:
    C2TestApp();
    virtual BOOL InitInstance() override;
};

extern C2TestApp theApp;
