#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "ActionTable.h"
#include "BlockList.h"

// Blocks what the game's own buttons start (a jump, VATS, the pause menu), and starts it without a button. The one header a mod includes.
namespace f4cf::actions
{
    /**
     * The game's actions, below the input: a blocked one isn't started by the game's own trigger, and one that is performed starts as if by it.
     * No input is hidden or faked, so the button's other uses and the other mods go on. Nothing in the game is touched before the first call
     * that needs it. Game thread, from onGameLoaded on; the queries may be asked at any time.
     */
    class GameActions
    {
    public:
        static GameActions& get();

        // what the build's game allows: an action may be blocked, started once with perform(), or kept up with hold()
        [[nodiscard]] static bool canBlock(GameAction action);
        [[nodiscard]] static bool canPerform(GameAction action);
        [[nodiscard]] static bool canHold(GameAction action);

        [[nodiscard]] ActionBlock block(GameAction action);

        // each answers why it can't, or nothing when the order was taken
        std::optional<std::string> perform(GameAction action, const StartArguments& arguments = {});
        std::optional<std::string> hold(GameAction action, const StartArguments& arguments = {});
        std::optional<std::string> release(GameAction action);
        std::optional<std::string> sendToMenu(std::string_view userEvent);

        [[nodiscard]] const std::string& lastProblem() const;

    private:
        GameActions() = default;
    };

    GameActions& gameActions();

    namespace internal
    {
        // for ModBase, when the mod's frame stops and runs again
        void setModStopped(bool isStopped);
    }
}
