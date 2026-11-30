#pragma once
// TestHarness.h - khung test console tu viet (khong package ngoai). Moi test gan 1 muc dac ta (docs\SPEC.md).
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

struct TestAbort {};
struct TestCase { const char* name; const char* req; void (*fn)(); };

std::vector<TestCase>& Registry();
void ReportFail(const std::string& what, const char* file, int line);

struct TestRegistrar {
    TestRegistrar(const char* n, const char* r, void (*f)()) { TestCase c = { n, r, f }; Registry().push_back(c); }
};

// TEST(ten, "SRV-02"): ten test + ma yeu cau trong docs\SPEC.md.
#define TEST(name, req) \
    static void name(); \
    static TestRegistrar reg_##name(#name, req, name); \
    static void name()

#define CHECK(c)      do { if (!(c)) ReportFail(#c, __FILE__, __LINE__); } while (0)
#define REQUIRE(c)    do { if (!(c)) { ReportFail(#c, __FILE__, __LINE__); throw TestAbort(); } } while (0)
#define CHECK_NEAR(a, b, tol) do { double va_ = (double)(a), vb_ = (double)(b); \
    if (!(std::fabs(va_ - vb_) <= (tol))) { std::ostringstream o_; o_ << #a << "=" << va_ << " vs " << #b << "=" << vb_ << " (tol " << (tol) << ")"; \
    ReportFail(o_.str(), __FILE__, __LINE__); } } while (0)
#define CHECK_EQ(a, b) do { auto va_ = (a); auto vb_ = (b); if (!(va_ == vb_)) { std::ostringstream o_; \
    o_ << #a << "=" << va_ << " vs " << #b << "=" << vb_; ReportFail(o_.str(), __FILE__, __LINE__); } } while (0)
#define CHECK_STR(a, b) do { std::string va_ = (a), vb_ = (b); if (va_ != vb_) { \
    ReportFail(std::string(#a) + "=[" + va_ + "] vs [" + vb_ + "]", __FILE__, __LINE__); } } while (0)

inline void SleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

inline bool WaitFor(const std::function<bool()>& pred, int timeoutMs, int stepMs = 10) {
    auto t0 = std::chrono::steady_clock::now();
    for (;;) {
        if (pred()) return true;
        if (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count() >= timeoutMs) return pred();
        SleepMs(stepMs);
    }
}

inline int64_t NowMsT() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
