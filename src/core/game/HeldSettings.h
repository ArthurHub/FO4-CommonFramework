#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::game
{
    /**
     * A setting's value, of the kinds that can be held: a float, a binary, an int, an unsigned int or a string setting's.
     */
    using SettingValue = std::variant<float, bool, std::int32_t, std::uint32_t, std::string>;

    /**
     * How settings are read and written in the game, by name ("fJumpHeightMin", "bForceGodMode:VR"): ModBase gives the
     * game's, a test its own.
     */
    struct SettingAccess
    {
        // the setting's value now, empty where the game has no setting of that name, or one of another kind
        std::function<std::optional<SettingValue>(const std::string&)> read;
        // sets the setting to a value of its kind
        std::function<void(const std::string&, const SettingValue&)> write;
    };

    /**
     * The game and INI settings a mod changes for a while, each with its value from before the mod's first change, to put
     * back, and the value set, which ModBase writes again where another mod or the console changes it. A save has no
     * settings, so neither a save nor a load touches what is held: a mod whose change ends with the session calls
     * putBackAll() in onGameSessionLoaded. ModBase drives the mod's one instance, heldSettings(). Game thread.
     */
    class HeldSettings
    {
    public:
        /**
         * A held setting and the value it goes back to.
         */
        struct Held
        {
            std::string name;
            SettingValue original;
        };

        bool hold(const std::string& name, const SettingValue& value, std::function<void()> onPutBack = {});
        void putBack(std::string_view name);
        void putBackAll();

        [[nodiscard]] bool isHeld(const std::string_view name) const
        {
            return _held.contains(name);
        }

        [[nodiscard]] std::optional<SettingValue> original(std::string_view name) const;
        [[nodiscard]] std::vector<Held> held() const;

        // Internal: ModBase calls these.

        void setAccess(SettingAccess access);
        std::vector<std::string> keepHeld();

    private:
        struct Entry
        {
            SettingValue original;
            SettingValue value;
            std::function<void()> onPutBack;
        };

        SettingAccess _access;
        std::map<std::string, Entry, std::less<>> _held;
    };

    HeldSettings& heldSettings();
}
