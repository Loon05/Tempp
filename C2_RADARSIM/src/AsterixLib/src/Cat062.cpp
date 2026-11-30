#include "ast/Cat062.h"
#include "ast/ByteIO.h"
#include "ast/Fspec.h"
#include "ast/Geo.h"
#include "ast/Time128.h"
#include <cstdio>
#include <cmath>

namespace ast {

static bool EncodeSingleTrack(const TrackRec& rec, ByteWriter& writer, bool isTermination) {
    FspecBuilder fspec;
    fspec.SetFrn(1); // Data Source Identifier
    fspec.SetFrn(3); // Time of Track
    fspec.SetFrn(4); // Track Number

    if (isTermination) {
        fspec.SetFrn(16); // Track Status (Termination)
    } else {
        fspec.SetFrn(5); // Position WGS-84
        if (rec.hasAlt)    fspec.SetFrn(8);
        if (rec.hasVel)    fspec.SetFrn(11);
        if (rec.hasStatus) fspec.SetFrn(16);
        if (rec.hasAge)    fspec.SetFrn(17);
        if (rec.hasTq)     fspec.SetFrn(26);
    }

    if (!fspec.Encode(writer)) return false;

    // FRN 1: Data Source (SAC, SIC)
    if (!writer.WriteU8(rec.sac)) return false;
    if (!writer.WriteU8(rec.sic)) return false;

    // FRN 3: Time of Track (3 bytes)
    if (!writer.WriteU24BE(rec.time128 & 0x00FFFFFF)) return false;

    // FRN 4: Track Number (16 bits)
    if (!writer.WriteU16BE(rec.trackNo & 0x0FFF)) return false;

    if (isTermination) {
        // FRN 16: Track Status for Termination (3 octets)
        // Octet 1: MRH=1, FX=1 -> 0xA1
        uint8_t octet1 = (1 << 7) | (1 << 5) | FX; // MON=1, MRH=1, FX=1 -> 0xA1
        // Octet 2: SIM=1, TSE=1, FX=1 -> 0xC1
        uint8_t octet2 = (1 << 7) | (1 << 6) | FX; // 0xC1
        // Octet 3: FRI/FOE=3, FX=0 -> 0x60
        uint8_t octet3 = (3 << 5); // 0x60
        if (!writer.WriteU8(octet1)) return false;
        if (!writer.WriteU8(octet2)) return false;
        if (!writer.WriteU8(octet3)) return false;
        return true;
    }

    // FRN 5: Position WGS-84 (6 bytes)
    int32_t latCode = EncodeLat(rec.latDeg);
    int32_t lonCode = EncodeLon(rec.lonDeg);
    if (!writer.WriteI24BE(latCode)) return false;
    if (!writer.WriteI24BE(lonCode)) return false;

    // FRN 8: Altitude (2 bytes)
    if (rec.hasAlt) {
        int16_t altCode = EncodeAltitude(rec.altM);
        if (!writer.WriteI16BE(altCode)) return false;
    }

    // FRN 11: Velocity Polar (4 bytes: speed 2B, heading 2B)
    if (rec.hasVel) {
        uint16_t spdCode = EncodeSpeed(rec.speedMs);
        uint16_t hdgCode = EncodeHeading(rec.headingDeg);
        if (!writer.WriteU16BE(spdCode)) return false;
        if (!writer.WriteU16BE(hdgCode)) return false;
    }

    // FRN 16: Track Status (4 octets)
    if (rec.hasStatus) {
        // Octet 1: MON(8) SPI(7) MRH(6) SRC(5..3) CNF(2) FX(1)
        uint8_t octet1 = 0;
        if (rec.mon) octet1 |= 0x80;
        if (rec.spi) octet1 |= 0x40;
        if (rec.mrh) octet1 |= 0x20;
        octet1 |= (static_cast<uint8_t>(rec.src & 0x07) << 2);
        if (rec.cnf) octet1 |= 0x02;
        octet1 |= FX;

        // Octet 2: SIM(8) TSE(7) TSB(6) FPC(5) JAM(4) NTG(3..2) FX(1)
        uint8_t octet2 = 0;
        if (rec.sim) octet2 |= 0x80;
        if (rec.tse) octet2 |= 0x40;
        if (rec.tsb) octet2 |= 0x20;
        if (rec.fpc) octet2 |= 0x10;
        if (rec.jam) octet2 |= 0x08;
        octet2 |= (static_cast<uint8_t>(rec.ntg & 0x03) << 1);
        octet2 |= FX;

        // Octet 3: AMA(8) FRI/FOE(7..6) ME(5) MI(4) spare(3..2) FX(1)
        uint8_t octet3 = 0;
        if (rec.ama) octet3 |= 0x80;
        octet3 |= (static_cast<uint8_t>(rec.friFoe & 0x03) << 5);
        if (rec.me) octet3 |= 0x10;
        if (rec.mi) octet3 |= 0x08;
        octet3 |= FX;

        // Octet 4: Target group(8..6) Target type(5..2) FX(1)=0
        uint8_t octet4 = 0;
        octet4 |= (static_cast<uint8_t>(rec.tgtGroup & 0x07) << 5);
        octet4 |= (static_cast<uint8_t>(rec.tgtType & 0x0F) << 1);

        if (!writer.WriteU8(octet1)) return false;
        if (!writer.WriteU8(octet2)) return false;
        if (!writer.WriteU8(octet3)) return false;
        if (!writer.WriteU8(octet4)) return false;
    }

    // FRN 17: Update Ages (3 bytes: primary 2 octets 80 00 + PSR age 1 octet)
    if (rec.hasAge) {
        if (!writer.WriteU8(0x80)) return false;
        if (!writer.WriteU8(0x00)) return false;
        double ageScaled = std::round(rec.psrAgeS / PSR_AGE_LSB_S);
        if (ageScaled > 255.0) ageScaled = 255.0;
        if (ageScaled < 0.0) ageScaled = 0.0;
        if (!writer.WriteU8(static_cast<uint8_t>(ageScaled))) return false;
    }

    // FRN 26: Track Quality (1 byte)
    if (rec.hasTq) {
        if (!writer.WriteU8(rec.tq)) return false;
    }

    return true;
}

size_t Encode062(const TrackRec* recs, size_t count, uint8_t* outBuf, size_t capacity) {
    if (!recs || count == 0 || !outBuf || capacity < 17) return 0;
    if (count > MAX_RECORDS_PER_062_BLOCK) count = MAX_RECORDS_PER_062_BLOCK;

    ByteWriter writer(outBuf, capacity);
    if (!writer.WriteU8(CAT_062)) return 0;

    size_t lenOffset = writer.Offset();
    if (!writer.WriteU16BE(0)) return 0;

    for (size_t i = 0; i < count; ++i) {
        if (!EncodeSingleTrack(recs[i], writer, false)) return 0;
    }

    if (writer.HasOverflow()) return 0;

    uint16_t totalLen = static_cast<uint16_t>(writer.Offset());
    writer.SetU16BE(lenOffset, totalLen);
    return totalLen;
}

size_t Encode062Termination(const TrackRec& rec, uint8_t* outBuf, size_t capacity) {
    if (!outBuf || capacity < 16) return 0;

    ByteWriter writer(outBuf, capacity);
    if (!writer.WriteU8(CAT_062)) return 0;

    size_t lenOffset = writer.Offset();
    if (!writer.WriteU16BE(0)) return 0;

    if (!EncodeSingleTrack(rec, writer, true)) return 0;
    if (writer.HasOverflow()) return 0;

    uint16_t totalLen = static_cast<uint16_t>(writer.Offset());
    writer.SetU16BE(lenOffset, totalLen);
    return totalLen;
}

DecodeStatus Decode062(const uint8_t* inBuf, size_t length, std::vector<TrackRec>& outRecs) {
    if (!inBuf || length < 3) return DS_TOO_SHORT;

    ByteReader reader(inBuf, length);
    uint8_t cat = 0;
    if (!reader.ReadU8(cat) || cat != CAT_062) return DS_BAD_CAT;

    uint16_t blockLen = 0;
    if (!reader.ReadU16BE(blockLen)) return DS_TOO_SHORT;
    if (blockLen > length) return DS_BAD_LEN;

    ByteReader blockReader(inBuf + 3, blockLen - 3);
    outRecs.clear();

    while (blockReader.Remaining() > 0) {
        FspecReader fspec;
        if (!fspec.Decode(blockReader, 4)) return DS_BAD_FSPEC;

        TrackRec rec;
        // FRN 1: Data Source Identifier (2 bytes)
        if (fspec.HasFrn(1)) {
            if (!blockReader.ReadU8(rec.sac) || !blockReader.ReadU8(rec.sic)) return DS_TRUNCATED;
        }

        // FRN 2: Service Identification (1 byte, if present)
        if (fspec.HasFrn(2)) {
            uint8_t dummySid = 0;
            if (!blockReader.ReadU8(dummySid)) return DS_TRUNCATED;
        }

        // FRN 3: Time of Track (3 bytes)
        if (fspec.HasFrn(3)) {
            if (!blockReader.ReadU24BE(rec.time128)) return DS_TRUNCATED;
        }

        // FRN 4: Track Number (2 bytes)
        if (fspec.HasFrn(4)) {
            if (!blockReader.ReadU16BE(rec.trackNo)) return DS_TRUNCATED;
            rec.trackNo &= 0x0FFF;
        }

        // FRN 5: Position WGS-84 (6 bytes)
        if (fspec.HasFrn(5)) {
            int32_t latCode = 0, lonCode = 0;
            if (!blockReader.ReadI24BE(latCode) || !blockReader.ReadI24BE(lonCode)) return DS_TRUNCATED;
            rec.latDeg = DecodeLat(latCode);
            rec.lonDeg = DecodeLon(lonCode);
        }

        // FRN 6: Position Cartesian (skip 4 or 6 bytes if present)
        if (fspec.HasFrn(6)) {
            if (!blockReader.Skip(4)) return DS_TRUNCATED;
        }

        // FRN 7: Mode 3/A code (skip 2 bytes)
        if (fspec.HasFrn(7)) {
            if (!blockReader.Skip(2)) return DS_TRUNCATED;
        }

        // FRN 8: Altitude (2 bytes)
        if (fspec.HasFrn(8)) {
            int16_t altCode = 0;
            if (!blockReader.ReadI16BE(altCode)) return DS_TRUNCATED;
            rec.hasAlt = true;
            rec.altM = DecodeAltitude(altCode);
        }

        // FRN 9: Geometric Altitude (skip 2 bytes)
        if (fspec.HasFrn(9)) {
            if (!blockReader.Skip(2)) return DS_TRUNCATED;
        }

        // FRN 10: Barometric Altitude (skip 2 bytes)
        if (fspec.HasFrn(10)) {
            if (!blockReader.Skip(2)) return DS_TRUNCATED;
        }

        // FRN 11: Velocity Polar (4 bytes: speed 2B, heading 2B)
        if (fspec.HasFrn(11)) {
            uint16_t spdCode = 0, hdgCode = 0;
            if (!blockReader.ReadU16BE(spdCode) || !blockReader.ReadU16BE(hdgCode)) return DS_TRUNCATED;
            rec.hasVel = true;
            rec.speedMs = DecodeSpeed(spdCode);
            rec.headingDeg = DecodeHeading(hdgCode);
        }

        // FRN 12: Velocity Cartesian (skip 4 bytes)
        if (fspec.HasFrn(12)) {
            if (!blockReader.Skip(4)) return DS_TRUNCATED;
        }

        // FRN 13..15: skip if present
        if (fspec.HasFrn(13)) if (!blockReader.Skip(2)) return DS_TRUNCATED;
        if (fspec.HasFrn(14)) if (!blockReader.Skip(2)) return DS_TRUNCATED;
        if (fspec.HasFrn(15)) if (!blockReader.Skip(1)) return DS_TRUNCATED;

        // FRN 16: Track Status (variable length with FX)
        if (fspec.HasFrn(16)) {
            rec.hasStatus = true;
            uint8_t o1 = 0;
            if (!blockReader.ReadU8(o1)) return DS_TRUNCATED;
            rec.mon = (o1 & 0x80) != 0;
            rec.spi = (o1 & 0x40) != 0;
            rec.mrh = (o1 & 0x20) != 0 ? 1 : 0;
            rec.src = (o1 >> 2) & 0x07;
            rec.cnf = (o1 & 0x02) != 0;

            if (o1 & FX) {
                uint8_t o2 = 0;
                if (!blockReader.ReadU8(o2)) return DS_TRUNCATED;
                rec.sim = (o2 & 0x80) != 0;
                rec.tse = (o2 & 0x40) != 0;
                rec.tsb = (o2 & 0x20) != 0;
                rec.fpc = (o2 & 0x10) != 0;
                rec.jam = (o2 & 0x08) != 0;
                rec.ntg = (o2 >> 1) & 0x03;

                if (o2 & FX) {
                    uint8_t o3 = 0;
                    if (!blockReader.ReadU8(o3)) return DS_TRUNCATED;
                    rec.ama = (o3 & 0x80) != 0;
                    rec.friFoe = (o3 >> 5) & 0x03;
                    rec.me = (o3 & 0x10) != 0;
                    rec.mi = (o3 & 0x08) != 0;

                    if (o3 & FX) {
                        uint8_t o4 = 0;
                        if (!blockReader.ReadU8(o4)) return DS_TRUNCATED;
                        rec.tgtGroup = (o4 >> 5) & 0x07;
                        rec.tgtType  = (o4 >> 1) & 0x0F;
                    }
                }
            }
        }

        // FRN 17: Update Ages (3 bytes in our spec: 2B primary + 1B PSR age)
        if (fspec.HasFrn(17)) {
            uint8_t p1 = 0, p2 = 0, age = 0;
            if (!blockReader.ReadU8(p1) || !blockReader.ReadU8(p2) || !blockReader.ReadU8(age)) {
                return DS_TRUNCATED;
            }
            rec.hasAge = true;
            rec.psrAgeS = static_cast<double>(age) * PSR_AGE_LSB_S;
        }

        // Skip other optional FRNs if present up to FRN 25
        for (int frn = 18; frn <= 25; ++frn) {
            if (fspec.HasFrn(frn)) {
                // Unknown field length, return error safely
                return DS_BAD_FSPEC;
            }
        }

        // FRN 26: Track Quality (1 byte)
        if (fspec.HasFrn(26)) {
            if (!blockReader.ReadU8(rec.tq)) return DS_TRUNCATED;
            rec.hasTq = true;
        }

        outRecs.push_back(rec);
    }

    return DS_OK;
}

std::string Summarize062(const TrackRec& rec) {
    char buf[256];
    std::string timeStr = FormatTime128(rec.time128);

    if (rec.tse) {
        std::sprintf(buf, "CAT062 TRK#%u TERMINATED t=%s", rec.trackNo, timeStr.c_str());
    } else {
        std::sprintf(buf, "CAT062 TRK#%u lat=%.4f lon=%.4f alt=%.0fm spd=%.1fm/s hdg=%.1f deg %s t=%s",
                     rec.trackNo, rec.latDeg, rec.lonDeg,
                     rec.hasAlt ? rec.altM : 0.0,
                     rec.hasVel ? rec.speedMs : 0.0,
                     rec.hasVel ? rec.headingDeg : 0.0,
                     rec.tsb ? "[NEW]" : "[UPD]",
                     timeStr.c_str());
    }
    return std::string(buf);
}

} // namespace ast
