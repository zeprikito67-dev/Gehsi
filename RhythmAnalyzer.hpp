#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace cas {

// Tracks the intervals between consecutive input toggles (press->release, release->press)
// and decides whether the player is currently "alter spamming" with a steady-ish rhythm.
class RhythmAnalyzer {
public:
    static constexpr double kIdleReset       = 0.25;   // s without toggles -> forget rhythm
    static constexpr double kMaxSpamInterval = 0.15;   // s, slower than this is not spam
    static constexpr double kMinInterval     = 0.001;  // s
    static constexpr std::size_t kCap        = 16;

    void reset() { m_n = 0; m_head = 0; m_last = -1.0; }

    void onToggle(double t) {
        if (m_last >= 0.0) {
            double iv = t - m_last;
            if (iv > kIdleReset) {
                m_n = 0;
            } else {
                m_iv[m_head] = std::max(iv, kMinInterval);
                m_head = (m_head + 1) % kCap;
                if (m_n < kCap) ++m_n;
            }
        }
        m_last = t;
    }

    // sensitivity 0..10. 0 = loose (no jitter check), 10 = locks on after 3 intervals.
    static std::size_t required(int sensitivity) {
        if (sensitivity <= 0) return 2;
        return static_cast<std::size_t>(std::clamp(13 - sensitivity, 3, 12));
    }

    bool isSpam(int sensitivity) const {
        std::size_t req = required(sensitivity);
        if (m_n < req) return false;
        double v[kCap];
        fetch(req, v);
        double med = median(v, req);
        if (med > kMaxSpamInterval) return false;
        if (sensitivity <= 0) return true;
        double dev[kCap];
        for (std::size_t i = 0; i < req; ++i) dev[i] = std::fabs(v[i] - med);
        double mad = median(dev, req);
        return (mad / med) <= (0.12 + 0.05 * sensitivity);
    }

    // Median toggle interval (seconds); 0 if unknown.
    double period(int sensitivity) const {
        std::size_t req = std::min(m_n, required(sensitivity));
        if (req == 0) return 0.0;
        double v[kCap];
        fetch(req, v);
        return median(v, req);
    }

private:
    void fetch(std::size_t k, double* out) const {
        for (std::size_t i = 0; i < k; ++i)
            out[i] = m_iv[(m_head + kCap - 1 - i) % kCap];
    }
    static double median(double* v, std::size_t n) {
        std::nth_element(v, v + n / 2, v + n);
        return v[n / 2];
    }

    double      m_iv[kCap] = {};
    std::size_t m_n = 0, m_head = 0;
    double      m_last = -1.0;
};

} // namespace cas
