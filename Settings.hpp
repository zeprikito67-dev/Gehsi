#pragma once
#include "core/AssistConfig.hpp"

namespace cas {
// Cached copy of the mod settings (refreshed by setting-change listeners, never per frame).
const AssistConfig& config();
void reloadSettings();
void resetSettings();
}
