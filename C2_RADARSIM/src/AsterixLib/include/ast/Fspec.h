#pragma once
#include <cstdint>
#include <vector>
#include "ast/ByteIO.h"

namespace ast {

// FSPEC Octet masks
const uint8_t FRN_1  = 0x80;
const uint8_t FRN_2  = 0x40;
const uint8_t FRN_3  = 0x20;
const uint8_t FRN_4  = 0x10;
const uint8_t FRN_5  = 0x08;
const uint8_t FRN_6  = 0x04;
const uint8_t FRN_7  = 0x02;
const uint8_t FX     = 0x01; // Field Extension bit

// Octet 2 masks (FRN 8..14)
const uint8_t FRN_8  = 0x80;
const uint8_t FRN_9  = 0x40;
const uint8_t FRN_10 = 0x20;
const uint8_t FRN_11 = 0x10;
const uint8_t FRN_12 = 0x08;
const uint8_t FRN_13 = 0x04;
const uint8_t FRN_14 = 0x02;

// Octet 3 masks (FRN 15..21)
const uint8_t FRN_15 = 0x80;
const uint8_t FRN_16 = 0x40;
const uint8_t FRN_17 = 0x20;
const uint8_t FRN_18 = 0x10;
const uint8_t FRN_19 = 0x08;
const uint8_t FRN_20 = 0x04;
const uint8_t FRN_21 = 0x02;

// Octet 4 masks (FRN 22..28)
const uint8_t FRN_22 = 0x80;
const uint8_t FRN_23 = 0x40;
const uint8_t FRN_24 = 0x20;
const uint8_t FRN_25 = 0x10;
const uint8_t FRN_26 = 0x08;
const uint8_t FRN_27 = 0x04;
const uint8_t FRN_28 = 0x02;

class FspecBuilder {
public:
    FspecBuilder();
    void SetFrn(int frn);
    bool Encode(ByteWriter& writer) const;
    const std::vector<uint8_t>& GetOctets() const { return m_octets; }

private:
    std::vector<uint8_t> m_octets;
};

class FspecReader {
public:
    FspecReader();
    bool Decode(ByteReader& reader, size_t maxOctets = 4);
    bool HasFrn(int frn) const;
    size_t OctetsCount() const { return m_octets.size(); }
    const std::vector<uint8_t>& GetOctets() const { return m_octets; }

private:
    std::vector<uint8_t> m_octets;
};

} // namespace ast
