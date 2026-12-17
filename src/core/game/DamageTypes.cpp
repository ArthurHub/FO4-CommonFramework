#include "DamageTypes.h"

namespace f4cf::game
{
    /**
     * The kind of damage a damage type is, by the resistance that stops it, so a mod's own type is told too. Nothing for a
     * form that is no damage type, and for a type with no resistance or one that is none of the kinds'.
     *
     * The game's data has the Cryolator, the Flamer, the Shishkebab and the Tesla Rifle as energy: with the weapon the damage
     * is of, they are the kind they look (weaponKeywordDamageKind). What resists them is energy resistance still.
     */
    std::optional<DamageKind> getDamageKind(const RE::TESForm& type, const RE::TESForm* weapon)
    {
        const auto damageType = type.As<RE::BGSDamageType>();
        const auto values = RE::ActorValue::GetSingleton();
        if (!damageType || !values) {
            return std::nullopt;
        }
        auto kind = damageKindOfResistance(damageType->data.resistance, *values);
        const auto record = kind == DamageKind::Energy && weapon ? weapon->As<RE::TESObjectWEAP>() : nullptr;
        if (record) {
            record->ForEachKeyword([&kind](const RE::BGSKeyword* keyword) {
                if (const auto named = weaponKeywordDamageKind(keyword->GetFormEditorID())) {
                    kind = named;
                    return RE::BSContainer::ForEachResult::kStop;
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        return kind;
    }

    /**
     * The kind of damage a resistance stops; nothing for none, or for an actor value that is no such resistance.
     */
    std::optional<DamageKind> damageKindOfResistance(const RE::ActorValueInfo* resistance, const RE::ActorValue& values)
    {
        if (!resistance) {
            return std::nullopt;
        }
        const std::array<std::pair<const RE::ActorValueInfo*, DamageKind>, 8> resistances{ {
            { values.damageResistance, DamageKind::Physical },
            { values.energyResistance, DamageKind::Energy },
            { values.fireResistance, DamageKind::Fire },
            { values.frostResistance, DamageKind::Cryo },
            { values.electricalResistance, DamageKind::Electrical },
            { values.radExposureResistance, DamageKind::Radiation },
            { values.radIngestionResistance, DamageKind::Radiation },
            { values.poisonResistance, DamageKind::Poison },
        } };
        for (const auto& [value, kind] : resistances) {
            if (resistance == value) {
                return kind;
            }
        }
        return std::nullopt;
    }
}
