#include "ast/Fspec.h"

namespace ast {

FspecBuilder::FspecBuilder() {
}

void FspecBuilder::SetFrn(int frn) {
    if (frn < 1 || frn > 28) return;

    size_t octetIdx = static_cast<size_t>((frn - 1) / 7);
    int bitPos = 7 - ((frn - 1) % 7); // 7..1
    uint8_t mask = static_cast<uint8_t>(1 << bitPos);

    if (m_octets.size() <= octetIdx) {
        m_octets.resize(octetIdx + 1, 0);
    }
    m_octets[octetIdx] |= mask;
}

bool FspecBuilder::Encode(ByteWriter& writer) const {
    if (m_octets.empty()) return true;

    for (size_t i = 0; i < m_octets.size(); ++i) {
        uint8_t b = m_octets[i];
        if (i + 1 < m_octets.size()) {
            b |= FX; // Set FX bit if there are more octets
        }
        if (!writer.WriteU8(b)) return false;
    }
    return true;
}

FspecReader::FspecReader() {
}

bool FspecReader::Decode(ByteReader& reader, size_t maxOctets) {
    m_octets.clear();
    while (reader.Remaining() > 0) {
        uint8_t b = 0;
        if (!reader.ReadU8(b)) return false;
        m_octets.push_back(b & 0xFE); // Clear FX bit in storage

        if ((b & FX) == 0) {
            // End of FSPEC
            return true;
        }

        if (m_octets.size() >= maxOctets) {
            // Exceeded max allowed octets
            return false;
        }
    }
    // Truncated FSPEC
    return false;
}

bool FspecReader::HasFrn(int frn) const {
    if (frn < 1 || frn > 28) return false;
    size_t octetIdx = static_cast<size_t>((frn - 1) / 7);
    if (octetIdx >= m_octets.size()) return false;

    int bitPos = 7 - ((frn - 1) % 7);
    uint8_t mask = static_cast<uint8_t>(1 << bitPos);
    return (m_octets[octetIdx] & mask) != 0;
}

} // namespace ast
