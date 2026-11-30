// RadarSim.h - lop ung dung MFC
#pragma once
#include "framework.h"

class CRadarSimApp : public CWinApp
{
public:
    CRadarSimApp() = default;

public:
    virtual BOOL InitInstance();
    virtual int  ExitInstance();

    DECLARE_MESSAGE_MAP()
};

extern CRadarSimApp theApp;
