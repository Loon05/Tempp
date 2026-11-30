#pragma once
// CLocal.h (Radar) - C2_Local: thong so chuong trinh doc tu radar.ini luc khoi dong.
// PurServer tu lo whitelist/timeout; o day giu cau hinh radar + vung gioi han + PPI.
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>
#include <windows.h>
#include "CDefine.h"

class C2_Local {
public:
    uint8_t  sac = 1, sic = 1;                    // I061/010, I062/010 (SIC = StationId)
    std::string name = "Radar-1";
    std::string bindIp = "";                      // "" = INADDR_ANY
    uint16_t requestPort = 10000;                 // cong yeu cau; cong phien = +1..+10
    std::vector<uint8_t> allowedUids{ 1, 2, 3, 4 };// rong = PurServer tu dung mac dinh
    double   timeScale = 1.0;
    double   trackUpdatePeriodSec = 5.0;
    double   clockOffsetSec = 0.0;                // chi mo phong lech gio
    int      seedTracks = 0;                      // tao san N track demo quanh CenterLat/CenterLon
    double   centerLat = 21.0285, centerLon = 105.8542;
    double   rangeKm = 0;                         // 0 = auto

    // ---- Vung gioi han quy dao: ra khoi vung -> tu xoa ----
    void SetBounds(double lat0, double lat1, double lon0, double lon1) {
        boundLatMin = lat0; boundLatMax = lat1; boundLonMin = lon0; boundLonMax = lon1;
    }
    void GetBounds(double& lat0, double& lat1, double& lon0, double& lon1) const {
        lat0 = boundLatMin; lat1 = boundLatMax; lon0 = boundLonMin; lon1 = boundLonMax;
    }
    bool InBounds(double lat, double lon) const {
        return lat >= boundLatMin && lat <= boundLatMax && lon >= boundLonMin && lon <= boundLonMax;
    }

    std::string AllowedUidsCsv() const {
        std::string s;
        for (size_t i = 0; i < allowedUids.size(); ++i) {
            if (!s.empty()) s += ',';
            s += std::to_string((unsigned)allowedUids[i]);
        }
        return s;
    }

    bool Load(const std::string& ini) {
        sac = (uint8_t)GetPrivateProfileIntA("Radar", "SAC", 1, ini.c_str());
        sic = (uint8_t)GetPrivateProfileIntA("Radar", "SIC", 1, ini.c_str());
        name = GetIniStr(ini, "Radar", "Name", "Radar-1");
        bindIp = GetIniStr(ini, "Radar", "BindIp", "");

        // Tuong thich nguoc: thieu RequestPort -> [Net] ListenPort cu.
        int rp = GetPrivateProfileIntA("Radar", "RequestPort", -1, ini.c_str());
        if (rp < 1 || rp > 65535)
            rp = GetPrivateProfileIntA("Net", "ListenPort", 10000, ini.c_str());
        if (rp < 1 || rp > 65535) rp = 8000;
        requestPort = (uint16_t)rp;

        allowedUids = ParseUids(GetIniStr(ini, "Radar", "AllowedUids", "1,2,3,4"));
        timeScale = GetIniDouble(ini, "Radar", "TimeScale", 1.0);
        if (timeScale <= 0) timeScale = 1.0;
        trackUpdatePeriodSec = GetIniDouble(ini, "Radar", "TrackUpdatePeriodSec", 5.0);
        if (trackUpdatePeriodSec <= 0) trackUpdatePeriodSec = 5.0;
        clockOffsetSec = GetIniDouble(ini, "Radar", "ClockOffsetSec", 0.0);
        seedTracks = GetPrivateProfileIntA("Radar", "SeedTracks", 0, ini.c_str());
        centerLat = GetIniDouble(ini, "Radar", "CenterLat", 0.0);
        centerLon = GetIniDouble(ini, "Radar", "CenterLon", 0.0);
        rangeKm   = GetIniDouble(ini, "Radar", "RangeKm", 0.0);

        double la0 = GetIniDouble(ini, "Radar", "BoundLatMin", C2_BOUND_LAT_MIN);
        double la1 = GetIniDouble(ini, "Radar", "BoundLatMax", C2_BOUND_LAT_MAX);
        double lo0 = GetIniDouble(ini, "Radar", "BoundLonMin", C2_BOUND_LON_MIN);
        double lo1 = GetIniDouble(ini, "Radar", "BoundLonMax", C2_BOUND_LON_MAX);
        if (la1 < la0) { double t = la0; la0 = la1; la1 = t; }
        if (lo1 < lo0) { double t = lo0; lo0 = lo1; lo1 = t; }
        SetBounds(la0, la1, lo0, lo1);
        return true;
    }

    // ---- Helper dung chung cho DlgLinks (ghi ini) ----
    static double ParseDouble(const std::string& s, double def) {
        if (s.empty()) return def;
        char* end = nullptr;
        double v = std::strtod(s.c_str(), &end);
        return (end && *end == '\0') ? v : def;
    }

private:
    static std::string GetIniStr(const std::string& ini, const char* sec, const char* key, const char* def) {
        char b[512] = {};
        GetPrivateProfileStringA(sec, key, def, b, sizeof(b), ini.c_str());
        return std::string(b);
    }
    static double GetIniDouble(const std::string& ini, const char* sec, const char* key, double def) {
        char b[64] = {};
        GetPrivateProfileStringA(sec, key, "", b, sizeof(b), ini.c_str());
        if (!b[0]) return def;
        char* end = nullptr;
        double v = std::strtod(b, &end);
        return (end && *end == '\0') ? v : def;
    }
    static std::vector<uint8_t> ParseUids(const std::string& csv) {
        std::vector<uint8_t> v;
        std::stringstream ss(csv); std::string tok;
        while (std::getline(ss, tok, ',')) {
            while (!tok.empty() && (tok.front() == ' ' || tok.front() == '\t')) tok.erase(tok.begin());
            while (!tok.empty() && (tok.back() == ' ' || tok.back() == '\t')) tok.pop_back();
            if (tok.empty()) continue;
            char* end = nullptr;
            long n = std::strtol(tok.c_str(), &end, 10);
            if (end && *end == '\0' && n >= 1 && n <= 255) v.push_back((uint8_t)n);
        }
        return v;
    }

    double boundLatMin = C2_BOUND_LAT_MIN, boundLatMax = C2_BOUND_LAT_MAX;
    double boundLonMin = C2_BOUND_LON_MIN, boundLonMax = C2_BOUND_LON_MAX;
};
