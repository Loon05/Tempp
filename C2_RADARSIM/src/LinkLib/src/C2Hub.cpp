// C2Hub.cpp - quan ly nhieu C2Client + bang quy dao hop nhat + INI (docs\SPEC.md muc 4).
//
// Khoa: `ctl` tuan tu hoa moi thao tac doi vong doi (Start/Stop/AddRadar/RemoveRadar/SetEnabled/LoadIni); `m` chi bao ve du lieu cau
// hinh/danh sach link. Cac cuoc goi cham (C2Client::Stop() cho toi 20 s/scale) luon NGOAI `m`, nen Links()/Tracks()/GetLink() khong bi chan.
#include "link/C2Hub.h"
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <locale>
#include <map>
#include <mutex>
#include <sstream>
#include <thread>
#include "Net.h"

namespace lnk {

namespace {

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}
std::string Lower(std::string s) { for (size_t i = 0; i < s.size(); ++i) if (s[i] >= 'A' && s[i] <= 'Z') s[i] = static_cast<char>(s[i] - 'A' + 'a'); return s; }

// So nguyen khong dau nghiem ngat (chi chu so), trong [lo, hi].
bool ParseUInt(const std::string& s, long lo, long hi, long& out) {
    if (s.empty() || s.size() > 9) return false;
    long v = 0;
    for (size_t i = 0; i < s.size(); ++i) { if (s[i] < '0' || s[i] > '9') return false; v = v * 10 + (s[i] - '0'); }
    if (v < lo || v > hi) return false;
    out = v; return true;
}
bool ParseDouble(const std::string& s, double& out) {
    if (s.empty()) return false;
    std::istringstream is(s); is.imbue(std::locale::classic());
    double v = 0; is >> v;
    if (is.fail()) return false;
    is >> std::ws; if (!is.eof()) return false;                   // con ky tu thua ("2.5abc")
    if (!(v == v) || v > 1e300 || v < -1e300) return false;
    out = v; return true;
}
std::string OneLine(std::string s) { for (size_t i = 0; i < s.size(); ++i) if (s[i] == '\r' || s[i] == '\n') s[i] = ' '; return s; }

struct IniSection { std::string name; std::map<std::string, std::string> kv; };

} // namespace

struct C2Hub::Impl {
    struct Link { int id; RadarConfig cfg; std::shared_ptr<C2Client> cl; Link() : id(0) {} };

    std::mutex ctl;
    mutable std::mutex m;
    CenterConfig center;
    IClock* clock;
    HistoryConfig hcfg;
    bool running;
    int nextId;
    std::map<int, Link> links;
    TrackTable table;
    EventLog ev;
    PacketLog pk;

    Impl() : clock(nullptr), running(false), nextId(1), ev(500), pk(5000) {}

    HistoryConfig ScaledHist() const { HistoryConfig h = hcfg; h.timeScale = center.timeScale > 0 ? center.timeScale : 1.0; return h; }   // goi khi giu m

    // Mo link `id` (goi khi giu ctl, KHONG giu m). Loi bind/IP -> ghi su kien, link o IDLE.
    void OpenLink(int id) {
        ClientConfig cc; RadarConfig rc; IClock* clk;
        {
            std::lock_guard<std::mutex> g(m);
            std::map<int, Link>::iterator it = links.find(id);
            if (it == links.end() || it->second.cl) return;
            rc = it->second.cfg;
            cc.linkId = id; cc.name = rc.name; cc.radarIp = rc.ip; cc.radarPort = rc.port; cc.uid = center.uid;
            cc.bindIp = center.bindIp; cc.localPort = rc.localPort;
            cc.timeScale = center.timeScale > 0 ? center.timeScale : 1.0;
            clk = clock;
        }
        cc.clock = clk;
        std::shared_ptr<C2Client> c(new C2Client);
        if (!c->Start(cc, &table, &ev, &pk)) {
            ev.Add(id, "Khong mo duoc lien ket toi " + rc.ip + ":" + std::to_string(rc.port) + " (cong cuc bo/IP sai?)");
            return;
        }
        std::lock_guard<std::mutex> g(m);
        std::map<int, Link>::iterator it = links.find(id);
        if (it != links.end()) it->second.cl = c;
    }

