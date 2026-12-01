#include "Settings.hpp"

#include <Geode/Geode.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace cas {

static AssistConfig s_cfg;

const AssistConfig& config() { return s_cfg; }

void reloadSettings() {
    auto* m = Mod::get();
    AssistConfig c;
    c.alterEnabled    = m->getSettingValue<bool>("alter-enabled");
    c.curvedEnabled   = m->getSettingValue<bool>("curved-enabled");
    c.curveStrength   = std::clamp<int64_t>(m->getSettingValue<int64_t>("curve-strength"), 0, 100) / 100.f;
    c.curveSmoothness = static_cast<int>(std::clamp<int64_t>(m->getSettingValue<int64_t>("curve-smoothness"), 1, 10));
    c.bufferSec       = std::clamp(m->getSettingValue<double>("input-buffer"), 0.0, 50.0) / 1000.0;
    c.rhythmDetection = static_cast<int>(std::clamp<int64_t>(m->getSettingValue<int64_t>("rhythm-detection"), 0, 10));
    c.assistIntensity = std::clamp<int64_t>(m->getSettingValue<int64_t>("assist-intensity"), 0, 100) / 100.f;
    s_cfg = c;
}

void resetSettings() {
    auto* m = Mod::get();
    const AssistConfig d;   // defaults live in AssistConfig; mod.json defaults must match
    m->setSettingValue<bool>("alter-enabled", d.alterEnabled);
    m->setSettingValue<bool>("curved-enabled", d.curvedEnabled);
    m->setSettingValue<int64_t>("curve-strength", std::lround(d.curveStrength * 100.f));
    m->setSettingValue<int64_t>("curve-smoothness", d.curveSmoothness);
    m->setSettingValue<double>("input-buffer", d.bufferSec * 1000.0);
    m->setSettingValue<int64_t>("rhythm-detection", d.rhythmDetection);
    m->setSettingValue<int64_t>("assist-intensity", std::lround(d.assistIntensity * 100.f));
    m->setSettingValue<bool>("reset-settings", false);
    reloadSettings();
}

} // namespace cas

$on_mod(Loaded) {
    using namespace cas;
    reloadSettings();
    listenForSettingChanges<bool>("alter-enabled",       [](bool)    { reloadSettings(); });
    listenForSettingChanges<bool>("curved-enabled",      [](bool)    { reloadSettings(); });
    listenForSettingChanges<int64_t>("curve-strength",   [](int64_t) { reloadSettings(); });
    listenForSettingChanges<int64_t>("curve-smoothness", [](int64_t) { reloadSettings(); });
    listenForSettingChanges<double>("input-buffer",      [](double)  { reloadSettings(); });
    listenForSettingChanges<int64_t>("rhythm-detection", [](int64_t) { reloadSettings(); });
    listenForSettingChanges<int64_t>("assist-intensity", [](int64_t) { reloadSettings(); });
    listenForSettingChanges<bool>("reset-settings",      [](bool on) { if (on) resetSettings(); });
}
