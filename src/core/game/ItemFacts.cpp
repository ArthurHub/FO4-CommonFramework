#include "ItemFacts.h"

#include <algorithm>

namespace f4cf::game
{
    /**
     * The ammo of a weapon and the size of its magazine: the instance data's where it is given, as the game built the weapon
     * with its mods, which may change either, as a receiver of another caliber; else the record's, for null. Safe on a
     * worker for a record.
     */
    WeaponAmmo getWeaponAmmo(const RE::TESObjectWEAP& weapon, const RE::TBO_InstanceData* instance)
    {
        const auto& data = instance ? *static_cast<const RE::TESObjectWEAP::InstanceData*>(instance) : weapon.weaponData;
        if (!data.ammo) {
            return { .capacity = data.ammoCapacity };
        }
        const bool holdsCharges = data.ammo->data.health > 0;
        return { .ammo = data.ammo, .capacity = data.ammoCapacity, .perMagazine = holdsCharges ? 1 : (std::max)(static_cast<int>(data.ammoCapacity), 1) };
    }

    /**
     * The mods a weapon or an armor comes with, in its record's order: those of the object template marked default, else of
     * the first; none for an item with no template. A template's first block has them as BGSMod::Attachment::Instance (16
     * bytes, the mod's pointer first), not as the ObjectIndexData of an item in an inventory. Safe on a worker.
     */
    std::vector<RE::BGSMod::Attachment::Mod*> getDefaultMods(const RE::TESBoundObject& item)
    {
        std::vector<RE::BGSMod::Attachment::Mod*> mods;
        const auto& templates = item.objectTemplate.items;
        if (templates.empty()) {
            return mods;
        }
        const auto marked = std::ranges::find_if(templates, [](const auto* candidate) {
            return candidate && candidate->isDefault;
        });
        const RE::BGSMod::Template::Item* chosen = marked != templates.end() ? *marked : templates[0];
        if (!chosen) {
            return mods;
        }
        for (const auto& attachment : chosen->GetBuffer<RE::BGSMod::Attachment::Instance>(0)) {
            if (attachment.mod) {
                mods.push_back(attachment.mod);
            }
        }
        return mods;
    }

    /**
     * Whether an item's record is flagged non-playable, as a creature's or a turret's weapon: each type has the flag in
     * another place, an armor in its form flags, a weapon and an ammo each in flags of its data, as RPS UI Framework's
     * Spawner reads them on VR. False for a form of any other type, which has no such flag. Safe on a worker.
     */
    bool isNonPlayable(const RE::TESForm& item)
    {
        switch (item.GetFormType()) {
        case RE::ENUM_FORM_ID::kWEAP:
            return static_cast<const RE::TESObjectWEAP&>(item).weaponData.flags.any(RE::WEAPON_FLAGS::kNotPlayable);
        case RE::ENUM_FORM_ID::kARMO:
            return (item.formFlags & RE::TESObjectARMO::RecordFlags::kNonPlayable) != 0;
        case RE::ENUM_FORM_ID::kAMMO:
            return (static_cast<const RE::TESAmmo&>(item).data.flags & std::to_underlying(RE::AMMO_DATA::Flag::kNonPlayable)) != 0;
        default:
            return false;
        }
    }
}
