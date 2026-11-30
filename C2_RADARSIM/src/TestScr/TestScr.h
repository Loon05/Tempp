#pragma once
#include "stdafx.h"

class TestScrApp : public CWinApp {
public:
    TestScrApp();
    virtual BOOL InitInstance() override;
};

extern TestScrApp theApp;
