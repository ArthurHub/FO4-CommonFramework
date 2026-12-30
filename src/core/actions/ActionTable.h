#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

// Plain std: the game's actions by name, and what can be done with each in the game the build is for.
namespace f4cf::actions
{
    /**
     * What a button can start in the game. Both games have every name: one the game has no such action for (Teleport and Swim on flat) can be
     * neither blocked nor started there. An action's number is its bit in the set of blocked actions.
     */
    enum class GameAction : std::uint8_t
    {
        Jump,
        Sneak,
        Sprint,
        RunToggle,
        AutoMove,
        Move,
        Turn,
        Teleport,
        Swim,
        Activate,
        Grab,
        ExitPowerArmor,
        Attack,
        Aim,
        Throw,
        Bash,
        Weapon,
        Reload,
        PointOfView,
        PipboyLight,
        Vats,
        Pipboy,
        Pause,
        Favorites,
        Wait,
        Workshop,
        Console,
        QuickSave,
        QuickLoad,
        Screenshot,
        Count,
    };

    inline constexpr std::size_t ACTION_COUNT = static_cast<std::size_t>(GameAction::Count);
    static_assert(ACTION_COUNT <= 64);

    /**
     * How an action is started: not at all, once, as a button that is held and let go of, or as a stick's position.
     */
    enum class Start : std::uint8_t
    {
        None,
        Once,
        Held,
        Analog,
    };

    /**
     * When an action is started: with the player's controls, which the game stops in menus, or in any frame.
     */
    enum class Moment : std::uint8_t
    {
        PlayerInput,
        AnyFrame,
    };

    /**
     * An action in the build's game. The flags are the game's own: UserEvents::USER_EVENT_FLAG and OtherInputEvents::OTHER_EVENT_FLAG
     * that a quest or a menu switches off, and that a start checks. `alsoStops` names what else goes with a block.
     */
    struct ActionInfo
    {
        GameAction action = GameAction::Count;
        std::string_view name;
        bool canBlock = false;
        Start start = Start::None;
        Moment moment = Moment::PlayerInput;
        std::uint32_t userFlags = 0;
        std::uint32_t otherFlags = 0;
        std::string_view alsoStops;
    };

    /**
     * What a start may say: a stick's position (-1 to 1) for Move and Turn, the hand for Activate and Grab on VR (0 left, 1 right, 2 the
     * primary one), and the Pip-Boy's page (0 STAT to 4 RADIO, -1 the last).
     */
    struct StartArguments
    {
        float x = 0.0f;
        float y = 0.0f;
        std::uint32_t hand = 2;
        std::int32_t page = -1;
    };

    const ActionInfo& infoOf(GameAction action);
    std::optional<GameAction> actionNamed(std::string_view name);
    std::string_view toString(Start start);
}
