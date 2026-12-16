#include "Placing.h"

namespace f4cf::game
{
    /**
     * Places one of an object in the player's cell or worldspace, as the console's placeatme does: an item, furniture, an NPC,
     * of a leveled one the game picks the variant, and of a Unique one it is a copy. `heading` is in radians; the game sets
     * an actor on the ground. A `persistent` one stays in memory while its cell is not loaded. Keep the handle, not the form
     * ID, which the game gives to another reference once this one is deleted. Empty where no player is in a cell.
     */
    RE::ObjectRefHandle placeInWorld(RE::TESBoundObject& object, const RE::NiPoint3& position, const float heading, const bool persistent)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->GetParentCell()) {
            return {};
        }
        auto at = position;
        RE::NiPoint3 angle(0.0f, 0.0f, heading);
        return RE::ScriptUtil::PlaceAtMeFunctionBase(player, &object, 1, at, angle, 1.0f, persistent, false);
    }

    /**
     * Removes a reference from the world for good, as the console's disable and markfordelete: gone from view at once, and
     * deleted by the game when it can, so until then its handle still finds it, with IsDeleted() or IsDisabled() true. For
     * what the mod placed: a reference of a plugin is the plugin's, and scripts and quests may need it.
     */
    void deleteReference(RE::TESObjectREFR& reference)
    {
        reference.Disable();
        reference.SetWantsDelete(true);
    }

    /**
     * Whether the reference is enabled and its 3D loaded. The second call enables it: the first may be in the frame of the
     * disable. It never gives up: 3D loads only in a loaded cell, and a reference that is gone is never shown, so the
     * caller stops after a time of its own, some seconds, and deletes the reference, which is still there (deleteReference()).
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
