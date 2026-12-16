#pragma once

#include <memory>
#include <optional>
#include <vector>

#include "SaveHolds.h"

namespace f4cf::game
{
    /**
     * A global and the value to hold it at. One with no global, as of a plugin not loaded, is left out.
     */
    struct GlobalValue
    {
        RE::TESGlobal* global = nullptr;
        float value = 0.0f;
    };

    /**
     * Globals held at values of the mod's while a hold with its steps() is on. The steps keep what they need, so this is
     * kept only to ask getOriginal(). Game thread.
     */
    class HeldGlobals
    {
    public:
        explicit HeldGlobals(std::vector<GlobalValue> values = {});

        [[nodiscard]] HoldSteps steps() const;
        [[nodiscard]] std::optional<float> getOriginal(const RE::TESGlobal& global) const;

    private:
        struct State
        {
            std::vector<GlobalValue> values;
            // each of the values' globals with its value from before, in the same order, while the change is in the game
            std::vector<GlobalValue> originals;
        };

        std::shared_ptr<State> _state;
    };
}
