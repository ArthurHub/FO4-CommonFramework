#include "SaveHolds.h"

#include <utility>

namespace f4cf::game
{
    /**
     * The mod's holds, which ModBase tells of each save, load and frame.
     */
    SaveHolds& saveHolds()
    {
        static SaveHolds holds;
        return holds;
    }

    /**
     * Turns a hold on and makes its change, but while a save is being written, when it is made after the save. One
     * already on is released first, so its change is taken back by the steps that made it: a hold given again changes
     * what it holds, as a keyword moved to another actor.
     */
    void SaveHolds::hold(const std::string& name, HoldSteps steps)
    {
        release(name);
        auto& held = _holds[name];
        held.steps = std::move(steps);
        if (!_saving) {
            apply(held);
        }
    }

    /**
     * Turns a hold off: its change is taken back where it was made, and the hold forgotten. One that is not on is left
     * as it is.
     */
    void SaveHolds::release(const std::string_view name)
    {
        const auto found = _holds.find(name);
        if (found == _holds.end()) {
            return;
        }
        auto held = std::move(found->second);
        _holds.erase(found);
        end(held);
    }

    /**
     * Ends every hold as a load does, now. ModBase ends those left after onGameSessionLoaded, so this is only for a mod
     * that needs it at a point of its own in there, as once it has read which holds were on, to make them again.
     */
    void SaveHolds::endAll()
    {
        sessionLoaded();
        endPrevious();
    }

    /**
     * Whether a hold's change is in the game now: on, made, and no save being written.
     */
    bool SaveHolds::isApplied(const std::string_view name) const
    {
        const auto found = _holds.find(name);
        return found != _holds.end() && found->second.applied;
    }

    /**
     * A save starts: every change is taken back, so the save keeps none of them, and none is made until the save is
     * written. The holds stay on.
     */
    void SaveHolds::gameSaving()
    {
        _saving = true;
        for (auto& [name, held] : _holds) {
            putBack(held);
        }
    }

    /**
     * The save is written: every hold that is on has its change made again, one turned on during the save for the
     * first time.
     */
    void SaveHolds::gameSaved()
    {
        _saving = false;
        for (auto& [name, held] : _holds) {
            if (!held.applied) {
                apply(held);
            }
        }
    }

    /**
     * A save loaded or a new game started: the holds on now are of the session before. They stay on, for the mod to ask
     * about, until endPrevious, or until the mod releases one or holds its name again.
     */
    void SaveHolds::sessionLoaded()
    {
        _saving = false;
        for (auto& [name, held] : _holds) {
            held.previous = true;
        }
    }

    /**
     * Ends the holds of the session before that are still on, and leaves those made since the load. They are taken out
     * first, so a step that asks about a hold finds it off.
     */
    void SaveHolds::endPrevious()
    {
        std::map<std::string, Hold, std::less<>> previous;
        for (auto it = _holds.begin(); it != _holds.end();) {
            const auto held = it++;
            if (held->second.previous) {
                previous.insert(_holds.extract(held));
            }
        }
        for (auto& [name, held] : previous) {
            end(held);
        }
    }

    /**
     * Each frame: runs the `keep` of every hold whose change is made, so none runs while a save is being written.
     */
    void SaveHolds::keep()
    {
        for (auto& [name, held] : _holds) {
            if (held.applied && held.steps.keep) {
                held.steps.keep();
            }
        }
    }

    void SaveHolds::apply(Hold& hold)
    {
        hold.applied = hold.steps.apply && hold.steps.apply();
    }

    void SaveHolds::putBack(Hold& hold)
    {
        if (hold.applied && hold.steps.putBack) {
            hold.steps.putBack();
        }
        hold.applied = false;
    }

    /**
     * Ends a hold taken out of the list. One of the session before a load runs its `afterLoad`, or without one has its
     * change taken back where it was made, as what it changed may stay in memory across the load.
     */
    void SaveHolds::end(Hold& hold)
    {
        if (hold.previous && hold.steps.afterLoad) {
            hold.steps.afterLoad();
        } else {
            putBack(hold);
        }
    }
}
