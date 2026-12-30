#pragma once

#include <atomic>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "ActionTable.h"
#include "HeldPress.h"

// Game side: starts the game's actions without a controller's input. Internal: a mod uses GameActions.h.
namespace f4cf::actions
{
    /**
     * Starts, holds and ends actions. The player's are done inside the game's own input pass, by a handler of the mod's that comes after the
     * game's, before what they wrote is used; so nothing of them happens while the game takes no input for the player. An order that finds no
     * such moment within WAIT seconds is dropped, a press or a hold too. Orders come from the game thread.
     */
    class ActionStarter
    {
    public:
        static constexpr double WAIT = 0.5;

        static ActionStarter& get();

        std::string start(GameAction action, const StartArguments& arguments);
        std::string hold(GameAction action, const StartArguments& arguments);
        std::string release(GameAction action);
        std::string sendToMenus(const std::string& userEvent);

        void setStopped(bool isStopped);

        [[nodiscard]] std::vector<std::string> held() const;

        // why the last order did nothing; empty when it was carried out
        [[nodiscard]] const std::string& lastProblem() const
        {
            return _lastProblem;
        }

        // Internal: the frame, the player's input pass and the menus' call these.

        void onFrameUpdate();
        void onPlayerInput();
        void onMenuInput(RE::BSInputEventReceiver* ui, const RE::InputEvent* queueHead);

    private:
        ActionStarter() = default;

        struct Order
        {
            GameAction action = GameAction::Count;
            StartArguments arguments;
            double since = 0.0;
        };

        struct Hold
        {
            HeldPress press;
            StartArguments arguments;
            double since = 0.0;
        };

        std::string prepare(GameAction action);
        void once(const Order& order);
        bool keepUp(GameAction action, Hold& hold, double now, float seconds);

        std::vector<Order> _orders;
        std::map<GameAction, Hold> _held;
        double _lastInput = 0.0;
        std::atomic<bool> _isStopped{ false };
        std::string _lastProblem;
    };

#ifdef ENABLE_FALLOUT_VR
    std::optional<std::int32_t> deviceOfHand(std::uint32_t hand);
#endif
}
