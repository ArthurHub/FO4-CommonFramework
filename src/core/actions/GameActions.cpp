#include "GameActions.h"

#include <utility>

#include "ActionHooks.h"
#include "ActionStarter.h"

namespace f4cf::actions
{
    namespace
    {
        std::optional<std::string> answer(std::string problem)
        {
            return problem.empty() ? std::nullopt : std::optional(std::move(problem));
        }
    }

    GameActions& GameActions::get()
    {
        static GameActions actions;
        return actions;
    }

    GameActions& gameActions()
    {
        return GameActions::get();
    }

    bool GameActions::canBlock(const GameAction action)
    {
        return infoOf(action).canBlock;
    }

    bool GameActions::canPerform(const GameAction action)
    {
        const auto start = infoOf(action).start;
        return start == Start::Once || start == Start::Held;
    }

    bool GameActions::canHold(const GameAction action)
    {
        const auto start = infoOf(action).start;
        return start == Start::Held || start == Start::Analog;
    }

    /**
     * Refuses the game's own trigger of an action until the block is destroyed or released. Blocks add up: the action is free once every one of
     * them is over, another mod's too. A press that began before goes on to its release. The block of an action that can't be blocked is empty
     * and says why (problem()).
     */
    ActionBlock GameActions::block(const GameAction action)
    {
        auto& hooks = ActionHooks::get();
        if (auto problem = hooks.hookFor(action); !problem.empty()) {
            return ActionBlock(std::move(problem));
        }
        return hooks.blocks().take(action);
    }

    /**
     * Starts an action once, for one that is held a short press of it; blocks don't matter. Answers what keeps it from that now, such as a
     * quest that has the controls. It happens at the end of the frame or in the player's next input, so an order given can still come to
     * nothing: lastProblem() says so afterwards.
     */
    std::optional<std::string> GameActions::perform(const GameAction action, const StartArguments& arguments)
    {
        return answer(ActionStarter::get().start(action, arguments));
    }

    /**
     * Keeps an action up until release(), or until the game takes the controls away, as a menu does. Asked again meanwhile it changes the
     * arguments, such as where a stick is; asked again after its end it is a new press. One that finds no input of the player's for half a
     * second is dropped, as perform()'s is.
     */
    std::optional<std::string> GameActions::hold(const GameAction action, const StartArguments& arguments)
    {
        return answer(ActionStarter::get().hold(action, arguments));
    }

    /**
     * Lets go of a held action, in the player's next input: the game always sees the release. Answers that it isn't held when it isn't.
     */
    std::optional<std::string> GameActions::release(const GameAction action)
    {
        return answer(ActionStarter::get().release(action));
    }

    /**
     * Gives the open menus a user event by the game's name for it, pressed and let go of: "Accept", "Cancel", "LShoulder", "Up". The topmost
     * menu that takes it gets it, in the menus' next input.
     */
    std::optional<std::string> GameActions::sendToMenu(const std::string_view userEvent)
    {
        return answer(ActionStarter::get().sendToMenus(std::string(userEvent)));
    }

    /**
     * Why the last perform() or hold() came to nothing after it was taken: the game had no input for the player for half a second, refused the action,
     * or there was nothing to activate. Empty when it was carried out, and while it still waits. What a call answered itself isn't here.
     */
    const std::string& GameActions::lastProblem() const
    {
        return ActionStarter::get().lastProblem();
    }

    /**
     * A mod whose frame is stopped can't end its blocks and holds, so the game gets its actions back meanwhile. The blocks count again when
     * the frame runs again. Any thread.
     */
    void internal::setModStopped(const bool isStopped)
    {
        ActionHooks::get().blocks().suspend(isStopped);
        ActionStarter::get().setStopped(isStopped);
    }
}
