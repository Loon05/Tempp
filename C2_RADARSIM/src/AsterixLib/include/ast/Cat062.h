#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>
#include <string>
#include "ast/Cat061.h"

namespace ast {

struct TrackRec {
    uint8_t  sac;
    uint8_t  sic;
    uint32_t time128;
    uint16_t trackNo;

    double   latDeg;
    double   lonDeg;

    bool     hasAlt;
    double   altM;

    bool     hasVel;
    double   speedMs;
    double   headingDeg;

    bool     hasStatus;
    bool     mon;
    bool     spi;
    uint8_t  mrh;
    uint8_t  src;
    bool     cnf;

    bool     sim;
    bool     tse;
    bool     tsb;
    bool     fpc;
    bool     jam;
    uint8_t  ntg;

    bool     ama;
    uint8_t  friFoe;
    bool     me;
    bool     mi;

    uint8_t  tgtGroup;
    uint8_t  tgtType;

    bool     hasAge;
    double   psrAgeS;

    bool     hasTq;
    uint8_t  tq;

    TrackRec()
        : sac(3), sic(1), time128(0), trackNo(1),
          latDeg(0.0), lonDeg(0.0),
          hasAlt(false), altM(0.0),
          hasVel(false), speedMs(0.0), headingDeg(0.0),
          hasStatus(false), mon(false), spi(false), mrh(1), src(2), cnf(false),
          sim(true), tse(false), tsb(false), fpc(false), jam(false), ntg(0),
          ama(false), friFoe(3), me(false), mi(false),
          tgtGroup(1), tgtType(3),
          hasAge(false), psrAgeS(1.0),
          hasTq(false), tq(10) {}
};

// Encode up to 20 track records into a single CAT 062 Data Block
size_t Encode062(const TrackRec* recs, size_t count, uint8_t* outBuf, size_t capacity);

// Encode a single Track Termination record (TSE = 1)
size_t Encode062Termination(const TrackRec& rec, uint8_t* outBuf, size_t capacity);

// Decode CAT 062 Data Block into a vector of track records
DecodeStatus Decode062(const uint8_t* inBuf, size_t length, std::vector<TrackRec>& outRecs);

// Human-readable summary of track record
std::string Summarize062(const TrackRec& rec);

} // namespace ast