    // Ngat sach 1 client (ngoai m) roi xoa track cua link.
    void CloseClient(int id, const std::shared_ptr<C2Client>& c) {
        if (c) c->Stop();
        table.ClearLink(id);
    }

    // Ngat dong thoi moi client trong `v` (thoi gian = lau nhat, khong cong don).
    void StopAll(const std::vector<std::pair<int, std::shared_ptr<C2Client> > >& v) {
        std::vector<std::thread> th;
        for (size_t i = 0; i < v.size(); ++i) {
            if (!v[i].second) continue;
            std::shared_ptr<C2Client> c = v[i].second;
            th.push_back(std::thread([c]() { c->Stop(); }));
        }
        for (size_t i = 0; i < th.size(); ++i) th[i].join();
        for (size_t i = 0; i < v.size(); ++i) table.ClearLink(v[i].first);
    }

    bool Duplicate(uint32_t ipNet, uint16_t port) const {                     // goi khi giu m
        for (std::map<int, Link>::const_iterator it = links.begin(); it != links.end(); ++it) {
            uint32_t x = 0;
            if (net::ParseIp(it->second.cfg.ip, x) && x == ipNet && it->second.cfg.port == port) return true;
        }
        return false;
    }
    int AddLocked(const RadarConfig& r) {                                     // goi khi giu m; -1 neu khong hop le
        uint32_t ip = 0;
        if (r.ip.empty() || !net::ParseIp(r.ip, ip) || r.port == 0) return -1;
        if (static_cast<int>(links.size()) >= MAX_LINKS || Duplicate(ip, r.port)) return -1;
        Link l; l.id = nextId++; l.cfg = r;
        links[l.id] = l;
        return l.id;
    }
};

C2Hub::C2Hub() : p_(new Impl) {}
C2Hub::~C2Hub() { Stop(); }

void C2Hub::SetCenter(const CenterConfig& c) {
    std::lock_guard<std::mutex> g(p_->m);
    p_->center = c;
}
CenterConfig C2Hub::Center() const { std::lock_guard<std::mutex> g(p_->m); return p_->center; }
void C2Hub::SetClock(IClock* c) { std::lock_guard<std::mutex> g(p_->m); p_->clock = c; }
void C2Hub::SetHistoryConfig(const HistoryConfig& h) {
    std::lock_guard<std::mutex> g(p_->m);
    p_->hcfg = h;
    p_->table.SetConfig(p_->ScaledHist());                   // ap dung cho quy dao tao SAU do; Start() dat lai theo timeScale hien hanh
}

int C2Hub::AddRadar(const RadarConfig& r) {
    Impl& s = *p_;
    int id; bool open = false;
    {
        std::lock_guard<std::mutex> g(s.m);                  // KHONG lay ctl khi hub dang dung: AddRadar khong bi chan boi Stop()
        id = s.AddLocked(r);
        open = id > 0 && s.running && r.enabled;
    }
    if (!open) return id;
    std::lock_guard<std::mutex> cg(s.ctl);
    {
        std::lock_guard<std::mutex> g(s.m);
        std::map<int, Impl::Link>::iterator it = s.links.find(id);
        if (it == s.links.end() || it->second.cl) return id;             // da bi xoa / da mo
        open = s.running && it->second.cfg.enabled;                     // Stop() co the da chay xong sau khi doc running lan dau
    }
    if (open) s.OpenLink(id);
    return id;
}

