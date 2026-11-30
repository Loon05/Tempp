#include "ast/TrackSim.h"
#include "ast/Geo.h"
#include <cmath>
#include <algorithm>

namespace ast {

TrackSim::TrackSim(double radarLatDeg, double radarLonDeg)
    : m_radarLatDeg(radarLatDeg),
      m_radarLonDeg(radarLonDeg),
      m_updatePeriodS(5.0) {
    LoadDefaultScenario();
}

void TrackSim::Clear() {
    m_tracks.clear();
}

void TrackSim::AddTrack(const SimTrack& track) {
    m_tracks.push_back(track);
}

bool TrackSim::DeleteTrack(uint16_t trackNo) {
    for (size_t i = 0; i < m_tracks.size(); ++i) {
        if (m_tracks[i].trackNo == trackNo) {
            m_tracks[i].deleted = true;
            return true;
        }
    }
    return false;
}

void TrackSim::ResetAnnouncements() {
    for (size_t i = 0; i < m_tracks.size(); ++i) {
        if (!m_tracks[i].deleted) {
            m_tracks[i].announced = false;
            m_tracks[i].lastSentS = -1000.0;
        }
    }
}

void TrackSim::LoadDefaultScenario() {
    m_tracks.clear();

    // Track 1: Moving Northeast at 250 m/s
    SimTrack t1;
    t1.trackNo = 1;
    t1.x = -20000.0;
    t1.y = -20000.0;
    VelocityPolarToCartesian(250.0, 45.0, t1.vx, t1.vy);
    t1.alt = 3000.0;
    t1.model = MOTION_CV;
    m_tracks.push_back(t1);

    // Track 2: Moving South at 180 m/s
    SimTrack t2;
    t2.trackNo = 2;
    t2.x = 15000.0;
    t2.y = 30000.0;
    VelocityPolarToCartesian(180.0, 180.0, t2.vx, t2.vy);
    t2.alt = 4500.0;
    t2.model = MOTION_CV;
    m_tracks.push_back(t2);

    // Track 3: Coordinated turn (circular pattern) at 200 m/s, turn rate 0.05 rad/s
    SimTrack t3;
    t3.trackNo = 3;
    t3.x = 25000.0;
    t3.y = -10000.0;
    VelocityPolarToCartesian(200.0, 0.0, t3.vx, t3.vy);
    t3.alt = 6000.0;
    t3.omega = 0.05; // ~2.86 deg/s -> circle in ~125 seconds
    t3.model = MOTION_CT;
    m_tracks.push_back(t3);
}

void TrackSim::LoadTurnScenario() {
    m_tracks.clear();
    SimTrack t;
    t.trackNo = 10;
    t.x = 0.0;
    t.y = 10000.0;
    VelocityPolarToCartesian(220.0, 90.0, t.vx, t.vy);
    t.alt = 5000.0;
    t.omega = 0.06; // Turn clockwise
    t.model = MOTION_CT;
    m_tracks.push_back(t);
}

void TrackSim::LoadCrossingScenario() {
    m_tracks.clear();
    // Two converging targets
    SimTrack t1;
    t1.trackNo = 21;
    t1.x = -30000.0; t1.y = 0.0;
    VelocityPolarToCartesian(250.0, 90.0, t1.vx, t1.vy); // Eastbound
    t1.alt = 3500.0;
    m_tracks.push_back(t1);

    SimTrack t2;
    t2.trackNo = 22;
    t2.x = 30000.0; t2.y = 0.0;
    VelocityPolarToCartesian(250.0, 270.0, t2.vx, t2.vy); // Westbound
    t2.alt = 4000.0;
    m_tracks.push_back(t2);
}

void TrackSim::StepKinematics(double dt) {
    if (dt <= 0.0) return;

    for (size_t i = 0; i < m_tracks.size(); ++i) {
        SimTrack& t = m_tracks[i];
        if (t.deleted) continue;

        if (t.model == MOTION_CV) {
            t.x += t.vx * dt;
            t.y += t.vy * dt;
        } else if (t.model == MOTION_CT) {
            double angle = t.omega * dt;
            double cosW = std::cos(angle);
            double sinW = std::sin(angle);
            double newVx = t.vx * cosW - t.vy * sinW;
            double newVy = t.vx * sinW + t.vy * cosW;

            t.x += (t.vx + newVx) * 0.5 * dt;
            t.y += (t.vy + newVy) * 0.5 * dt;
            t.vx = newVx;
            t.vy = newVy;
        }
    }
}

void TrackSim::CollectBlock(double simTimeS, uint32_t time128, uint8_t sac, uint8_t sic,
                            std::vector<TrackRec>& outBlock,
                            std::vector<TrackRec>& outTerminations) {
    outBlock.clear();
    outTerminations.clear();

    // Check for deleted tracks first
    for (auto it = m_tracks.begin(); it != m_tracks.end(); ) {
        if (it->deleted) {
            TrackRec term;
            term.sac = sac;
            term.sic = sic;
            term.time128 = time128;
            term.trackNo = it->trackNo;
            term.sim = true;
            term.tse = true; // Termination flag
            outTerminations.push_back(term);
            it = m_tracks.erase(it);
        } else {
            ++it;
        }
    }

    // Collect tracks due for transmission
    for (size_t i = 0; i < m_tracks.size() && outBlock.size() < MAX_RECORDS_PER_062_BLOCK; ++i) {
        SimTrack& t = m_tracks[i];
        bool isDue = (!t.announced) || ((simTimeS - t.lastSentS) >= (m_updatePeriodS - 1e-4));
        if (isDue) {
            TrackRec rec;
            rec.sac = sac;
            rec.sic = sic;
            rec.time128 = time128;
            rec.trackNo = t.trackNo;

            // Convert local cartesian (x, y) to WGS-84 (lat, lon)
            CartesianToWgs84(m_radarLatDeg, m_radarLonDeg, t.x, t.y, rec.latDeg, rec.lonDeg);

            // Convert velocity to Polar
            rec.hasVel = true;
            VelocityCartesianToPolar(t.vx, t.vy, rec.speedMs, rec.headingDeg);

            // Altitude
            rec.hasAlt = true;
            rec.altM = t.alt;

            // Track Status
            rec.hasStatus = true;
            rec.mon = true;
            rec.mrh = 1;
            rec.src = 2; // 3D radar
            rec.sim = true;
            rec.tsb = !t.announced; // TSB=1 on first publication
            rec.tse = false;
            rec.friFoe = 3;
            rec.tgtGroup = 1;
            rec.tgtType = 3;

            // Update Ages
            rec.hasAge = true;
            rec.psrAgeS = 1.0;

            // Track Quality
            rec.hasTq = true;
            rec.tq = 10;

            outBlock.push_back(rec);
            t.lastSentS = simTimeS;
            t.announced = true;
        }
    }
}

} // namespace ast
