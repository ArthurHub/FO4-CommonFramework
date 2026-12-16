#pragma once

#include <functional>
#include <map>
#include <string>
#include <string_view>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::game
{
    /**
     * How a hold's change is made in the game and how it is taken back. No step turns a hold on or off, as the holds are
     * being walked while it runs. HeldGlobals has the steps of a change to globals.
     */
    struct HoldSteps
    {
        // makes the change; false where it could not be made now (no player loaded, the actor gone), so there is
        // nothing to put back
        std::function<bool()> apply;
        // takes the change back, called only for one that was made
        std::function<void()> putBack;
        // after a load, in place of putBack and whether the change was made or not: where a load needs another rule,
        // as a global the load gave no value of its own, or the mod keeps a state of its own to clear
        std::function<void()> afterLoad;
        // each frame while the change is made and the player is loaded: for a change whose target moves, as the weapon
        // in hand
        std::function<void()> keep;
    };

    /**
     * The changes a mod keeps for a while on something the game saves (a global, a keyword on an actor, a weapon's data)
     * and never leaves in a save: each is taken back before a save is written, made again in the frame after it, and
     * ended as a save loads or a new game starts. A hold goes by a name the mod gives it. ModBase drives the mod's one
     * instance, saveHolds(); a test makes and drives its own. Game thread.
     */
    class SaveHolds
    {
    public:
        void hold(const std::string& name, HoldSteps steps);
        void release(std::string_view name);
        void endAll();

        [[nodiscard]] bool isOn(const std::string_view name) const
        {
            return _holds.contains(name);
        }

        [[nodiscard]] bool isApplied(std::string_view name) const;

        // between a save's start and the frame after it is written: no hold's change is in the game
        [[nodiscard]] bool isSaving() const
        {
            return _saving;
        }

        // Internal: ModBase calls these.

        void gameSaving();
        void gameSaved();
        void sessionLoaded();
        void endPrevious();
        void keep();

    private:
        struct Hold
        {
            HoldSteps steps;
            bool applied = false;
            // made before the load being handled, so a load's rule ends it
            bool previous = false;
        };

        static void apply(Hold& hold);
        static void putBack(Hold& hold);
        static void end(Hold& hold);

        std::map<std::string, Hold, std::less<>> _holds;
        bool _saving = false;
    };

    SaveHolds& saveHolds();
}