bool C2Hub::RemoveRadar(int linkId) {
    Impl& s = *p_;
    std::lock_guard<std::mutex> cg(s.ctl);
    std::shared_ptr<C2Client> c;
    {
        std::lock_guard<std::mutex> g(s.m);
        std::map<int, Impl::Link>::iterator it = s.links.find(linkId);
        if (it == s.links.end()) return false;
        c = it->second.cl;
    }
    s.CloseClient(linkId, c);
    std::lock_guard<std::mutex> g(s.m);
    s.links.erase(linkId);
    return true;
}

bool C2Hub::SetEnabled(int linkId, bool enabled) {
    Impl& s = *p_;
    std::lock_guard<std::mutex> cg(s.ctl);
    std::shared_ptr<C2Client> c; bool open = false;
    {
        std::lock_guard<std::mutex> g(s.m);
        std::map<int, Impl::Link>::iterator it = s.links.find(linkId);
        if (it == s.links.end()) return false;
        it->second.cfg.enabled = enabled;
        if (!enabled) c = it->second.cl;
        else open = s.running && !it->second.cl;
    }
    if (!enabled) {
        s.CloseClient(linkId, c);
        std::lock_guard<std::mutex> g(s.m);
        std::map<int, Impl::Link>::iterator it = s.links.find(linkId);
        if (it != s.links.end()) it->second.cl.reset();
    } else if (open) {
        s.OpenLink(linkId);
    }
    return true;
}

bool C2Hub::Start() {
    Impl& s = *p_;
    std::lock_guard<std::mutex> cg(s.ctl);
    std::vector<int> ids;
    {
        std::lock_guard<std::mutex> g(s.m);
        if (s.running) return true;
        uint32_t bip = 0;
        if (!net::ParseBindIp(s.center.bindIp, bip)) return false;
        s.table.SetConfig(s.ScaledHist());
        s.running = true;
        for (std::map<int, Impl::Link>::iterator it = s.links.begin(); it != s.links.end(); ++it)
            if (it->second.cfg.enabled) ids.push_back(it->first);
    }
    s.ev.Add(0, "Hub bat dau: " + std::to_string(ids.size()) + " lien ket");
    for (size_t i = 0; i < ids.size(); ++i) s.OpenLink(ids[i]);
    return true;
}

void C2Hub::Stop() {
    Impl& s = *p_;
    std::lock_guard<std::mutex> cg(s.ctl);
    std::vector<std::pair<int, std::shared_ptr<C2Client> > > v;
    {
        std::lock_guard<std::mutex> g(s.m);
        if (!s.running) {                                    // khong chay nhung co the con client mo thu cong: don sach
            for (std::map<int, Impl::Link>::iterator it = s.links.begin(); it != s.links.end(); ++it)
                if (it->second.cl) v.push_back(std::make_pair(it->first, it->second.cl));
            if (v.empty()) return;
        } else {
            for (std::map<int, Impl::Link>::iterator it = s.links.begin(); it != s.links.end(); ++it)
                if (it->second.cl) v.push_back(std::make_pair(it->first, it->second.cl));
            s.running = false;
        }
    }
    s.StopAll(v);                                            // ngoai khoa, dong thoi
    {
        std::lock_guard<std::mutex> g(s.m);
        for (std::map<int, Impl::Link>::iterator it = s.links.begin(); it != s.links.end(); ++it) it->second.cl.reset();
    }
    s.ev.Add(0, "Hub dung");
}

bool C2Hub::IsRunning() const { std::lock_guard<std::mutex> g(p_->m); return p_->running; }

namespace {
void FillInfo(int id, const RadarConfig& cfg, const std::shared_ptr<C2Client>& cl, const TrackTable& table, LinkInfo& out) {
    out.linkId = id; out.cfg = cfg;
    if (cl) {
        out.state = cl->State(); out.localPort = cl->LocalPort(); out.remotePort = cl->RemotePort();
        out.sac = cl->RadarSac(); out.sic = cl->RadarSic(); out.stats = cl->Stats(); out.sync = cl->Sync();
    } else {
        out.state = LINK_IDLE;
    }
    out.trackCount = table.SizeLink(id);
    out.hist = table.Stats(id);
}
} // namespace

