#pragma once
// Local.h (Trung tam) - C2_Local: UserID cua Trung tam, tham so ket noi, thong ke
#include <atomic>
#include <string>
#include "Define.h"
#include <windows.h>

class C2_Local {
public:
    uint16_t userId = 1;
    int keepAliveSec = C2_KEEPALIVE_SEC, retrySec = C2_RETRY_SEC, backoffSec = C2_BACKOFF_SEC, timeoutSec = C2_SESS_TIMEOUT;
    std::atomic<uint64_t> txBlocks{0}, rxBlocks{0}, txBytes{0}, rxBytes{0};

    bool Load(const std::string& ini) {          // center.ini
        userId       = (uint16_t)GetPrivateProfileIntA("Center", "UserID", 1, ini.c_str());
        keepAliveSec = GetPrivateProfileIntA("Net", "KeepAliveSec", keepAliveSec, ini.c_str());
        retrySec     = GetPrivateProfileIntA("Net", "RetrySec", retrySec, ini.c_str());
        backoffSec   = GetPrivateProfileIntA("Net", "BackoffSec", backoffSec, ini.c_str());
        timeoutSec   = GetPrivateProfileIntA("Net", "TimeoutSec", timeoutSec, ini.c_str());
        return true;
    }
};
