#include "GameSettings.h"

#include <cstring>

#include "GameUtils.h"

namespace
{
    /**
     * Writes a text setting. The game keeps a pointer and frees it only where it owns it, so a text goes in a buffer of
     * the game's own allocator, and the pointer the game had there goes back with its own text. A replaced buffer is not
     * freed, as something may still read it.
     */
    void writeText(RE::Setting& setting, const std::string& text)
    {
        struct Texts
        {
            const char* games = nullptr;
            const char* written = nullptr;
        };

        static std::unordered_map<const RE::Setting*, Texts> texts;
        auto& [games, written] = texts[&setting];
        // a pointer that is not the one written here is the game's, and the one from before may be freed
        if (const auto now = setting.GetString().data(); !written || now != written) {
            games = now;
        }
        if (text == games) {
            setting.SetString(const_cast<char*>(games));
            written = nullptr;
            return;
        }
        const auto buffer = static_cast<char*>(RE::malloc(text.size() + 1));
        if (!buffer) {
            return;
        }
        std::memcpy(buffer, text.c_str(), text.size() + 1);
        setting.SetString(buffer);
        written = buffer;
    }
}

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
     * A setting's value now; none for a kind that cannot be held, as a color.
     */
    std::optional<SettingValue> readSetting(const RE::Setting& setting)
    {
        switch (setting.GetType()) {
        case RE::Setting::SETTING_TYPE::kFloat:
            return setting.GetFloat();
        case RE::Setting::SETTING_TYPE::kBinary:
            return setting.GetBinary();
        case RE::Setting::SETTING_TYPE::kInt:
            return setting.GetInt();
        case RE::Setting::SETTING_TYPE::kUInt:
            return setting.GetUInt();
        case RE::Setting::SETTING_TYPE::kString:
            return std::string(setting.GetString());
        default:
            return std::nullopt;
        }
    }

    /**
     * The held settings' way into the game: each kind read and written in place.
     */
    SettingAccess settingAccess()
    {
        return { .read = [](const std::string& name) -> std::optional<SettingValue> {
                    const auto setting = findSetting(name.c_str());
                    if (!setting) {
                        return std::nullopt;
                    }
                    auto value = readSetting(*setting);
                    if (!value) {
                        logger::warn("Settings: {} is of a kind that cannot be changed", name);
                    }
                    return value;
                },
            .write =
                [](const std::string& name, const SettingValue& value) {
                    const auto setting = findSetting(name.c_str());
                    if (!setting) {
                        return;
                    }
                    std::visit(
                        [&]<class T>(const T& to) {
                            if constexpr (std::is_same_v<T, float>) {
                                setting->SetFloat(to);
                            } else if constexpr (std::is_same_v<T, bool>) {
                                setting->SetBinary(to);
                            } else if constexpr (std::is_same_v<T, std::int32_t>) {
                                setting->SetInt(to);
                            } else if constexpr (std::is_same_v<T, std::uint32_t>) {
                                setting->SetUInt(to);
                            } else {
                                writeText(*setting, to);
                            }
                            logger::info("Settings: {} set to {}", name, to);
                        },
                        value);
                } };
    }
}