bool C2Hub::GetLink(int linkId, LinkInfo& out) const {
    const Impl& s = *p_;
    RadarConfig cfg; std::shared_ptr<C2Client> cl;
    {
        std::lock_guard<std::mutex> g(s.m);
        std::map<int, Impl::Link>::const_iterator it = s.links.find(linkId);
        if (it == s.links.end()) return false;
        cfg = it->second.cfg; cl = it->second.cl;
    }
    FillInfo(linkId, cfg, cl, s.table, out);                 // truy van client/bang NGOAI khoa hub
    return true;
}

std::vector<LinkInfo> C2Hub::Links() const {
    const Impl& s = *p_;
    std::vector<Impl::Link> snap;
    {
        std::lock_guard<std::mutex> g(s.m);
        for (std::map<int, Impl::Link>::const_iterator it = s.links.begin(); it != s.links.end(); ++it) snap.push_back(it->second);
    }
    std::vector<LinkInfo> v;
    for (size_t i = 0; i < snap.size(); ++i) { LinkInfo li; FillInfo(snap[i].id, snap[i].cfg, snap[i].cl, s.table, li); v.push_back(li); }
    return v;                                                // std::map -> da tang dan theo linkId
}

std::vector<HubTrack> C2Hub::Tracks() const { return p_->table.Snapshot(); }
size_t C2Hub::TrackCount() const { return p_->table.Size(); }
std::vector<TrackRecord> C2Hub::History(int linkId, uint16_t tn) const { return p_->table.History(linkId, tn); }
std::vector<MergedTrack> C2Hub::Merged(double tMs, double maxExtrapMs) const { return MergeAtTime(p_->table.Snapshot(), tMs, maxExtrapMs); }
EventLog&  C2Hub::Events() { return p_->ev; }
PacketLog& C2Hub::Packets() { return p_->pk; }

