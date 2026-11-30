// main.cpp - runner cua LinkTests. Dung: LinkTests.exe [--list] [ten_con_chua_trong_ten_test_hoac_ma_yeu_cau ...]
#include "RawNet.h"
#include "CrashDiag.h"
#include <cstring>

const char* const REC_A_NEW = "B9 91 41 08 01 01 00 00 00 01 23 0E F4 1F 4B 46 2B 05 DC 09 C4 40 00 29 A1 61 26 07";
const char* const REC_A_UPD = "B9 91 41 08 01 01 00 00 00 01 23 0E F4 1F 4B 46 2B 05 DC 09 C4 40 00 29 81 61 26 07";
const char* const REC_B_NEW = "B9 91 41 08 01 01 00 00 00 0F FF E7 EA 60 94 79 30 FF CE 00 00 C0 00 29 A1 61 20 00";

std::vector<TestCase>& Registry() { static std::vector<TestCase> r; return r; }

static int g_failsInTest = 0;
void ReportFail(const std::string& what, const char* file, int line) {
    ++g_failsInTest;
    const char* f = std::strrchr(file, 92); f = f ? f + 1 : file;
    std::cout << "    FAIL " << f << ":" << line << "  " << what << std::endl;
}

int main(int argc, char** argv) {
    crashdiag::Install();
    WSADATA wsa; ::WSAStartup(MAKEWORD(2, 2), &wsa);
    std::vector<std::string> filters; bool listOnly = false;
    for (int i = 1; i < argc; ++i) { if (!std::strcmp(argv[i], "--list")) listOnly = true; else filters.push_back(argv[i]); }
    int total = 0, failed = 0; std::vector<std::string> failedNames;
    int64_t t0 = NowMsT();
    std::vector<TestCase>& R = Registry();
    for (size_t i = 0; i < R.size(); ++i) {
        std::string name = R[i].name, req = R[i].req;
        if (!filters.empty()) {
            bool ok = false;
            for (size_t k = 0; k < filters.size(); ++k) if (name.find(filters[k]) != std::string::npos || req.find(filters[k]) != std::string::npos) ok = true;
            if (!ok) continue;
        }
        if (listOnly) { std::cout << req << "\t" << name << std::endl; continue; }
        ++total; g_failsInTest = 0; crashdiag::CurTest() = R[i].name;
        int64_t ts = NowMsT();
        try { R[i].fn(); }
        catch (const TestAbort&) {}
        catch (const std::exception& e) { ReportFail(std::string("exception: ") + e.what(), __FILE__, __LINE__); }
        catch (...) { ReportFail("unknown exception", __FILE__, __LINE__); }
        double sec = (NowMsT() - ts) / 1000.0;
        std::printf("[%s] %-34s (%s) %.2fs\n", g_failsInTest ? "FAIL" : "PASS", name.c_str(), req.c_str(), sec);
        std::fflush(stdout);
        if (g_failsInTest) { ++failed; failedNames.push_back(name); }
    }
    if (listOnly) return 0;
    std::printf("\nTOTAL %d  PASS %d  FAIL %d  (%.1fs)\n", total, total - failed, failed, (NowMsT() - t0) / 1000.0);
    ::WSACleanup();
    return failed ? 1 : 0;
}
