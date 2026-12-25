#pragma once

#include <optional>
#include <string>

#include "HeldSettings.h"

namespace RE
{
    class Setting;
}

// The game's settings and INI settings by name, read here and changed for a while with heldSettings() (HeldSettings.h).
// Game thread.
namespace f4cf::game
{
    std::optional<float> getFloatSetting(const std::string& name);
    std::optional<int> getIntSetting(const std::string& name);
    std::optional<SettingValue> readSetting(const RE::Setting& setting);

    // Internal: ModBase gives it to heldSettings().
    SettingAccess settingAccess();
}
