#include "ast/Cat061.h"
#include "ast/ByteIO.h"
#include "ast/Fspec.h"
#include "ast/Time128.h"
#include <cstdio>

namespace ast {

const char* GetMsg061Name(uint8_t type) {
    switch (type) {
    case MSG_REQ_CONNECT: return "REQ_CONNECT";
    case MSG_REQ_DISCONN: return "REQ_DISCONN";
    case MSG_ACK_CONNECT: return "ACK_CONNECT";
    case MSG_REJ_CONNECT: return "REJ_CONNECT";
    case MSG_ACK_DISCONN: return "ACK_DISCONN";
    case MSG_DEF_SERVICE: return "DEF_SERVICE";
    case MSG_TER_SERVICE: return "TER_SERVICE";
    case MSG_ACK_SERVICE: return "ACK_SERVICE";
    case MSG_REJ_SERVICE: return "REJ_SERVICE";
    case MSG_ACK_TERSERV: return "ACK_TERSERV";
    case MSG_REJ_TERSERV: return "REJ_TERSERV";
    default: return "UNKNOWN_061";
    }
}

size_t Encode061(const Msg061& msg, uint8_t* outBuf, size_t capacity) {
    if (!outBuf || capacity < 9) return 0;

    ByteWriter writer(outBuf, capacity);
    // CAT 61
    if (!writer.WriteU8(CAT_061)) return 0;
    // Placeholder for Length (2 bytes)
    size_t lenOffset = writer.Offset();
    if (!writer.WriteU16BE(0)) return 0;

    // Build FSPEC
    FspecBuilder fspec;
    fspec.SetFrn(1); // I061/000 Message Type

    bool isClientReq = (msg.type == MSG_REQ_CONNECT || msg.type == MSG_REQ_DISCONN ||
                        msg.type == MSG_DEF_SERVICE || msg.type == MSG_TER_SERVICE);

    if (isClientReq) {
        fspec.SetFrn(3); // UID
    } else {
        fspec.SetFrn(2); // SPDS (SAC + SIC)
    }

    fspec.SetFrn(5); // Time of Day

    if (msg.type == MSG_DEF_SERVICE || msg.type == MSG_TER_SERVICE ||
        msg.type == MSG_ACK_SERVICE || msg.type == MSG_ACK_TERSERV ||
        msg.type == MSG_REJ_SERVICE) {
        fspec.SetFrn(6); // SID
    }

    if (msg.type == MSG_ACK_CONNECT) {
        fspec.SetFrn(7); // AVN
    }

    if (msg.type == MSG_REJ_CONNECT) {
        fspec.SetFrn(13); // Connection report
    }

    if (msg.type == MSG_REJ_SERVICE) {
        fspec.SetFrn(14); // Service report
    }

    if (!fspec.Encode(writer)) return 0;

    // Field Data according to FRN order:
    // FRN 1: Message Type
    if (!writer.WriteU8(msg.type)) return 0;

    // FRN 2: SPDS Identifier (SAC + SIC, 2 bytes)
    if (!isClientReq) {
        if (!writer.WriteU8(msg.sac)) return 0;
        if (!writer.WriteU8(msg.sic)) return 0;
    }

    // FRN 3: User Identification (UID, 1 byte)
    if (isClientReq) {
        if (!writer.WriteU8(msg.uid)) return 0;
    }

    // FRN 5: Time of Day (3 bytes)
    if (!writer.WriteU24BE(msg.time128 & 0x00FFFFFF)) return 0;

    // FRN 6: Service Identification (SID, 1 byte)
    if (msg.type == MSG_DEF_SERVICE || msg.type == MSG_TER_SERVICE ||
        msg.type == MSG_ACK_SERVICE || msg.type == MSG_ACK_TERSERV ||
        msg.type == MSG_REJ_SERVICE) {
        if (!writer.WriteU8(msg.sid)) return 0;
    }

    // FRN 7: Application Version Number (1 byte)
    if (msg.type == MSG_ACK_CONNECT) {
        if (!writer.WriteU8(msg.avn)) return 0;
    }

    // FRN 13: Connection Report (2 bytes)
    if (msg.type == MSG_REJ_CONNECT) {
        uint8_t rep = 1;
        uint8_t byte1 = static_cast<uint8_t>((msg.connNature << 5) | (msg.connCode & 0x1F));
        if (!writer.WriteU8(rep)) return 0;
        if (!writer.WriteU8(byte1)) return 0;
    }

    // FRN 14: Service Report (3 bytes)
    if (msg.type == MSG_REJ_SERVICE) {
        uint8_t rep = 1;
        uint8_t nature = msg.svcNature;
        uint8_t code = msg.svcCode;
        if (!writer.WriteU8(rep)) return 0;
        if (!writer.WriteU8(nature)) return 0;
        if (!writer.WriteU8(code)) return 0;
    }

    if (writer.HasOverflow()) return 0;

    // Update total length in header
    uint16_t totalLen = static_cast<uint16_t>(writer.Offset());
    writer.SetU16BE(lenOffset, totalLen);

    return totalLen;
}

size_t Encode061ByIndex(int idMsg, uint8_t code, uint8_t locUid, uint32_t time128, uint8_t* outBuf, size_t capacity, uint8_t sac) {
    static const uint8_t MSG_TABLE[10] = {
        MSG_REQ_CONNECT, MSG_REQ_DISCONN, MSG_ACK_CONNECT, MSG_REJ_CONNECT, MSG_ACK_DISCONN,
        MSG_DEF_SERVICE, MSG_TER_SERVICE, MSG_ACK_SERVICE, MSG_REJ_SERVICE, MSG_ACK_TERSERV
    };
    if (idMsg < 0 || idMsg >= 10) return 0;

    Msg061 msg;
    msg.type = MSG_TABLE[idMsg];
    msg.time128 = time128;

    if (msg.type == MSG_REQ_CONNECT || msg.type == MSG_REQ_DISCONN) {
        msg.uid = locUid;
    } else if (msg.type == MSG_DEF_SERVICE || msg.type == MSG_TER_SERVICE) {
        msg.uid = locUid;
        msg.sid = code; // In request, code represents SID
    } else if (msg.type == MSG_ACK_CONNECT) {
        msg.sac = sac;
        msg.sic = locUid;
        msg.avn = 1;
    } else if (msg.type == MSG_REJ_CONNECT) {
        msg.sac = sac;
        msg.sic = locUid;
        msg.connNature = 2;
        msg.connCode = code;
    } else if (msg.type == MSG_ACK_DISCONN) {
        msg.sac = sac;
        msg.sic = locUid;
    } else if (msg.type == MSG_ACK_SERVICE || msg.type == MSG_ACK_TERSERV) {
        msg.sac = sac;
        msg.sic = locUid;
        msg.sid = code;
    } else if (msg.type == MSG_REJ_SERVICE) {
        msg.sac = sac;
        msg.sic = locUid;
        msg.sid = SID_TRACK; // default track service rejected
        msg.svcNature = 0;
        msg.svcCode = code;
    }

    return Encode061(msg, outBuf, capacity);
}

DecodeStatus Decode061(const uint8_t* inBuf, size_t length, Msg061& outMsg) {
    if (!inBuf || length < 3) return DS_TOO_SHORT;

    ByteReader reader(inBuf, length);
    uint8_t cat = 0;
    if (!reader.ReadU8(cat) || cat != CAT_061) return DS_BAD_CAT;

    uint16_t blockLen = 0;
    if (!reader.ReadU16BE(blockLen)) return DS_TOO_SHORT;
    if (blockLen > length) return DS_BAD_LEN;

    // Restrict reader to blockLen
    ByteReader blockReader(inBuf + 3, blockLen - 3);

    FspecReader fspec;
    if (!fspec.Decode(blockReader, 4)) return DS_BAD_FSPEC;

    if (!fspec.HasFrn(1)) return DS_BAD_FSPEC; // FRN 1 is mandatory
    if (!blockReader.ReadU8(outMsg.type)) return DS_TRUNCATED;

    if (fspec.HasFrn(2)) {
        if (!blockReader.ReadU8(outMsg.sac) || !blockReader.ReadU8(outMsg.sic)) return DS_TRUNCATED;
    }

    if (fspec.HasFrn(3)) {
        if (!blockReader.ReadU8(outMsg.uid)) return DS_TRUNCATED;
    }

    if (fspec.HasFrn(4)) {
        // FRN 4 not used in CAT 061, skip 1 byte if present
        if (!blockReader.Skip(1)) return DS_TRUNCATED;
    }

    if (fspec.HasFrn(5)) {
        if (!blockReader.ReadU24BE(outMsg.time128)) return DS_TRUNCATED;
    }

    if (fspec.HasFrn(6)) {
        if (!blockReader.ReadU8(outMsg.sid)) return DS_TRUNCATED;
    }

    if (fspec.HasFrn(7)) {
        if (!blockReader.ReadU8(outMsg.avn)) return DS_TRUNCATED;
    }

    if (fspec.HasFrn(13)) {
        uint8_t rep = 0;
        uint8_t val = 0;
        if (!blockReader.ReadU8(rep) || !blockReader.ReadU8(val)) return DS_TRUNCATED;
        outMsg.connNature = (val >> 5) & 0x07;
        outMsg.connCode   = val & 0x1F;
    }

    if (fspec.HasFrn(14)) {
        uint8_t rep = 0;
        if (!blockReader.ReadU8(rep) || !blockReader.ReadU8(outMsg.svcNature) || !blockReader.ReadU8(outMsg.svcCode)) {
            return DS_TRUNCATED;
        }
    }

    return DS_OK;
}

std::string Summarize061(const Msg061& msg) {
    char buf[128];
    std::string timeStr = FormatTime128(msg.time128);

    switch (msg.type) {
    case MSG_REQ_CONNECT:
        std::sprintf(buf, "CAT061 REQ_CONNECT uid=%u t=%s", msg.uid, timeStr.c_str());
        break;
    case MSG_REQ_DISCONN:
        std::sprintf(buf, "CAT061 REQ_DISCONN uid=%u t=%s", msg.uid, timeStr.c_str());
        break;
    case MSG_ACK_CONNECT:
        std::sprintf(buf, "CAT061 ACK_CONNECT sac=%02X sic=%u avn=%u t=%s", msg.sac, msg.sic, msg.avn, timeStr.c_str());
        break;
    case MSG_REJ_CONNECT:
        std::sprintf(buf, "CAT061 REJ_CONNECT sac=%02X sic=%u code=%u t=%s", msg.sac, msg.sic, msg.connCode, timeStr.c_str());
        break;
    case MSG_ACK_DISCONN:
        std::sprintf(buf, "CAT061 ACK_DISCONN sac=%02X sic=%u t=%s", msg.sac, msg.sic, timeStr.c_str());
        break;
    case MSG_DEF_SERVICE:
        std::sprintf(buf, "CAT061 DEF_SERVICE uid=%u sid=%u t=%s", msg.uid, msg.sid, timeStr.c_str());
        break;
    case MSG_TER_SERVICE:
        std::sprintf(buf, "CAT061 TER_SERVICE uid=%u sid=%u t=%s", msg.uid, msg.sid, timeStr.c_str());
        break;
    case MSG_ACK_SERVICE:
        std::sprintf(buf, "CAT061 ACK_SERVICE sac=%02X sic=%u sid=%u t=%s", msg.sac, msg.sic, msg.sid, timeStr.c_str());
        break;
    case MSG_REJ_SERVICE:
        std::sprintf(buf, "CAT061 REJ_SERVICE sac=%02X sic=%u sid=%u code=%u t=%s", msg.sac, msg.sic, msg.sid, msg.svcCode, timeStr.c_str());
        break;
    case MSG_ACK_TERSERV:
        std::sprintf(buf, "CAT061 ACK_TERSERV sac=%02X sic=%u sid=%u t=%s", msg.sac, msg.sic, msg.sid, timeStr.c_str());
        break;
    default:
        std::sprintf(buf, "CAT061 UNKNOWN(0x%02X) t=%s", msg.type, timeStr.c_str());
        break;
    }
    return std::string(buf);
}

} // namespace ast
