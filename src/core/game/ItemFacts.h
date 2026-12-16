#pragma once

#include <vector>

// What an item is by its record, or as the game built it, where the game's data hides it. Weight and value need nothing
// here: the game's own TESWeightForm::GetFormWeight(form, instance) and TESValueForm::GetFormValue(form, instance) answer
// for any item.
namespace f4cf::game
{
    /**
     * What a weapon shoots, and how much of it a magazine is.
     */
    struct WeaponAmmo
    {
        // null for a weapon that takes none, as a melee weapon
        RE::TESAmmo* ammo = nullptr;
        // the shots in a full magazine, as the game counts what is loaded; 0 for some weapons
        int capacity = 0;
        // how many of the ammo fill a magazine, for giving magazines of it: the capacity, at least 1, but 1 for ammo that
        // holds charges, as a fusion core, whose shots the capacity counts. 0 with no ammo
        int perMagazine = 0;
    };

    WeaponAmmo getWeaponAmmo(const RE::TESObjectWEAP& weapon, const RE::TBO_InstanceData* instance);
    std::vector<RE::BGSMod::Attachment::Mod*> getDefaultMods(const RE::TESBoundObject& item);
    bool isNonPlayable(const RE::TESForm& item);
}
