#pragma once
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

namespace ast {

// Formats buffer to uppercase hex string (e.g. "3D 00 09 A8 ...")
std::string FormatHex(const uint8_t* buffer, size_t length, size_t maxBytes = 48);

// Formats buffer to ASCII string, replacing non-printable chars with '.'
std::string FormatAscii(const uint8_t* buffer, size_t length);

// Strict IPv4 string parser ("192.168.1.10" -> 4 bytes)
// Returns false on invalid format, out-of-range octets, or empty tokens
bool ParseIPv4(const std::string& ipStr, uint8_t outAddr[4]);

// Formats 4-byte IPv4 address into "A.B.C.D"
std::string FormatIPv4(const uint8_t addr[4]);

// Symmetric XOR transformation for config buffers (MainInfo.bin)
void TransformConfig(uint8_t* buffer, size_t length);

// Allocate smallest unused ID in range [minId, maxId] (md §3.6)
// Returns 0 if all IDs in range are exhausted
uint8_t SmallestFreeId(const std::vector<uint8_t>& used, uint8_t minId = 1, uint8_t maxId = 255);

} // namespace ast