// ---------------- INI ----------------
bool C2Hub::LoadIni(const std::string& path) {
    Impl& s = *p_;
    std::string text;
    {
        std::ifstream f(path.c_str(), std::ios::binary);
        if (!f) return false;
        text.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (f.bad()) return false;
    }
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF && static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF) text.erase(0, 3);

    // Phan tich tha thu: chi Center va cac muc bat dau bang "Radar" (khong phan biet hoa thuong); muc/khoa la bi bo qua.
    std::map<std::string, std::string> center; bool haveCenter = false;
    std::vector<IniSection> radars;
    int cur = 0;                                             // 0 = khong quan tam, 1 = Center, 2 = Radar
    std::istringstream is(text);
    std::string line;
    while (std::getline(is, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[') {
            size_t e = line.find(']');
            std::string name = Trim(line.substr(1, e == std::string::npos ? std::string::npos : e - 1));
            std::string low = Lower(name);
            if (low == "center") { cur = 1; haveCenter = true; }
            else if (low.compare(0, 5, "radar") == 0) { cur = 2; IniSection sec; sec.name = name; radars.push_back(sec); }
            else cur = 0;
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos || cur == 0) continue;
        std::string k = Lower(Trim(line.substr(0, eq))), v = Trim(line.substr(eq + 1));
        if (cur == 1) center[k] = v; else radars.back().kv[k] = v;
    }
    (void)haveCenter;

    CenterConfig cc;
    { std::map<std::string, std::string>::const_iterator it = center.find("uid"); long u = 0;
      if (it != center.end() && ParseUInt(it->second, 1, 255, u)) cc.uid = static_cast<uint8_t>(u); }
    { std::map<std::string, std::string>::const_iterator it = center.find("bindip"); if (it != center.end()) cc.bindIp = it->second; }
    { std::map<std::string, std::string>::const_iterator it = center.find("timescale"); double d = 0;
      if (it != center.end() && ParseDouble(it->second, d) && d > 0) cc.timeScale = d; }

    std::vector<RadarConfig> rcs;
    for (size_t i = 0; i < radars.size(); ++i) {
        const std::map<std::string, std::string>& kv = radars[i].kv;
        RadarConfig rc; rc.name = radars[i].name;
        std::map<std::string, std::string>::const_iterator it;
        uint32_t ipv = 0;
        it = kv.find("ip");
        if (it == kv.end() || !net::ParseIp(it->second, ipv)) continue;           // thieu / sai Ip -> bo muc
        rc.ip = it->second;
        it = kv.find("port"); long pv = 0;
        if (it != kv.end()) { if (!ParseUInt(it->second, 1, 65535, pv)) continue; rc.port = static_cast<uint16_t>(pv); }   // co Port nhung sai -> bo
        it = kv.find("name"); if (it != kv.end() && !it->second.empty()) rc.name = it->second;
        it = kv.find("enabled");
        if (it != kv.end()) { std::string e = Lower(it->second); rc.enabled = !(e == "0" || e == "false" || e == "no" || e == "off"); }
        it = kv.find("localport"); long lp = 0;
        if (it != kv.end() && ParseUInt(it->second, 0, 65535, lp)) rc.localPort = static_cast<uint16_t>(lp);
        rcs.push_back(rc);
    }

    // Ap dung: thay toan bo danh sach (ngat sach cac link cu, danh so lai tu 1).
    std::lock_guard<std::mutex> cg(s.ctl);
    std::vector<std::pair<int, std::shared_ptr<C2Client> > > old;
    bool wasRunning;
    {
        std::lock_guard<std::mutex> g(s.m);
        wasRunning = s.running;
        for (std::map<int, Impl::Link>::iterator it = s.links.begin(); it != s.links.end(); ++it) old.push_back(std::make_pair(it->first, it->second.cl));
    }
    s.StopAll(old);
    std::vector<int> toOpen;
    {
        std::lock_guard<std::mutex> g(s.m);
        s.links.clear();
        s.nextId = 1;
        s.center = cc;
        for (size_t i = 0; i < rcs.size(); ++i) { int id = s.AddLocked(rcs[i]); if (id > 0 && wasRunning && rcs[i].enabled) toOpen.push_back(id); }
        if (wasRunning) s.table.SetConfig(s.ScaledHist());
        s.table.ResetStats();                                // linkId danh lai tu 1: khong thua ke bo dem cong don cua link cu
    }
    for (size_t i = 0; i < toOpen.size(); ++i) s.OpenLink(toOpen[i]);
    return true;
}

bool C2Hub::SaveIni(const std::string& path) const {
    const Impl& s = *p_;
    std::ostringstream o; o.imbue(std::locale::classic());
    {
        std::lock_guard<std::mutex> g(s.m);
        o << "[Center]\r\nUid=" << static_cast<int>(s.center.uid) << "\r\nBindIp=" << OneLine(s.center.bindIp)
          << "\r\nTimeScale=" << std::setprecision(15) << s.center.timeScale << "\r\n";
        int n = 0;
        for (std::map<int, Impl::Link>::const_iterator it = s.links.begin(); it != s.links.end(); ++it) {
            const RadarConfig& r = it->second.cfg;
            o << "\r\n[Radar" << ++n << "]\r\nName=" << OneLine(r.name) << "\r\nIp=" << r.ip << "\r\nPort=" << r.port
              << "\r\nEnabled=" << (r.enabled ? 1 : 0) << "\r\n";
            if (r.localPort) o << "LocalPort=" << r.localPort << "\r\n";
        }
    }
    std::ofstream f(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!f) return false;
    const std::string t = o.str();
    f.write(t.data(), static_cast<std::streamsize>(t.size()));
    f.flush();
    return f.good();
}

} // namespace lnk
