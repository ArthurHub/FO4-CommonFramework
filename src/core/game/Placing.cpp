#include "Placing.h"

namespace f4cf::game
{
    /**
     * Whether the reference is enabled and its 3D loaded. The second call enables it: the first may be in the frame of the
     * disable. It never gives up: 3D loads only in a loaded cell, and a reference that is gone is never shown, so the
     * caller stops after a time of its own, some seconds, and deletes the reference, which is still there.
     */
    bool DelayedEnable::poll()
    {
        const auto reference = _reference ? _reference.get() : RE::NiPointer<RE::TESObjectREFR>();
        if (!reference) {
            return false;
        }
        if (_polls < 2 && ++_polls == 2) {
            // false: true has the game make a container's or an actor's inventory anew, and what it was filled with is lost
            // (TESObjectREFR::Enable, VR 0x3F5DA0, flat 1.10.163 0x40DA90, which read the flag for those two alone)
            reference->Enable(false);
        }
        return !reference->IsDisabled() && reference->Get3D() != nullptr;
    }
}
