#include "ast/Cat063.h"
#include "ast/ByteIO.h"
#include "ast/Fspec.h"
#include "ast/Time128.h"
#include <cstdio>

namespace ast {

size_t Encode063Status(uint8_t sac, uint8_t sic, uint8_t sid, uint32_t time128, bool nogo, bool ovl, uint8_t* outBuf, size_t capacity) {
    if (!outBuf || capacity < 12) return 0;

    ByteWriter writer(outBuf, capacity);
    if (!writer.WriteU8(CAT_063)) return 0;

    size_t lenOffset = writer.Offset();
    if (!writer.WriteU16BE(0)) return 0;

    // FSPEC: FRN 1, 2, 3, 4, 6
    FspecBuilder fspec;
    fspec.SetFrn(1);
    fspec.SetFrn(2);
    fspec.SetFrn(3);
    fspec.SetFrn(4);
    fspec.SetFrn(6);
    if (!fspec.Encode(writer)) return 0;

    // FRN 1: Type (0x01)
    if (!writer.WriteU8(MSG_CAT063_STATUS)) return 0;

    // FRN 2: SAC, SIC
    if (!writer.WriteU8(sac)) return 0;
    if (!writer.WriteU8(sic)) return 0;

    // FRN 3: SID
    if (!writer.WriteU8(sid)) return 0;

    // FRN 4: Time of Day (3 bytes)
    if (!writer.WriteU24BE(time128 & 0x00FFFFFF)) return 0;

    // FRN 6: SDPS Status (NOGO bit 8, OVL bit 5)
    uint8_t statusByte = 0;
    if (nogo) statusByte |= 0x80;
    if (ovl)  statusByte |= 0x10;
    if (!writer.WriteU8(statusByte)) return 0;

    if (writer.HasOverflow()) return 0;

    uint16_t totalLen = static_cast<uint16_t>(writer.Offset());
    writer.SetU16BE(lenOffset, totalLen);
    return totalLen;
}

DecodeStatus Decode063(const uint8_t* inBuf, size_t length, Msg063Status& outMsg) {
    if (!inBuf || length < 3) return DS_TOO_SHORT;

    ByteReader reader(inBuf, length);
    uint8_t cat = 0;
    if (!reader.ReadU8(cat) || cat != CAT_063) return DS_BAD_CAT;

    uint16_t blockLen = 0;
    if (!reader.ReadU16BE(blockLen)) return DS_TOO_SHORT;
    if (blockLen > length) return DS_BAD_LEN;

    ByteReader blockReader(inBuf + 3, blockLen - 3);

    FspecReader fspec;
    if (!fspec.Decode(blockReader, 2)) return DS_BAD_FSPEC;

    if (!fspec.HasFrn(1)) return DS_BAD_FSPEC;
    if (!blockReader.ReadU8(outMsg.type)) return DS_TRUNCATED;

    if (fspec.HasFrn(2)) {
        if (!blockReader.ReadU8(outMsg.sac) || !blockReader.ReadU8(outMsg.sic)) return DS_TRUNCATED;
    }

    if (fspec.HasFrn(3)) {
        if (!blockReader.ReadU8(outMsg.sid)) return DS_TRUNCATED;
    }

    if (fspec.HasFrn(4)) {
        if (!blockReader.ReadU24BE(outMsg.time128)) return DS_TRUNCATED;
    }

    if (fspec.HasFrn(6)) {
        uint8_t statusByte = 0;
        if (!blockReader.ReadU8(statusByte)) return DS_TRUNCATED;
        outMsg.nogo = (statusByte & 0x80) != 0;
        outMsg.ovl  = (statusByte & 0x10) != 0;
    }

    return DS_OK;
}

std::string Summarize063(const Msg063Status& msg) {
    char buf[128];
    std::string timeStr = FormatTime128(msg.time128);
    std::sprintf(buf, "CAT063 SDPS_STATUS sac=%02X sic=%u sid=%u nogo=%d ovl=%d t=%s",
                 msg.sac, msg.sic, msg.sid, msg.nogo ? 1 : 0, msg.ovl ? 1 : 0, timeStr.c_str());
    return std::string(buf);
}

} // namespace ast
