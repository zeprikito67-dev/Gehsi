#pragma once
#include <algorithm>
#include <cmath>

namespace cas {

// Measures the player's own hold/release duty cycle and low-pass filters it.
// In the Wave, holding = rising, releasing = falling, so duty > 50% means the player is
// curving upward and duty < 50% means downward. The filtered value ("bias", -1..1) is what the
// assist uses to reinforce a smooth curve instead of a flat zig-zag. It never invents a direction:
// it only follows what the player is already doing.
class CurveShaper {
public:
    static constexpr double kIdleReset = 0.25;

    void reset() { m_tDown = m_tUp = m_last = -1.0; m_hold = m_rel = -1.0; m_smoothed = 0.0; }

    void onToggle(bool down, double t, int smoothness) {
        if (m_last >= 0.0 && t - m_last > kIdleReset) reset();
        if (down) {
            if (m_tUp >= 0.0) m_rel = t - m_tUp;
            m_tDown = t;
        } else {
            if (m_tDown >= 0.0) m_hold = t - m_tDown;
            m_tUp = t;
        }
        m_last = t;
        if (m_hold >= 0.0 && m_rel >= 0.0 && (m_hold + m_rel) > 1e-6) {
            double delta = (m_hold - m_rel) / (m_hold + m_rel);
            double s     = std::clamp(smoothness, 1, 10);
            double alpha = 1.0 / (1.0 + s);
            m_smoothed  += alpha * (delta - m_smoothed);
        }
    }

    // >0: curving up (extend holds), <0: curving down (extend releases)
    double bias() const { return std::tanh(2.5 * m_smoothed); }

private:
    double m_tDown = -1.0, m_tUp = -1.0, m_last = -1.0;
    double m_hold = -1.0, m_rel = -1.0, m_smoothed = 0.0;
};

} // namespace cas
