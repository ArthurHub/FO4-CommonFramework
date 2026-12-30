#pragma once

#include <optional>

// Plain std: a button that isn't there, held for as long as a mod wants.
namespace f4cf::actions
{
    /**
     * What a button event says: its value (1 down, 0 up) and for how long the button has been down.
     */
    struct PressEvent
    {
        float value = 0.0f;
        float heldSeconds = 0.0f;
    };

    /**
     * One press as the game sees them: an event when the button goes down, one in each frame while it is held with the time so far, and one
     * when it is let go of. A press with a length ends by itself. When the game took no input for longer than INTERRUPTED seconds, because a
     * menu opened, the press ends there and doesn't go on after it.
     */
    class HeldPress
    {
    public:
        static constexpr double INTERRUPTED = 0.25;

        explicit HeldPress(std::optional<double> length = std::nullopt)
            : _length(length)
        {}

        void letGo();
        std::optional<PressEvent> next(double now);

        // whether the game has seen it go down
        [[nodiscard]] bool hasBegun() const
        {
            return _start.has_value();
        }

        // whether it ends without another letGo(): let go of already, or a press with a length
        [[nodiscard]] bool isEnding() const
        {
            return _isLetGo || _length.has_value();
        }

        [[nodiscard]] bool isOver() const
        {
            return _isOver;
        }

    private:
        std::optional<double> _length;
        std::optional<double> _start;
        double _last = 0.0;
        bool _isLetGo = false;
        bool _isOver = false;
    };
}
