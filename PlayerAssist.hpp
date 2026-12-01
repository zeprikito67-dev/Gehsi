#pragma once
#include "AssistConfig.hpp"
#include "CurveShaper.hpp"
#include "RhythmAnalyzer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <limits>

namespace cas {

// Per-player input buffer + shaper.
//
// Guarantees (by construction):
//   * Every physical input is forwarded exactly once, in the original order.
//   * No input is ever invented (the assist cannot press/release on its own).
//   * An input is delayed at most `bufferSec` by the shaping logic.
//   * At most one event is forwarded per rendered frame (when the queue is short), so a quick
//     press+release pair can never collapse into the same frame and get lost.
class PlayerAssist {
public:
    struct Event { bool down; int button; double due; };

    static constexpr std::uint64_t kNoFrame = std::numeric_limits<std::uint64_t>::max();
    static constexpr std::size_t   kBurstQueue = 4;

    void reset() {
        m_queue.clear();
        m_rhythm.reset();
        m_curve.reset();
        m_rawDown = false;
        m_lastDue = -1e9;
        m_gridValid = false;
        m_lastForwardFrame = kNoFrame;
    }

    void setFrameTime(double dt) {
        dt = std::clamp(dt, 1.0 / 480.0, 1.0 / 20.0);
        m_frameDt = 0.9 * m_frameDt + 0.1 * dt;
    }

    // Keep our idea of the physical button state in sync while we are not assisting.
    void syncRawState(bool down) { m_rawDown = down; }

    bool hasPending() const { return !m_queue.empty(); }

    void push(bool down, int button, double now, const AssistConfig& cfg) {
        const bool toggled = (down != m_rawDown);
        double due = now;
        if (toggled) {
            due = scheduleToggle(down, now, cfg);   // uses history *before* this event
            m_rhythm.onToggle(now);
            m_curve.onToggle(down, now, cfg.curveSmoothness);
            m_rawDown = down;
        }
        due = std::max(due, m_lastDue);             // never reorder
        m_lastDue = due;
        m_queue.push_back({down, button, due});
    }

    // Forward the next due event (max 1 per frame unless the queue is backed up).
    template <class Send>
    void drain(double now, std::uint64_t frame, Send&& send) {
        while (!m_queue.empty()) {
            const bool burst = m_queue.size() > kBurstQueue;
            if (!burst && m_lastForwardFrame == frame) return;
            if (m_queue.front().due > now + 0.5 * m_frameDt) return;
            Event ev = m_queue.front();
            m_queue.pop_front();
            m_lastForwardFrame = frame;
            send(ev.down, ev.button);
            if (!burst) return;
        }
    }

    // Forward everything immediately (leaving the Wave, mod disabled...) and forget the rhythm.
    template <class Send>
    void flush(Send&& send) {
        while (!m_queue.empty()) {
            Event ev = m_queue.front();
            m_queue.pop_front();
            send(ev.down, ev.button);
        }
        m_rhythm.reset();
        m_curve.reset();
        m_lastDue = -1e9;
        m_gridValid = false;
    }

private:
    // Whole frames only: events are only forwarded at frame boundaries, so shaping finer than
    // one frame is impossible and would just round up to a full frame.
    double quantize(double d, double bufferSec) const {
        if (d <= 0.0) return 0.0;
        const int maxN = static_cast<int>(std::floor(bufferSec / m_frameDt + 1e-9));
        const int n    = std::min(static_cast<int>(std::lround(d / m_frameDt)), maxN);
        return n > 0 ? n * m_frameDt : 0.0;
    }

    double scheduleToggle(bool down, double now, const AssistConfig& cfg) {
        if (!m_rhythm.isSpam(cfg.rhythmDetection)) { m_gridValid = false; return now; }
        const double T = m_rhythm.period(cfg.rhythmDetection);
        if (T <= 0.0) { m_gridValid = false; return now; }
        const double k = cfg.assistIntensity;
        double dAlter = 0.0, dCurve = 0.0;

        // Hybrid Alter Spam: a phase-locked de-jitter grid. Slots are spaced by the player's own
        // median toggle interval T. An input that arrives before its slot (by at most the buffer)
        // is held until the slot; a late input passes straight through and nudges the grid later
        // (25% of the lateness), so the grid settles just behind the player's slowest clicks and
        // the output spacing becomes steadier. Delaying single events in isolation would only
        // move the error onto the next interval; the grid is what actually evens them out.
        if (cfg.alterEnabled) {
            double window = std::min(cfg.bufferSec, k * 0.5 * T);
            // Equal spacing fights an intentionally asymmetric (curved) hold/release pattern,
            // so the more the player is curving, the less the grid is allowed to snap.
            if (cfg.curvedEnabled) window *= 1.0 - std::fabs(m_curve.bias());
            if (!m_gridValid) {
                m_grid = now;
                m_gridValid = true;
            } else {
                const double slot = m_grid + T;
                if (now >= slot) {
                    const double late = now - slot;
                    m_grid = (late > T) ? now : slot + 0.25 * late;
                } else {
                    dAlter = std::min(slot - now, window);
                    m_grid = now + quantize(dAlter, cfg.bufferSec);
                }
            }
        } else {
            m_gridValid = false;
        }

        // Curved Assist: reinforce the direction the player is already drifting toward by
        // slightly extending the matching phase (hold when rising, release when falling).
        if (cfg.curvedEnabled) {
            const double b = m_curve.bias();
            if ((!down && b > 0.0) || (down && b < 0.0)) {
                double extra = cfg.curveStrength * k * std::fabs(b) * 0.5 * T;
                dCurve = std::min(extra, cfg.bufferSec);
            }
        }
        return now + quantize(std::max(dAlter, dCurve), cfg.bufferSec);
    }

    std::deque<Event> m_queue;
    RhythmAnalyzer    m_rhythm;
    CurveShaper       m_curve;
    bool              m_rawDown = false;
    double            m_lastDue = -1e9;
    double            m_grid = 0.0;
    bool              m_gridValid = false;
    double            m_frameDt = 1.0 / 60.0;
    std::uint64_t     m_lastForwardFrame = kNoFrame;
};

} // namespace cas
