#pragma once

// Putting references in the world, showing one prepared out of sight, and taking one away for good. Game thread only.
namespace f4cf::game
{
    RE::ObjectRefHandle placeInWorld(RE::TESBoundObject& object, const RE::NiPoint3& position, float heading, bool persistent = false);
    void deleteReference(RE::TESObjectREFR& reference);

    /**
     * Enables a reference that was disabled, and tells when the game shows it: for one prepared out of sight, as a container
     * or a power armor frame placed, disabled and filled. An enable in the frame of the disable clears the flag but the 3D
     * never loads, so it is done on a later frame. Make one right after the disable and poll() it once a frame. Game thread
     * only.
     */
    class DelayedEnable
    {
    public:
        explicit DelayedEnable(const RE::ObjectRefHandle& reference)
            : _reference(reference)
        {}

        bool poll();

    private:
        RE::ObjectRefHandle _reference;
        int _polls = 0;
    };
}
