// main.cpp - ProbeCenter: cong cu nghiem thu B2 tu phia trung tam (console, khong UI).
// Dung lnk::C2Hub (uid=2, bindIp=127.0.0.1, timeScale=1) de ket noi 1 radar --ip --port,
// do cac moc: STREAMING_MS, PEAK_TRACKS, DEL_MS, RX062, va in thong so dong bo gio.
// Ket thuc: "PASS" hoac "FAIL <ly do>" roi "ALLDONE". Exit 0 chi khi PASS.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "link/C2Hub.h"

namespace {

const char* StateName(lnk::LinkState s) {
    switch (s) {
    case lnk::LINK_IDLE:        return "IDLE";
    case lnk::LINK_CONNECTING:  return "CONNECTING";
    case lnk::LINK_SESSION:     return "SESSION";
    case lnk::LINK_STREAMING:   return "STREAMING";
    case lnk::LINK_CLOSING:     return "CLOSING";
    }
    return "?";
}

const char* QualityName(lnk::SyncQuality q) {
    switch (q) {
    case lnk::SYNC_NONE:   return "NONE";
    case lnk::SYNC_ONEWAY: return "ONEWAY";
    case lnk::SYNC_TWOWAY: return "TWOWAY";
    }
    return "?";
}

std::string ArgOf(int argc, char** argv, const char* key, const std::string& def) {
    for (int i = 1; i < argc - 1; ++i)
        if (!std::strcmp(argv[i], key)) return argv[i + 1];
    return def;
}

} // namespace

int main(int argc, char** argv) {
    WSADATA wsa; ::WSAStartup(MAKEWORD(2, 2), &wsa);

    std::string ip   = ArgOf(argc, argv, "--ip", "127.0.0.1");
    unsigned    port = (unsigned)std::atoi(ArgOf(argc, argv, "--port", "8000").c_str());
    int         expect      = std::atoi(ArgOf(argc, argv, "--expect", "4").c_str());
    int         updMin      = std::atoi(ArgOf(argc, argv, "--upd-min", "8").c_str());
    long long   zeroTimeout = std::atoll(ArgOf(argc, argv, "--zero-timeout-ms", "35000").c_str());

    std::printf("ProbeCenter ip=%s port=%u expect=%d updMin=%d zeroTimeoutMs=%lld\n",
                ip.c_str(), port, expect, updMin, zeroTimeout);
    std::fflush(stdout);

    lnk::C2Hub hub;
    lnk::CenterConfig cc; cc.uid = 2; cc.bindIp = "127.0.0.1"; cc.timeScale = 1.0;
    hub.SetCenter(cc);
    lnk::RadarConfig rc; rc.name = "probe"; rc.ip = ip; rc.port = (uint16_t)port; rc.enabled = true;
    if (hub.AddRadar(rc) != 1) {
        std::printf("FAIL bad-radar-config ip=%s port=%u\nALLDONE\n", ip.c_str(), port);
        std::fflush(stdout);
        return 1;
    }
    if (!hub.Start()) {
        std::printf("FAIL hub-start bindIp=%s\nALLDONE\n", cc.bindIp.c_str());
        std::fflush(stdout);
        return 1;
    }

    const int64_t t0 = lnk::NowMs();
    int64_t streamingMs = -1;   // luc vao LINK_STREAMING (tu t0)
    int64_t reachedMs   = -1;   // luc TrackCount >= expect (tu t0)
    int64_t delMs       = -1;   // khoang tu luc dat expect den luc TrackCount == 0
    size_t  peakTracks  = 0;
    int  lastState = -1;
    size_t lastTracks = (size_t)-1;
    uint64_t lastRx062 = 0;
    std::string fail;

    for (;;) {
        lnk::LinkInfo li;
        if (!hub.GetLink(1, li)) { fail = "link-gone"; break; }
        const int64_t now = lnk::NowMs() - t0;

        if ((int)li.state != lastState) {
            std::printf("T+%lldms STATE=%s\n", (long long)now, StateName(li.state));
            std::fflush(stdout);
            lastState = (int)li.state;
        }
        if (li.state == lnk::LINK_STREAMING && streamingMs < 0) {
            streamingMs = now;
            std::printf("T+%lldms STREAMING_MS=%lld\n", (long long)now, (long long)streamingMs);
            std::fflush(stdout);
        }
        if (li.stats.rx062Records != lastRx062) {
            std::printf("T+%lldms RX062=%llu\n", (long long)now, (unsigned long long)li.stats.rx062Records);
            std::fflush(stdout);
            lastRx062 = li.stats.rx062Records;
        }

        const size_t tracks = hub.TrackCount();
        if (tracks != lastTracks) {
            std::printf("T+%lldms TRACKS=%u\n", (long long)now, (unsigned)tracks);
            std::fflush(stdout);
            lastTracks = tracks;
        }
        if (tracks > peakTracks) peakTracks = tracks;
        if (tracks >= (size_t)expect && reachedMs < 0) {
            reachedMs = now;
            std::printf("T+%lldms TRACKS_REACHED_MS=%lld\n", (long long)now, (long long)reachedMs);
            std::fflush(stdout);
        }
        if (reachedMs >= 0 && tracks == 0) {
            delMs = now - reachedMs;
            std::printf("T+%lldms DEL_MS=%lld\n", (long long)now, (long long)delMs);
            std::fflush(stdout);
            break;
        }

        if (streamingMs < 0 && now >= 20000) { fail = "STREAMING_TIMEOUT"; break; }
        if (streamingMs >= 0 && reachedMs < 0 && now - streamingMs >= 15000) { fail = "TRACKS_TIMEOUT"; break; }
        if (reachedMs >= 0 && delMs < 0 && now - reachedMs >= zeroTimeout) { fail = "DEL_TIMEOUT"; break; }

        ::Sleep(100);
    }

    // Thong so chan doan (in ca khi FAIL de chuan doan).
    lnk::LinkInfo li;
    hub.GetLink(1, li);
    std::printf("DIAG state=%s tracks=%u rx062=%llu tx=%llu reconnects=%llu\n",
                StateName(li.state), (unsigned)hub.TrackCount(),
                (unsigned long long)li.stats.rx062Records, (unsigned long long)li.stats.txPackets,
                (unsigned long long)li.stats.reconnects);
    std::printf("OFFSET=%.3f RTT=%.3f Q=%s LATE=%llu DUP=%llu\n",
                li.sync.offsetMs, li.sync.rttMs, QualityName(li.sync.quality),
                (unsigned long long)li.hist.late, (unsigned long long)li.hist.dup);
    std::printf("STREAMING_MS=%lld PEAK_TRACKS=%u RX062=%llu DEL_MS=%lld\n",
                (long long)streamingMs, (unsigned)peakTracks,
                (unsigned long long)li.stats.rx062Records, (long long)delMs);
    std::fflush(stdout);

    hub.Stop();

    int code = 1;
    if (fail.empty()) {
        if (li.stats.rx062Records < (uint64_t)updMin)
            std::printf("FAIL RX062_LOW %llu<%d\n", (unsigned long long)li.stats.rx062Records, updMin);
        else {
            std::printf("PASS\n");
            code = 0;
        }
    } else {
        std::printf("FAIL %s\n", fail.c_str());
    }
    std::printf("ALLDONE\n");
    std::fflush(stdout);
    ::WSACleanup();
    return code;
}
