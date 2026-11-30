#include "ast/Util.h"
#include <cstdio>
#include <cstring>
#include <algorithm>

namespace ast {

std::string FormatHex(const uint8_t* buffer, size_t length, size_t maxBytes) {
    if (!buffer || length == 0) return std::string();

    size_t count = (length < maxBytes) ? length : maxBytes;
    std::string result;
    result.reserve(count * 3 + 4);

    for (size_t i = 0; i < count; ++i) {
        uint8_t hi = (buffer[i] >> 4) & 0x0F;
        uint8_t lo = buffer[i] & 0x0F;

        result.push_back((hi < 10) ? static_cast<char>('0' + hi) : static_cast<char>('A' + (hi - 10)));
        result.push_back((lo < 10) ? static_cast<char>('0' + lo) : static_cast<char>('A' + (lo - 10)));
        result.push_back(' ');
    }

    if (count < length) {
        result.append("...");
    } else if (!result.empty() && result.back() == ' ') {
        result.pop_back();
    }

    return result;
}

std::string FormatAscii(const uint8_t* buffer, size_t length) {
    if (!buffer || length == 0) return std::string();

    std::string result;
    result.reserve(length);

    for (size_t i = 0; i < length; ++i) {
        uint8_t c = buffer[i];
        if (c >= 32 && c <= 126) {
            result.push_back(static_cast<char>(c));
        } else {
            result.push_back('.');
        }
    }
    return result;
}

bool ParseIPv4(const std::string& ipStr, uint8_t outAddr[4]) {
    if (ipStr.empty()) return false;

    int dotCount = 0;
    for (size_t i = 0; i < ipStr.size(); ++i) {
        char ch = ipStr[i];
        if (ch == '.') {
            dotCount++;
        } else if (ch < '0' || ch > '9') {
            return false;
        }
    }
    if (dotCount != 3) return false;

    uint32_t currentOctet = 0;
    bool hasDigit = false;
    int octetIndex = 0;

    for (size_t i = 0; i < ipStr.size(); ++i) {
        char ch = ipStr[i];
        if (ch == '.') {
            if (!hasDigit || currentOctet > 255) return false;
            outAddr[octetIndex++] = static_cast<uint8_t>(currentOctet);
            currentOctet = 0;
            hasDigit = false;
        } else {
            currentOctet = currentOctet * 10 + static_cast<uint32_t>(ch - '0');
            if (currentOctet > 255) return false;
            hasDigit = true;
        }
    }

    if (!hasDigit || currentOctet > 255 || octetIndex != 3) return false;
    outAddr[octetIndex] = static_cast<uint8_t>(currentOctet);
    return true;
}

std::string FormatIPv4(const uint8_t addr[4]) {
    char buf[20];
    std::sprintf(buf, "%u.%u.%u.%u", addr[0], addr[1], addr[2], addr[3]);
    return std::string(buf);
}

void TransformConfig(uint8_t* buffer, size_t length) {
    if (!buffer || length == 0) return;

    static const uint8_t KEY[16] = {
        'S','Y','S','_','C','O','N','F','_','K','E','Y','_','1','2','8'
    };

    for (size_t i = 0; i < length; ++i) {
        uint8_t mask = 0xFF ^ KEY[i % 16];
        buffer[i] = buffer[i] ^ mask;
    }
}

uint8_t SmallestFreeId(const std::vector<uint8_t>& used, uint8_t minId, uint8_t maxId) {
    for (uint32_t id = minId; id <= maxId; ++id) {
        bool found = false;
        for (size_t i = 0; i < used.size(); ++i) {
            if (used[i] == static_cast<uint8_t>(id)) {
                found = true;
                break;
            }
        }
        if (!found) {
            return static_cast<uint8_t>(id);
        }
    }
    return 0; // Exhausted
}

} // namespace ast
