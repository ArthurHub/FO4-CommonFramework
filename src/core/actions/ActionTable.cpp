#include "ActionTable.h"

#include <algorithm>
#include <array>
#include <cctype>

namespace f4cf::actions
{
    namespace
    {
        // UserEvents::USER_EVENT_FLAG
        constexpr std::uint32_t MOVEMENT = 0x1;
        constexpr std::uint32_t LOOKING = 0x2;
        constexpr std::uint32_t ACTIVATE = 0x4;
        constexpr std::uint32_t MENU = 0x8;
        constexpr std::uint32_t CONSOLE = 0x10;
        constexpr std::uint32_t POV_SWITCH = 0x20;
        constexpr std::uint32_t FIGHTING = 0x40;
        constexpr std::uint32_t SNEAKING = 0x80;
        constexpr std::uint32_t MAIN_FOUR = 0x100;
        constexpr std::uint32_t JUMPING = 0x400;
        constexpr std::uint32_t VATS = 0x800;
        // OtherInputEvents::OTHER_EVENT_FLAG
        constexpr std::uint32_t OTHER_ACTIVATION = 0x2;
        constexpr std::uint32_t OTHER_VATS = 0x10;
        constexpr std::uint32_t OTHER_FAVORITES = 0x20;
        constexpr std::uint32_t OTHER_PIPBOY_LIGHT = 0x40;
        constexpr std::uint32_t OTHER_GRAB = 0x80;

#ifdef ENABLE_FALLOUT_VR
        constexpr bool IS_VR = true;
#else
        constexpr bool IS_VR = false;
#endif

        constexpr auto PLAYER = Moment::PlayerInput;
        constexpr auto ANY = Moment::AnyFrame;

        // in the order of the enum, which a test checks
        constexpr std::array<ActionInfo, ACTION_COUNT> ROWS{ {
            { GameAction::Jump, "Jump", true, Start::Once, PLAYER, MOVEMENT | JUMPING, 0, "" },
            { GameAction::Sneak, "Sneak", true, Start::Once, PLAYER, SNEAKING, 0, "" },
            { GameAction::Sprint, "Sprint", true, Start::Once, PLAYER, MOVEMENT, 0, "" },
            { GameAction::RunToggle, "RunToggle", true, Start::Once, PLAYER, MOVEMENT, 0, "" },
            // VR's handler of it refuses every event, so there is nothing to block
            { GameAction::AutoMove, "AutoMove", !IS_VR, Start::Once, PLAYER, MOVEMENT, 0, "" },
            { GameAction::Move, "Move", true, Start::Analog, PLAYER, MOVEMENT, 0, "" },
            { GameAction::Turn, "Turn", true, Start::Analog, PLAYER, LOOKING, 0, "" },
            // VR alone has these two, and only their handlers' own aiming and strokes do them
            { GameAction::Teleport, "Teleport", IS_VR, Start::None, PLAYER, MOVEMENT, 0, "" },
            { GameAction::Swim, "Swim", IS_VR, Start::None, PLAYER, MOVEMENT, 0, "" },
            { GameAction::Activate, "Activate", true, Start::Once, PLAYER, ACTIVATE, OTHER_ACTIVATION, "Grab, ExitPowerArmor" },
            { GameAction::Grab, "Grab", false, Start::Held, PLAYER, ACTIVATE, OTHER_ACTIVATION | OTHER_GRAB, "" },
            { GameAction::ExitPowerArmor, "ExitPowerArmor", false, Start::Once, PLAYER, ACTIVATE, OTHER_ACTIVATION, "" },
            { GameAction::Attack, "Attack", true, Start::Held, PLAYER, FIGHTING, 0, "power attacks" },
            // VR has no button for the aim and the bash: the wand is the aim, and its swing the bash
            { GameAction::Aim, "Aim", !IS_VR, IS_VR ? Start::None : Start::Held, PLAYER, FIGHTING, 0, IS_VR ? "" : "block with a melee weapon" },
            { GameAction::Throw, "Throw", true, Start::Held, PLAYER, FIGHTING, 0, IS_VR ? "" : "Bash" },
            { GameAction::Bash, "Bash", false, IS_VR ? Start::None : Start::Once, PLAYER, FIGHTING, 0, "" },
            { GameAction::Weapon, "Weapon", true, Start::Once, PLAYER, FIGHTING, 0, IS_VR ? "Reload, holding the breath" : "Reload" },
            { GameAction::Reload, "Reload", true, Start::Once, PLAYER, FIGHTING, 0, "" },
            // VR's handler of it refuses every event too
            { GameAction::PointOfView, "PointOfView", !IS_VR, IS_VR ? Start::None : Start::Once, PLAYER, POV_SWITCH, 0, "" },
            // flat has it on the Pip-Boy's button, whose block stops both
            { GameAction::PipboyLight, "PipboyLight", IS_VR, Start::Once, ANY, 0, OTHER_PIPBOY_LIGHT, "" },
            { GameAction::Vats, "Vats", true, Start::Once, PLAYER, FIGHTING | VATS, OTHER_VATS, "" },
            { GameAction::Pipboy, "Pipboy", true, Start::Once, ANY, IS_VR ? MAIN_FOUR : MENU | MAIN_FOUR, 0, IS_VR ? "" : "PipboyLight" },
            { GameAction::Pause, "Pause", true, Start::Once, ANY, MENU, 0, "" },
            { GameAction::Favorites, "Favorites", true, Start::Once, ANY, MENU, OTHER_FAVORITES, "the favorites' own keys" },
            { GameAction::Wait, "Wait", false, Start::Once, ANY, MENU, 0, "" },
            { GameAction::Workshop, "Workshop", true, Start::Once, PLAYER, MOVEMENT, 0, "" },
            { GameAction::Console, "Console", true, Start::Once, ANY, CONSOLE, 0, "" },
            { GameAction::QuickSave, "QuickSave", true, Start::Once, ANY, 0, 0, "" },
            { GameAction::QuickLoad, "QuickLoad", true, Start::Once, ANY, 0, 0, "" },
            { GameAction::Screenshot, "Screenshot", true, Start::Once, ANY, 0, 0, "" },
        } };

        bool equalIgnoringCase(const std::string_view a, const std::string_view b)
        {
            return std::ranges::equal(a, b, [](const char x, const char y) {
                return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
            });
        }
    }

    const ActionInfo& infoOf(const GameAction action)
    {
        return ROWS.at(static_cast<std::size_t>(action));
    }

    /**
     * The action of a name, in any case; nothing for a name that isn't one.
     */
    std::optional<GameAction> actionNamed(const std::string_view name)
    {
        const auto found = std::ranges::find_if(ROWS, [&](const ActionInfo& row) {
            return equalIgnoringCase(row.name, name);
        });
        return found == ROWS.end() ? std::nullopt : std::optional(found->action);
    }

    std::string_view toString(const Start start)
    {
        switch (start) {
        case Start::Once:
            return "once";
        case Start::Held:
            return "held";
        case Start::Analog:
            return "analog";
        default:
            return "none";
        }
    }
}
