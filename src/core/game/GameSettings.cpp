#include "GameSettings.h"

#include "GameUtils.h"

namespace f4cf::game
{
    /**
     * A float setting's value now; none where the game has no float setting of that name.
     */
    std::optional<float> getFloatSetting(const std::string& name)
    {
        const auto setting = findSetting(name.c_str());
        if (!setting || setting->GetType() != RE::Setting::SETTING_TYPE::kFloat) {
            return std::nullopt;
        }
        return setting->GetFloat();
    }

    /**
     * An int setting's value now; none where the game has no int setting of that name.
     */
    std::optional<int> getIntSetting(const std::string& name)
    {
        const auto setting = findSetting(name.c_str());
        if (!setting || setting->GetType() != RE::Setting::SETTING_TYPE::kInt) {
            return std::nullopt;
        }
        return setting->GetInt();
    }

    /**
     * The held settings' way into the game: float and binary settings, read and written in place.
     */
    SettingAccess settingAccess()
    {
        return { .read = [](const std::string& name) -> std::optional<SettingValue> {
                    const auto setting = findSetting(name.c_str());
                    if (!setting) {
                        return std::nullopt;
                    }
                    switch (setting->GetType()) {
                    case RE::Setting::SETTING_TYPE::kFloat:
                        return setting->GetFloat();
                    case RE::Setting::SETTING_TYPE::kBinary:
                        return setting->GetBinary();
                    default:
                        logger::warn("Settings: {} is neither a float nor a binary setting", name);
                        return std::nullopt;
                    }
                },
            .write =
                [](const std::string& name, const SettingValue& value) {
                    const auto setting = findSetting(name.c_str());
                    if (!setting) {
                        return;
                    }
                    if (const auto f = std::get_if<float>(&value)) {
                        setting->SetFloat(*f);
                        logger::info("Settings: {} set to {}", name, *f);
                    } else {
                        setting->SetBinary(std::get<bool>(value));
                        logger::info("Settings: {} set to {}", name, std::get<bool>(value));
                    }
                } };
    }
}
