// LinkTypes.cpp - lich thu ket noi lai (C-08).
#include "link/LinkTypes.h"
#pragma comment(lib, "ws2_32.lib")

namespace lnk {

double RetryDelaySec(int attemptsMade) {
    if (attemptsMade <= 0) return 0.0;      // lan dau (hoac gia tri am): gui ngay
    if (attemptsMade <= 2) return 60.0;     // thu lai 1, 2: sau 60 s
    return 300.0;                           // sau do dinh ky 300 s
}

} // namespace lnk
