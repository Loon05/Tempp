#pragma once
#include <cstdint>
#include <vector>
#include "ast/Cat062.h"

namespace ast {

enum SimMotionModel {
    MOTION_CV = 0, // Constant Velocity
    MOTION_CT = 1  // Coordinated Turn
};

struct SimTrack {
    uint16_t       trackNo;
    double         x;           // East (meters)
    double         y;           // North (meters)
    double         vx;          // East velocity (m/s)
    double         vy;          // North velocity (m/s)
    double         alt;         // Altitude (meters)
    double         omega;       // Turn rate (rad/s)
    SimMotionModel model;
    double         lastSentS;
    bool           announced;   // If false, TSB = 1 on first transmission
    bool           deleted;     // If true, transmit TSE = 1 then remove

    SimTrack()
        : trackNo(1), x(0.0), y(0.0), vx(0.0), vy(0.0), alt(3000.0),
          omega(0.0), model(MOTION_CV), lastSentS(-1000.0),
          announced(false), deleted(false) {}
};

class TrackSim {
public:
    TrackSim(double radarLatDeg = 21.0285, double radarLonDeg = 105.8542);

    void SetRadarOrigin(double latDeg, double lonDeg) {
        m_radarLatDeg = latDeg;
        m_radarLonDeg = lonDeg;
    }

    void SetUpdatePeriod(double periodS) { m_updatePeriodS = periodS; }
    double GetUpdatePeriod() const { return m_updatePeriodS; }

    void Clear();
    void AddTrack(const SimTrack& track);
    bool DeleteTrack(uint16_t trackNo); // Marks as deleted for TSE=1 transmission
    void ResetAnnouncements();          // Reset TSB=1 announcement state for new service subscriber

    // Preset scenarios
    void LoadDefaultScenario();
    void LoadTurnScenario();
    void LoadCrossingScenario();

    // Advance physical kinematics by dt seconds
    void StepKinematics(double dt);

    // Collect tracks due for transmission (up to 20 records per block)
    // and termination records
    void CollectBlock(double simTimeS, uint32_t time128, uint8_t sac, uint8_t sic,
                      std::vector<TrackRec>& outBlock,
                      std::vector<TrackRec>& outTerminations);

    size_t GetActiveTrackCount() const { return m_tracks.size(); }
    const std::vector<SimTrack>& GetTracks() const { return m_tracks; }

private:
    double                m_radarLatDeg;
    double                m_radarLonDeg;
    double                m_updatePeriodS;
    std::vector<SimTrack> m_tracks;
};

} // namespace ast
