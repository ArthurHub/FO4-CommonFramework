#include "HeldGlobals.h"

#include <utility>

#include "core/common/CommonUtils.h"

namespace f4cf::game
{
    HeldGlobals::HeldGlobals(std::vector<GlobalValue> values)
        : _state(std::make_shared<State>())
    {
        std::erase_if(values, [](const GlobalValue& held) {
            return !held.global;
        });
        _state->values = std::move(values);
    }

    /**
     * The steps of a hold on the globals: set, and put back to their values from before, over anything else written to
     * them meanwhile. A load gives each global its value of that save, which is left alone; only one still at the value
     * held is put back, as a global the save has no value for keeps the one in memory.
     */
    HoldSteps HeldGlobals::steps() const
    {
        return { .apply =
                     [state = _state] {
                         state->originals.clear();
                         for (const auto& held : state->values) {
                             state->originals.push_back({ .global = held.global, .value = held.global->value });
                             held.global->value = held.value;
                         }
                         return true;
                     },
            .putBack =
                [state = _state] {
                    for (const auto& original : std::exchange(state->originals, {})) {
                        original.global->value = original.value;
                    }
                },
            .afterLoad =
                [state = _state] {
                    const auto originals = std::exchange(state->originals, {});
                    for (std::size_t i = 0; i < originals.size(); ++i) {
                        auto& now = originals[i].global->value;
                        if (common::fEqual(now, state->values[i].value)) {
                            now = originals[i].value;
                        }
                    }
                } };
    }

    /**
     * A held global's value from before, the game's own to show; none while the change is not in the game.
     */
    std::optional<float> HeldGlobals::getOriginal(const RE::TESGlobal& global) const
    {
        for (const auto& original : _state->originals) {
            if (original.global == &global) {
                return original.value;
            }
        }
        return std::nullopt;
    }
}
