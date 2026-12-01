#pragma once
// Plain config struct. No Geode includes, so the assist logic can be unit-tested on a desktop.
namespace cas {

struct AssistConfig {
    bool   alterEnabled     = true;
    bool   curvedEnabled    = true;
    float  curveStrength    = 0.40f;   // 0..1
    int    curveSmoothness  = 5;       // 1..10 (higher = slower, smoother curve)
    double bufferSec        = 0.020;   // 0..0.050 : max time an input may be held to shape it
    int    rhythmDetection  = 6;       // 0..10    : 0 = loose, 10 = fastest lock-on
    float  assistIntensity  = 0.50f;   // 0..1     : global scale of all shaping

    bool active() const { return alterEnabled || curvedEnabled; }
};

} // namespace cas
